#include "core/genesis_plus_gx_host.h"
#include "core/core_options.h"

#include <libretro.h>

#include <array>
#include <cerrno>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <sys/stat.h>
#include <vector>

#include "xsdk/audio.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"

namespace {
constexpr unsigned kCoreAudioRate = 44100U;
constexpr unsigned kAudioRate = XSDK_AUDIO_RATE_HZ;
constexpr unsigned kAudioFrame = XSDK_AUDIO_FRAME_SAMPLES;
constexpr size_t kAudioRingCapacity = 8192U;
constexpr size_t kMaximumSaveBytes = 32U * 1024U * 1024U;
constexpr unsigned kSaveSlots = 10U;
constexpr uint32_t kSaveStateVersion = 1U;
constexpr size_t kSaveStateHeaderBytes = 24U;
constexpr char kSaveStateMagic[] = "GXST";

struct CoreState {
    bool initialized = false;
    bool loaded = false;
    bool audio_open = false;
    bool video_ready = false;
    unsigned pixel_format = RETRO_PIXEL_FORMAT_RGB565;
    XsdkTexture video{};
    uint32_t video_width = 0;
    uint32_t video_height = 0;
    float aspect = 4.0f / 3.0f;
    float fps = 60.0f;
    uint16_t joypad[2] = {};
    uint16_t button_map[2][16] = {};
    uint8_t left_trigger[2] = {};
    uint8_t right_trigger[2] = {};
    unsigned audio_volume_percent = 100U;
    bool audio_muted = false;
    gx_core_options options{};
    char crc[9] = "UNKNOWN";
    char rom_path[256] = {};
    char system_dir[64] = "game:/system";
    char save_dir[64] = "game:/savefiles";
    char state_dir[64] = "game:/savestates";
    double audio_phase = 0.0;
    std::array<float, kAudioRingCapacity> audio_left{};
    std::array<float, kAudioRingCapacity> audio_right{};
    size_t audio_read = 0;
    size_t audio_write = 0;
    size_t audio_count = 0;
    uint64_t audio_dropped = 0;
};

CoreState g;

void core_log(enum retro_log_level level, const char *format, ...)
{
    char message[512];
    va_list args;
    va_start(args, format);
    std::vsnprintf(message, sizeof(message), format, args);
    va_end(args);
    xsdk_log_write("GENESIS CORE [%u]: %s",
                   static_cast<unsigned>(level), message);
}

bool ensure_directory(const char *path)
{
    return mkdir(path, 0777) == 0 || errno == EEXIST;
}

bool safe_crc32(const char *value, char output[9])
{
    if (value == nullptr || std::strlen(value) != 8U)
        return false;
    for (unsigned i = 0; i < 8U; ++i) {
        const char c = value[i];
        if (!((c >= '0' && c <= '9') ||
              (c >= 'A' && c <= 'F') ||
              (c >= 'a' && c <= 'f')))
            return false;
        output[i] = (c >= 'a' && c <= 'f')
            ? static_cast<char>(c - 'a' + 'A') : c;
    }
    output[8] = '\0';
    return true;
}

bool write_atomic(const char *path, const void *data, size_t bytes)
{
    char temporary[320];
    const int n = std::snprintf(temporary, sizeof(temporary), "%s.tmp", path);
    if (n <= 0 || static_cast<size_t>(n) >= sizeof(temporary))
        return false;

    std::remove(temporary);
    FILE *file = std::fopen(temporary, "wb");
    if (file == nullptr)
        return false;
    const size_t written = std::fwrite(data, 1U, bytes, file);
    const bool flush_ok = std::fflush(file) == 0;
    const bool close_ok = std::fclose(file) == 0;
    if (written != bytes || !flush_ok || !close_ok) {
        std::remove(temporary);
        return false;
    }
    if (std::rename(temporary, path) == 0)
        return true;

    /* Fallback for FAT implementations whose rename will not replace a file. */
    if (std::remove(path) == 0 && std::rename(temporary, path) == 0)
        return true;
    std::remove(temporary);
    return false;
}

bool read_file(const char *path, std::vector<uint8_t> &data, size_t maximum)
{
    FILE *file = std::fopen(path, "rb");
    if (file == nullptr)
        return false;
    if (std::fseek(file, 0, SEEK_END) != 0) {
        std::fclose(file);
        return false;
    }
    const long length = std::ftell(file);
    if (length <= 0 || static_cast<unsigned long>(length) > maximum ||
        std::fseek(file, 0, SEEK_SET) != 0) {
        std::fclose(file);
        return false;
    }
    data.resize(static_cast<size_t>(length));
    const size_t got = std::fread(data.data(), 1U, data.size(), file);
    const bool close_ok = std::fclose(file) == 0;
    if (got != data.size() || !close_ok) {
        data.clear();
        return false;
    }
    return true;
}

void update_av_info(const retro_system_av_info *info)
{
    if (info == nullptr)
        return;
    if (info->geometry.aspect_ratio > 0.01f &&
        info->geometry.aspect_ratio < 10.0f)
        g.aspect = info->geometry.aspect_ratio;
    if (info->timing.fps >= 20.0 && info->timing.fps <= 120.0)
        g.fps = static_cast<float>(info->timing.fps);
}

bool RETRO_CALLCONV environment_callback(unsigned command, void *data)
{
    switch (command) {
    case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
        if (data == nullptr) return false;
        *static_cast<const char **>(data) = g.system_dir;
        return true;
    case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
        if (data == nullptr) return false;
        *static_cast<const char **>(data) = g.save_dir;
        return true;
    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:
        if (data == nullptr) return false;
        g.pixel_format = *static_cast<const unsigned *>(data);
        return g.pixel_format == RETRO_PIXEL_FORMAT_RGB565 ||
               g.pixel_format == RETRO_PIXEL_FORMAT_0RGB1555;
    case RETRO_ENVIRONMENT_GET_CAN_DUPE:
        if (data == nullptr) return false;
        *static_cast<bool *>(data) = true;
        return true;
    case RETRO_ENVIRONMENT_GET_INPUT_BITMASKS:
        return true;
    case RETRO_ENVIRONMENT_GET_CORE_OPTIONS_VERSION:
        if (data == nullptr) return false;
        *static_cast<unsigned *>(data) = 0U;
        return true;
    case RETRO_ENVIRONMENT_SET_VARIABLES: {
        if (data == nullptr) return false;
        const retro_variable *variables =
            static_cast<const retro_variable *>(data);
        gx_core_options_reset(&g.options);
        for (size_t i = 0U; i < GX_CORE_OPTIONS_MAX &&
             variables[i].key != nullptr; ++i) {
            if (variables[i].value != nullptr)
                (void)gx_core_options_add(&g.options, variables[i].key,
                                          variables[i].value);
        }
        xsdk_log_write("GENESIS CORE: registered %u core options",
                       static_cast<unsigned>(gx_core_options_count(&g.options)));
        return gx_core_options_count(&g.options) > 0U;
    }
    case RETRO_ENVIRONMENT_GET_VARIABLE: {
        if (data == nullptr) return false;
        retro_variable *variable = static_cast<retro_variable *>(data);
        return gx_core_options_get_value(&g.options, variable->key,
                                         &variable->value);
    }
    case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE:
        if (data == nullptr) return false;
        *static_cast<bool *>(data) = gx_core_options_take_update(&g.options);
        return true;
    case RETRO_ENVIRONMENT_GET_AUDIO_VIDEO_ENABLE:
        if (data == nullptr) return false;
        *static_cast<int *>(data) = 3;
        return true;
    case RETRO_ENVIRONMENT_GET_LOG_INTERFACE:
        if (data == nullptr) return false;
        static_cast<retro_log_callback *>(data)->log = core_log;
        return true;
    case RETRO_ENVIRONMENT_GET_MESSAGE_INTERFACE_VERSION:
        if (data == nullptr) return false;
        *static_cast<unsigned *>(data) = 0U;
        return true;
    case RETRO_ENVIRONMENT_SET_PERFORMANCE_LEVEL:
    case RETRO_ENVIRONMENT_SET_SERIALIZATION_QUIRKS:
    case RETRO_ENVIRONMENT_SET_MINIMUM_AUDIO_LATENCY:
        return true;
    case RETRO_ENVIRONMENT_SET_GEOMETRY:
        if (data == nullptr) return false;
        if (static_cast<const retro_game_geometry *>(data)->aspect_ratio > 0.01f)
            g.aspect = static_cast<const retro_game_geometry *>(data)->aspect_ratio;
        return true;
    case RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO:
        update_av_info(static_cast<const retro_system_av_info *>(data));
        return true;
    /* No external frontend VFS is installed; use the upstream fallback. */
    case RETRO_ENVIRONMENT_GET_VFS_INTERFACE:
        return false;
    default:
        return false;
    }
}

void RETRO_CALLCONV input_poll_callback(void)
{
}

int16_t RETRO_CALLCONV input_state_callback(unsigned port, unsigned device,
                                             unsigned index, unsigned id)
{
    if (port >= 2U || index != 0U ||
        (device & RETRO_DEVICE_MASK) != RETRO_DEVICE_JOYPAD)
        return 0;

    if (id == RETRO_DEVICE_ID_JOYPAD_MASK) {
        uint16_t mask = 0U;
        for (unsigned button = 0U; button <= RETRO_DEVICE_ID_JOYPAD_R3; ++button) {
            bool pressed = false;
            if (button == RETRO_DEVICE_ID_JOYPAD_L2)
                pressed = g.left_trigger[port] > 32U;
            else if (button == RETRO_DEVICE_ID_JOYPAD_R2)
                pressed = g.right_trigger[port] > 32U;
            else
                pressed = (g.joypad[port] & g.button_map[port][button]) != 0U;
            if (pressed)
                mask |= static_cast<uint16_t>(1U << button);
        }
        return static_cast<int16_t>(mask);
    }

    if (id > RETRO_DEVICE_ID_JOYPAD_R3)
        return 0;
    if (id == RETRO_DEVICE_ID_JOYPAD_L2)
        return g.left_trigger[port] > 32U;
    if (id == RETRO_DEVICE_ID_JOYPAD_R2)
        return g.right_trigger[port] > 32U;
    return (g.joypad[port] & g.button_map[port][id]) != 0U;
}
void RETRO_CALLCONV video_refresh_callback(const void *data, unsigned width,
                                            unsigned height, size_t pitch)
{
    if (data == nullptr || width == 0U || height == 0U ||
        width > XSDK_TEXTURE_MAX_SIZE || height > XSDK_TEXTURE_MAX_SIZE ||
        pitch < static_cast<size_t>(width) * 2U ||
        pitch > static_cast<size_t>(UINT32_MAX))
        return;

    const uint32_t format = g.pixel_format == RETRO_PIXEL_FORMAT_RGB565
        ? XSDK_FORMAT_R5G6B5 : XSDK_FORMAT_A1R5G5B5;

    if (!g.video_ready || g.video_width != width ||
        g.video_height != height || g.video.format != format) {
        if (g.video_ready)
            xsdk_texture_free(&g.video);
        g.video = {};
        const NTSTATUS status = xsdk_texture_create(
            &g.video, format, width, height, 1U, true);
        if (!NT_SUCCESS(status)) {
            g.video_ready = false;
            xsdk_log_write("GENESIS CORE: video texture create failed 0x%08X",
                           static_cast<unsigned>(status));
            return;
        }
        g.video_width = width;
        g.video_height = height;
        g.video_ready = true;
    }
    xsdk_texture_upload_rows(&g.video, 0U, 0U, height, data,
                             static_cast<uint32_t>(pitch));
}

void audio_ring_push(float left, float right)
{
    if (g.audio_count == kAudioRingCapacity) {
        g.audio_read = (g.audio_read + 1U) % kAudioRingCapacity;
        --g.audio_count;
        ++g.audio_dropped;
    }
    g.audio_left[g.audio_write] = left;
    g.audio_right[g.audio_write] = right;
    g.audio_write = (g.audio_write + 1U) % kAudioRingCapacity;
    ++g.audio_count;
}

size_t RETRO_CALLCONV audio_sample_batch_callback(const int16_t *data,
                                                   size_t frames)
{
    if (data == nullptr || frames == 0U || !g.audio_open)
        return frames;

    const double step = static_cast<double>(kCoreAudioRate) /
                        static_cast<double>(kAudioRate);
    const float gain = g.audio_muted
        ? 0.0f : static_cast<float>(g.audio_volume_percent) / 100.0f;
    double position = g.audio_phase;
    while (position < static_cast<double>(frames)) {
        const size_t first = static_cast<size_t>(position);
        const size_t second = first + 1U < frames ? first + 1U : first;
        const float fraction = static_cast<float>(position - static_cast<double>(first));
        const float left_a = static_cast<float>(data[first * 2U]) / 32768.0f;
        const float right_a = static_cast<float>(data[first * 2U + 1U]) / 32768.0f;
        const float left_b = static_cast<float>(data[second * 2U]) / 32768.0f;
        const float right_b = static_cast<float>(data[second * 2U + 1U]) / 32768.0f;
        audio_ring_push((left_a + (left_b - left_a) * fraction) * gain,
                        (right_a + (right_b - right_a) * fraction) * gain);
        position += step;
    }
    g.audio_phase = position - static_cast<double>(frames);

    while (g.audio_count >= kAudioFrame) {
        float *out = nullptr;
        const NTSTATUS status = xsdk_audio_next_frame(25U, &out);
        if (!NT_SUCCESS(status) || out == nullptr)
            break;
        for (unsigned i = 0; i < XSDK_AUDIO_FRAME_FLOATS; ++i)
            out[i] = 0.0f;
        for (unsigned i = 0; i < kAudioFrame; ++i) {
            out[i] = g.audio_left[g.audio_read];
            out[kAudioFrame + i] = g.audio_right[g.audio_read];
            g.audio_read = (g.audio_read + 1U) % kAudioRingCapacity;
            --g.audio_count;
        }
        xsdk_audio_queue_frame();
    }
    return frames;
}

void RETRO_CALLCONV audio_sample_callback(int16_t left, int16_t right)
{
    const int16_t sample[2] = { left, right };
    (void)audio_sample_batch_callback(sample, 1U);
}

bool make_sram_path(char path[160])
{
    const int n = std::snprintf(path, 160U, "%s/%s.srm", g.save_dir, g.crc);
    return n > 0 && n < 160;
}

bool make_state_path(unsigned slot, char path[192])
{
    if (slot >= kSaveSlots)
        return false;
    const int n = std::snprintf(path, 192U, "%s/%s_slot_%02u.state",
                                g.state_dir, g.crc, slot);
    return n > 0 && n < 192;
}

void store_u32_le(uint8_t *destination, uint32_t value)
{
    destination[0] = static_cast<uint8_t>(value);
    destination[1] = static_cast<uint8_t>(value >> 8U);
    destination[2] = static_cast<uint8_t>(value >> 16U);
    destination[3] = static_cast<uint8_t>(value >> 24U);
}

void store_u64_le(uint8_t *destination, uint64_t value)
{
    for (unsigned i = 0U; i < 8U; ++i)
        destination[i] = static_cast<uint8_t>(value >> (i * 8U));
}

uint32_t load_u32_le(const uint8_t *source)
{
    return static_cast<uint32_t>(source[0]) |
           (static_cast<uint32_t>(source[1]) << 8U) |
           (static_cast<uint32_t>(source[2]) << 16U) |
           (static_cast<uint32_t>(source[3]) << 24U);
}

uint64_t load_u64_le(const uint8_t *source)
{
    uint64_t value = 0U;
    for (unsigned i = 0U; i < 8U; ++i)
        value |= static_cast<uint64_t>(source[i]) << (i * 8U);
    return value;
}

uint32_t save_state_crc32(const uint8_t *data, size_t bytes)
{
    uint32_t crc = 0xFFFFFFFFU;
    for (size_t i = 0U; i < bytes; ++i) {
        crc ^= data[i];
        for (unsigned bit = 0U; bit < 8U; ++bit)
            crc = (crc >> 1U) ^ (0xEDB88320U & (0U - (crc & 1U)));
    }
    return ~crc;
}

bool decode_save_state(const std::vector<uint8_t> &file,
                       size_t expected_payload_bytes,
                       gx_save_slot_info *info)
{
    if (info != nullptr)
        *info = {};
    if (file.size() < kSaveStateHeaderBytes ||
        std::memcmp(file.data(), kSaveStateMagic, 4U) != 0)
        return false;

    const uint32_t version = load_u32_le(file.data() + 4U);
    const uint32_t payload_bytes = load_u32_le(file.data() + 8U);
    const uint32_t expected_crc = load_u32_le(file.data() + 12U);
    const uint64_t saved_at = load_u64_le(file.data() + 16U);
    if (version != kSaveStateVersion ||
        payload_bytes == 0U ||
        payload_bytes > kMaximumSaveBytes ||
        file.size() != kSaveStateHeaderBytes + payload_bytes ||
        (expected_payload_bytes != 0U &&
         payload_bytes != expected_payload_bytes))
        return false;

    const uint8_t *payload = file.data() + kSaveStateHeaderBytes;
    if (save_state_crc32(payload, payload_bytes) != expected_crc)
        return false;

    if (info != nullptr) {
        info->exists = true;
        info->valid = true;
        info->saved_at_utc = saved_at;
        info->payload_bytes = payload_bytes;
    }
    return true;
}

void load_sram()
{
    char path[160];
    if (!make_sram_path(path))
        return;
    std::vector<uint8_t> bytes;
    if (!read_file(path, bytes, 0x10000U))
        return;

    void *memory = retro_get_memory_data(RETRO_MEMORY_SAVE_RAM);
    const size_t capacity = retro_get_memory_size(RETRO_MEMORY_SAVE_RAM);
    if (memory != nullptr && capacity > 0U) {
        const size_t copy = bytes.size() < capacity ? bytes.size() : capacity;
        std::memcpy(memory, bytes.data(), copy);
        xsdk_log_write("GENESIS CORE: loaded SRAM (%u bytes)",
                       static_cast<unsigned>(copy));
    }
}

} // namespace

bool gx_gpgx_initialize(void)
{
    if (g.initialized)
        return true;
    retro_set_environment(environment_callback);
    retro_set_video_refresh(video_refresh_callback);
    retro_set_audio_sample(nullptr);
    retro_set_audio_sample_batch(audio_sample_batch_callback);
    retro_set_input_poll(input_poll_callback);
    retro_set_input_state(input_state_callback);
    gx_core_options_reset(&g.options);
    retro_init();
    for (unsigned port = 0U; port < 2U; ++port) {
        g.button_map[port][RETRO_DEVICE_ID_JOYPAD_B] = INPUT_GAMEPAD_B;
        g.button_map[port][RETRO_DEVICE_ID_JOYPAD_Y] = INPUT_GAMEPAD_Y;
        g.button_map[port][RETRO_DEVICE_ID_JOYPAD_SELECT] = INPUT_GAMEPAD_BACK;
        g.button_map[port][RETRO_DEVICE_ID_JOYPAD_START] = INPUT_GAMEPAD_START;
        g.button_map[port][RETRO_DEVICE_ID_JOYPAD_UP] = INPUT_GAMEPAD_DPAD_UP;
        g.button_map[port][RETRO_DEVICE_ID_JOYPAD_DOWN] = INPUT_GAMEPAD_DPAD_DOWN;
        g.button_map[port][RETRO_DEVICE_ID_JOYPAD_LEFT] = INPUT_GAMEPAD_DPAD_LEFT;
        g.button_map[port][RETRO_DEVICE_ID_JOYPAD_RIGHT] = INPUT_GAMEPAD_DPAD_RIGHT;
        g.button_map[port][RETRO_DEVICE_ID_JOYPAD_A] = INPUT_GAMEPAD_A;
        g.button_map[port][RETRO_DEVICE_ID_JOYPAD_X] = INPUT_GAMEPAD_X;
        g.button_map[port][RETRO_DEVICE_ID_JOYPAD_L] = INPUT_GAMEPAD_LEFT_SHOULDER;
        g.button_map[port][RETRO_DEVICE_ID_JOYPAD_R] = INPUT_GAMEPAD_RIGHT_SHOULDER;
        g.button_map[port][RETRO_DEVICE_ID_JOYPAD_L3] = INPUT_GAMEPAD_LEFT_THUMB;
        g.button_map[port][RETRO_DEVICE_ID_JOYPAD_R3] = INPUT_GAMEPAD_RIGHT_THUMB;
        retro_set_controller_port_device(port, RETRO_DEVICE_JOYPAD);
    }
    g.initialized = true;
    xsdk_log_write("GENESIS CORE: initialized, libretro API %u, %u options",
                   retro_api_version(),
                   static_cast<unsigned>(gx_core_options_count(&g.options)));
    return true;
}

bool gx_gpgx_load_game(const char *rom_path, const char *crc32)
{
    if (!g.initialized || rom_path == nullptr)
        return false;
    if (g.loaded)
        gx_gpgx_unload_game();

    const size_t path_length = std::strlen(rom_path);
    if (path_length == 0U || path_length >= sizeof(g.rom_path)) {
        xsdk_log_write("GENESIS CORE: ROM path is too long or empty");
        return false;
    }
    std::memcpy(g.rom_path, rom_path, path_length + 1U);
    if (!safe_crc32(crc32, g.crc))
        std::memcpy(g.crc, "UNKNOWN", sizeof("UNKNOWN"));

    (void)ensure_directory(g.system_dir);
    (void)ensure_directory(g.save_dir);
    (void)ensure_directory(g.state_dir);

    retro_game_info info{};
    info.path = g.rom_path;
    info.data = nullptr;
    info.size = 0U;
    info.meta = nullptr;
    if (!retro_load_game(&info)) {
        xsdk_log_write("GENESIS CORE: retro_load_game failed: %s", g.rom_path);
        return false;
    }
    g.loaded = true;

    retro_system_av_info av{};
    retro_get_system_av_info(&av);
    update_av_info(&av);
    load_sram();

    const NTSTATUS audio_status = xsdk_audio_open(XSDK_AUDIO_FRAMES_AHEAD_DEFAULT);
    g.audio_open = NT_SUCCESS(audio_status);
    if (!g.audio_open)
        xsdk_log_write("GENESIS CORE: audio open failed 0x%08X",
                       static_cast<unsigned>(audio_status));

    xsdk_log_write("GENESIS CORE: loaded %s (%ux%u, %.2f Hz)",
                   g.rom_path, av.geometry.base_width,
                   av.geometry.base_height, g.fps);
    return true;
}

void gx_gpgx_unload_game(void)
{
    if (!g.loaded)
        return;
    (void)gx_gpgx_save_sram();
    if (g.audio_open) {
        const NTSTATUS status = xsdk_audio_close();
        if (!NT_SUCCESS(status))
            xsdk_log_write("GENESIS CORE: audio close failed 0x%08X",
                           static_cast<unsigned>(status));
        g.audio_open = false;
    }
    retro_unload_game();
    g.loaded = false;
    g.audio_read = g.audio_write = g.audio_count = 0U;
    g.audio_phase = 0.0;
    g.joypad[0] = g.joypad[1] = 0U;
    g.left_trigger[0] = g.left_trigger[1] = 0U;
    g.right_trigger[0] = g.right_trigger[1] = 0U;
    g.rom_path[0] = '\0';
    if (g.video_ready)
        xsdk_texture_free(&g.video);
    g.video = {};
    g.video_ready = false;
    g.video_width = g.video_height = 0U;
}

void gx_gpgx_run_frame(void)
{
    if (g.loaded)
        retro_run();
}

void gx_gpgx_reset(void)
{
    if (g.loaded)
        retro_reset();
}

void gx_gpgx_set_input_port(unsigned port, uint16_t buttons,
                            uint8_t left_trigger, uint8_t right_trigger)
{
    if (port >= 2U)
        return;
    g.joypad[port] = buttons;
    g.left_trigger[port] = left_trigger;
    g.right_trigger[port] = right_trigger;
}

void gx_gpgx_set_input(uint16_t buttons, uint8_t left_trigger,
                       uint8_t right_trigger)
{
    gx_gpgx_set_input_port(0U, buttons, left_trigger, right_trigger);
}

void gx_gpgx_set_audio_mix(unsigned volume_percent, bool muted)
{
    if (volume_percent > 100U)
        volume_percent = 100U;
    g.audio_volume_percent = volume_percent;
    g.audio_muted = muted;
}

size_t gx_gpgx_core_option_count(void)
{
    return gx_core_options_count(&g.options);
}

const gx_core_option *gx_gpgx_core_option_at(size_t index)
{
    return gx_core_options_get(&g.options, index);
}

bool gx_gpgx_core_option_select(size_t option_index, size_t value_index)
{
    return gx_core_options_select(&g.options, option_index, value_index);
}

bool gx_gpgx_core_option_set(const char *key, const char *value)
{
    return gx_core_options_set_value(&g.options, key, value);
}

uint32_t gx_gpgx_core_options_revision(void)
{
    return gx_core_options_revision(&g.options);
}

bool gx_gpgx_set_button_mapping(unsigned port, unsigned retro_button,
                                    uint16_t physical_button_mask)
{
    if (port >= 2U || retro_button > RETRO_DEVICE_ID_JOYPAD_R3 ||
        retro_button == RETRO_DEVICE_ID_JOYPAD_L2 ||
        retro_button == RETRO_DEVICE_ID_JOYPAD_R2)
        return false;
    g.button_map[port][retro_button] = physical_button_mask;
    return true;
}

uint16_t gx_gpgx_get_button_mapping(unsigned port, unsigned retro_button)
{
    if (port >= 2U || retro_button > RETRO_DEVICE_ID_JOYPAD_R3)
        return 0U;
    return g.button_map[port][retro_button];
}

bool gx_gpgx_is_active(void) { return g.loaded; }
const XsdkTexture *gx_gpgx_video_texture(void) { return g.video_ready ? &g.video : nullptr; }
uint32_t gx_gpgx_video_width(void) { return g.video_width; }
uint32_t gx_gpgx_video_height(void) { return g.video_height; }
float gx_gpgx_video_aspect(void) { return g.aspect; }
float gx_gpgx_frame_rate(void) { return g.fps; }

bool gx_gpgx_save_sram(void)
{
    if (!g.loaded)
        return false;
    void *memory = retro_get_memory_data(RETRO_MEMORY_SAVE_RAM);
    const size_t bytes = retro_get_memory_size(RETRO_MEMORY_SAVE_RAM);
    if (memory == nullptr || bytes == 0U)
        return true;
    if (bytes > 0x10000U)
        return false;

    (void)ensure_directory(g.save_dir);
    char path[160];
    if (!make_sram_path(path) || !write_atomic(path, memory, bytes)) {
        xsdk_log_write("GENESIS CORE: SRAM write failed");
        return false;
    }
    return true;
}

bool gx_gpgx_save_slot_info(unsigned slot, gx_save_slot_info *info)
{
    if (info == nullptr || slot >= kSaveSlots || !g.loaded)
        return false;
    *info = {};
    char path[192];
    if (!make_state_path(slot, path))
        return false;

    struct stat file_status{};
    if (stat(path, &file_status) != 0 || (file_status.st_mode & S_IFDIR) != 0)
        return true;
    info->exists = true;

    std::vector<uint8_t> file;
    if (!read_file(path, file, kMaximumSaveBytes + kSaveStateHeaderBytes))
        return true;
    (void)decode_save_state(file, retro_serialize_size(), info);
    info->exists = true;
    return true;
}

bool gx_gpgx_save_state(unsigned slot)
{
    if (!g.loaded || slot >= kSaveSlots)
        return false;
    const size_t bytes = retro_serialize_size();
    if (bytes == 0U || bytes > kMaximumSaveBytes ||
        bytes > UINT32_MAX)
        return false;
    std::vector<uint8_t> payload(bytes);
    if (!retro_serialize(payload.data(), payload.size()))
        return false;

    std::vector<uint8_t> file(kSaveStateHeaderBytes + bytes, 0U);
    std::memcpy(file.data(), kSaveStateMagic, 4U);
    store_u32_le(file.data() + 4U, kSaveStateVersion);
    store_u32_le(file.data() + 8U, static_cast<uint32_t>(bytes));
    store_u32_le(file.data() + 12U, save_state_crc32(payload.data(), payload.size()));
    const std::time_t now = std::time(nullptr);
    store_u64_le(file.data() + 16U,
        now >= 0 ? static_cast<uint64_t>(now) : 0U);
    std::memcpy(file.data() + kSaveStateHeaderBytes,
                payload.data(), payload.size());

    (void)ensure_directory(g.state_dir);
    char path[192];
    if (!make_state_path(slot, path) ||
        !write_atomic(path, file.data(), file.size())) {
        xsdk_log_write("GENESIS CORE: save state write failed (slot %u)", slot);
        return false;
    }
    return true;
}

bool gx_gpgx_load_state(unsigned slot)
{
    if (!g.loaded || slot >= kSaveSlots)
        return false;
    const size_t expected = retro_serialize_size();
    if (expected == 0U || expected > kMaximumSaveBytes)
        return false;

    char path[192];
    if (!make_state_path(slot, path))
        return false;
    std::vector<uint8_t> file;
    if (!read_file(path, file, kMaximumSaveBytes + kSaveStateHeaderBytes))
        return false;
    gx_save_slot_info info{};
    if (!decode_save_state(file, expected, &info))
        return false;
    return retro_unserialize(file.data() + kSaveStateHeaderBytes,
                             info.payload_bytes);
}

void gx_gpgx_shutdown(void)
{
    if (!g.initialized)
        return;
    gx_gpgx_unload_game();
    retro_deinit();
    g.initialized = false;
    xsdk_log_write("GENESIS CORE: shutdown (audio dropped=%lu)",
                   static_cast<unsigned long>(g.audio_dropped));
}
