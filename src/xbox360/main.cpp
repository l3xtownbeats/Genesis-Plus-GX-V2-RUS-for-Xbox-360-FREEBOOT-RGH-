#include <cstdio>
#include <cstring>
#include <cstdint>
#include <cstdlib>
#include <cerrno>
#include <sys/stat.h>

#ifndef GX_UI_FONT_PATH
#error "GX_UI_FONT_PATH must point to the embedded DejaVu Sans font"
#endif

extern "C" {
extern const unsigned char gx_ui_font_start[];
extern const unsigned char gx_ui_font_end[];
}

__asm__(
    ".section .rodata\n"
    ".balign 4\n"
    ".globl gx_ui_font_start\n"
    "gx_ui_font_start:\n"
    ".incbin \"" GX_UI_FONT_PATH "\"\n"
    ".globl gx_ui_font_end\n"
    "gx_ui_font_end:\n"
    ".previous\n"
);

#include <xsdk/display.h>
#include <xsdk/gpu.h>
#include <xsdk/kernel.h>
#include <xsdk/present.h>
#include <xsdk/splash.h>

#include "imgui.h"
#include "backends/imgui_impl_xsdk.h"

#include "audio_output.hpp"
#include "video_output.hpp"
#include "xsdk_persistence.h"
#include "launcher_state_store.h"

extern "C" {
#include "libretro_host.h"
#include "libretro_static_core_bindings.h"
#include "launcher_model.h"
#include "rom_catalog.h"
#include "settings_menu.h"
}

namespace {

constexpr unsigned kDisplayWidth = 1280U;
constexpr unsigned kDisplayHeight = 720U;
constexpr std::size_t kMaxRoms = 512U;
constexpr const char *kRomRoot = "game:/Roms";
constexpr const char *kSystemRoot = "game:/system";
constexpr const char *kSaveRoot = "game:/saves";
constexpr const char *kSettingsPath = "game:/settings.cfg";
constexpr const char *kLauncherStatePath = "game:/launcher_state.dat";
constexpr const char *kLauncherStateTempPath = "game:/launcher_state.tmp";

static gx_libretro_host g_host;
static gx_settings_menu g_settings_menu;
static char g_rom_search[GX_LAUNCHER_SEARCH_MAX] = {};
static int g_settings_repeat_direction = 0;
static unsigned g_settings_repeat_frames = 0U;
static int g_settings_horizontal_repeat_direction = 0;
static unsigned g_settings_horizontal_repeat_frames = 0U;
static int g_library_right_repeat_direction = 0;
static unsigned g_library_right_repeat_frames = 0U;
static int g_library_filter_repeat_direction = 0;
static unsigned g_library_filter_repeat_frames = 0U;
static int g_library_trigger_repeat_direction = 0;
static unsigned g_library_trigger_repeat_frames = 0U;
static bool g_settings_chord_latched = false;
static gx_rom_entry g_rom_entries[kMaxRoms];
static bool g_favorites[kMaxRoms];
static uint64_t g_last_played[kMaxRoms];
static std::size_t g_view_indices[kMaxRoms];
static gx_launcher_model g_library;
static gx_rom_scan_result g_scan_result;
static gx_rom_scan_status g_scan_status = GX_ROM_SCAN_ROOT_ERROR;
static GxVideoOutput g_video;
static GxAudioOutput g_audio;
static gx_xsdk_persistence g_persistence;
static gx_xsdk_persistence_workspace g_persistence_workspace;
static char g_launcher_state_buffer[GX_LAUNCHER_STATE_BUFFER_BYTES];
static bool g_state_favorites_temp[kMaxRoms];
static uint64_t g_state_played_temp[kMaxRoms];
static bool g_persistence_ready = false;
static bool g_settings_saved_notice = false;
static bool g_library_ready = false;
static bool g_quit = false;
static bool g_settings_page = false;
static bool g_authors_page = false;
static bool g_achievements_page = false;

/* One selected-game cover is cached; no background decoding or GPU work in core callbacks. */
static constexpr unsigned kCoverTextureSize = 256U;
static XsdkTexture g_cover_texture;
static uint32_t g_cover_pixels[kCoverTextureSize * kCoverTextureSize];
static bool g_cover_texture_allocated = false;
static bool g_cover_valid = false;
static bool g_cover_drawn = false;
static uint32_t g_cover_fence = 0U;
static unsigned g_cover_width = 0U;
static unsigned g_cover_height = 0U;
static char g_cover_cached_rom[GX_ROM_PATH_MAX] = {};

static bool g_exit_confirmation = false;
static bool g_reset_confirmation = false;
static bool g_unload_game_confirmation = false;
static bool g_load_state_confirmation = false;
static char g_quick_menu_status[112] = {};
static unsigned g_width = kDisplayWidth;
static unsigned g_height = kDisplayHeight;
static uint16_t g_previous_buttons = 0U;
static bool g_gpu_ready = false;
static bool g_present_ready = false;
static bool g_video_ready = false;
static bool g_audio_ready = false;
static bool g_imgui_context_ready = false;
static bool g_imgui_backend_ready = false;
static ImGuiStyle g_base_style;
static bool g_base_style_ready = false;
static bool g_core_ready = false;

static void video_callback(void *, const void *data, unsigned width,
                           unsigned height, std::size_t pitch,
                           enum retro_pixel_format format)
{
    g_video.submit_frame(data, width, height, pitch, format);
}

static std::size_t audio_callback(void *, const int16_t *samples,
                                  std::size_t frames, double sample_rate)
{
    return g_audio.submit(samples, frames, sample_rate);
}

static void core_message(void *, const char *message, unsigned)
{
    if (message != nullptr)
        std::printf("[Genesis] %s\n", message);
}

static void core_log(void *, enum retro_log_level, const char *message)
{
    if (message != nullptr)
        std::printf("[Genesis core] %s", message);
}

static void av_info_changed(void *, const struct retro_system_av_info *)
{
    /* The XEX keeps a fixed 720p display; the game viewport follows core geometry. */
}

static void setup_style()
{
    ImGuiIO &io = ImGui::GetIO();
    ImFontConfig font_config;
    font_config.FontDataOwnedByAtlas = false;
    font_config.OversampleH = 1;
    font_config.OversampleV = 1;
    static const ImWchar glyph_ranges[] = {
        0x0020, 0x00FF, /* Basic Latin and Latin Supplement. */
        0x0400, 0x052F, /* Cyrillic, including Russian and Ukrainian. */
        0x2000, 0x206F, /* General punctuation: em dash, quotes, separators. */
        0x2190, 0x21FF, /* Navigation arrows. */
        0x2605, 0x2606, /* Favourite stars. */
        0
    };
    const int font_bytes = static_cast<int>(
        reinterpret_cast<std::uintptr_t>(gx_ui_font_end) -
        reinterpret_cast<std::uintptr_t>(gx_ui_font_start));
    if (font_bytes > 0 &&
        io.Fonts->AddFontFromMemoryTTF(
            const_cast<unsigned char *>(gx_ui_font_start),
            font_bytes, 18.0f, &font_config, glyph_ranges) == nullptr) {
        std::printf("[Genesis] Failed to create the Russian UI font atlas\n");
    }

    ImGuiStyle &style = ImGui::GetStyle();
    style.WindowRounding = 8.0f;
    style.ChildRounding = 6.0f;
    style.FrameRounding = 5.0f;
    style.PopupRounding = 6.0f;
    style.ScrollbarRounding = 8.0f;
    style.GrabRounding = 5.0f;
    style.WindowPadding = ImVec2(22.0f, 18.0f);
    style.FramePadding = ImVec2(13.0f, 9.0f);
    style.ItemSpacing = ImVec2(10.0f, 10.0f);
    style.WindowBorderSize = 1.0f;
    style.FrameBorderSize = 0.0f;
    style.Colors[ImGuiCol_Text] = ImVec4(0.91f, 0.92f, 0.93f, 1.0f);
    style.Colors[ImGuiCol_TextDisabled] = ImVec4(0.43f, 0.47f, 0.52f, 1.0f);
    style.Colors[ImGuiCol_WindowBg] = ImVec4(0.035f, 0.047f, 0.067f, 1.0f);
    style.Colors[ImGuiCol_ChildBg] = ImVec4(0.055f, 0.067f, 0.090f, 1.0f);
    style.Colors[ImGuiCol_PopupBg] = ImVec4(0.055f, 0.067f, 0.090f, 0.98f);
    style.Colors[ImGuiCol_Border] = ImVec4(0.24f, 0.25f, 0.26f, 0.60f);
    style.Colors[ImGuiCol_FrameBg] = ImVec4(0.09f, 0.11f, 0.14f, 1.0f);
    style.Colors[ImGuiCol_Button] = ImVec4(0.12f, 0.13f, 0.15f, 1.0f);
    style.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.28f, 0.24f, 0.17f, 1.0f);
    style.Colors[ImGuiCol_ButtonActive] = ImVec4(0.38f, 0.31f, 0.20f, 1.0f);
    style.Colors[ImGuiCol_Header] = ImVec4(0.15f, 0.15f, 0.15f, 1.0f);
    style.Colors[ImGuiCol_HeaderHovered] = ImVec4(0.30f, 0.25f, 0.17f, 1.0f);
    style.Colors[ImGuiCol_HeaderActive] = ImVec4(0.38f, 0.31f, 0.20f, 1.0f);
    style.Colors[ImGuiCol_CheckMark] = ImVec4(0.82f, 0.69f, 0.43f, 1.0f);
    style.Colors[ImGuiCol_SliderGrab] = ImVec4(0.82f, 0.69f, 0.43f, 1.0f);
    style.Colors[ImGuiCol_SliderGrabActive] = ImVec4(0.94f, 0.79f, 0.53f, 1.0f);
    style.Colors[ImGuiCol_NavHighlight] = ImVec4(0.88f, 0.73f, 0.46f, 0.95f);
    g_base_style = style;
    g_base_style_ready = true;
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
}

static void apply_menu_style()
{
    if (!g_base_style_ready || !g_host.initialized)
        return;

    ImGuiStyle &style = ImGui::GetStyle();
    ImGuiIO &io = ImGui::GetIO();
    const unsigned theme = g_host.ui_theme <= 2U ? g_host.ui_theme : 0U;
    const unsigned scale = g_host.ui_scale <= 2U ? g_host.ui_scale : 0U;
    const float scale_factor = scale == 1U ? 0.90f : (scale == 2U ? 1.12f : 1.0f);

    style = g_base_style;
    style.ScaleAllSizes(scale_factor);
    io.FontGlobalScale = scale_factor;

    if (theme == 1U) {
        style.Colors[ImGuiCol_WindowBg] = ImVec4(0.025f, 0.045f, 0.075f, 1.0f);
        style.Colors[ImGuiCol_ChildBg] = ImVec4(0.045f, 0.075f, 0.115f, 1.0f);
        style.Colors[ImGuiCol_PopupBg] = ImVec4(0.045f, 0.075f, 0.115f, 0.98f);
        style.Colors[ImGuiCol_FrameBg] = ImVec4(0.075f, 0.12f, 0.18f, 1.0f);
        style.Colors[ImGuiCol_Button] = ImVec4(0.09f, 0.16f, 0.23f, 1.0f);
        style.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.12f, 0.31f, 0.43f, 1.0f);
        style.Colors[ImGuiCol_ButtonActive] = ImVec4(0.10f, 0.40f, 0.55f, 1.0f);
        style.Colors[ImGuiCol_Header] = ImVec4(0.08f, 0.17f, 0.25f, 1.0f);
        style.Colors[ImGuiCol_HeaderHovered] = ImVec4(0.10f, 0.29f, 0.40f, 1.0f);
        style.Colors[ImGuiCol_HeaderActive] = ImVec4(0.10f, 0.39f, 0.52f, 1.0f);
        style.Colors[ImGuiCol_CheckMark] = ImVec4(0.35f, 0.76f, 0.92f, 1.0f);
        style.Colors[ImGuiCol_SliderGrab] = ImVec4(0.35f, 0.76f, 0.92f, 1.0f);
        style.Colors[ImGuiCol_SliderGrabActive] = ImVec4(0.55f, 0.86f, 0.96f, 1.0f);
        style.Colors[ImGuiCol_NavHighlight] = ImVec4(0.35f, 0.76f, 0.92f, 0.95f);
    } else if (theme == 2U) {
        style.Colors[ImGuiCol_WindowBg] = ImVec4(0.035f, 0.050f, 0.050f, 1.0f);
        style.Colors[ImGuiCol_ChildBg] = ImVec4(0.055f, 0.075f, 0.070f, 1.0f);
        style.Colors[ImGuiCol_PopupBg] = ImVec4(0.055f, 0.075f, 0.070f, 0.98f);
        style.Colors[ImGuiCol_FrameBg] = ImVec4(0.085f, 0.12f, 0.105f, 1.0f);
        style.Colors[ImGuiCol_Button] = ImVec4(0.10f, 0.15f, 0.13f, 1.0f);
        style.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.12f, 0.29f, 0.21f, 1.0f);
        style.Colors[ImGuiCol_ButtonActive] = ImVec4(0.15f, 0.40f, 0.29f, 1.0f);
        style.Colors[ImGuiCol_Header] = ImVec4(0.08f, 0.16f, 0.12f, 1.0f);
        style.Colors[ImGuiCol_HeaderHovered] = ImVec4(0.10f, 0.28f, 0.19f, 1.0f);
        style.Colors[ImGuiCol_HeaderActive] = ImVec4(0.14f, 0.38f, 0.26f, 1.0f);
        style.Colors[ImGuiCol_CheckMark] = ImVec4(0.40f, 0.78f, 0.57f, 1.0f);
        style.Colors[ImGuiCol_SliderGrab] = ImVec4(0.40f, 0.78f, 0.57f, 1.0f);
        style.Colors[ImGuiCol_SliderGrabActive] = ImVec4(0.56f, 0.88f, 0.68f, 1.0f);
        style.Colors[ImGuiCol_NavHighlight] = ImVec4(0.40f, 0.78f, 0.57f, 0.95f);
    }
}

static bool setup_core()
{
    gx_libretro_core_api core = {};
    if (!gx_libretro_static_core_api_bind(&core))
        return false;

    gx_libretro_host_io io = {};
    io.system_directory = kSystemRoot;
    io.save_directory = kSaveRoot;
    io.language = RETRO_LANGUAGE_RUSSIAN;
    io.supported_pixel_formats =
        GX_LIBRETRO_PIXEL_FORMAT_BIT(RETRO_PIXEL_FORMAT_0RGB1555) |
        GX_LIBRETRO_PIXEL_FORMAT_BIT(RETRO_PIXEL_FORMAT_RGB565);
    io.can_duplicate_video_frame = false;
    io.video_frame = video_callback;
    io.audio_frames = audio_callback;
    io.message = core_message;
    io.log_message = core_log;
    io.av_info_changed = av_info_changed;

    return gx_libretro_host_init(&g_host, &core, &io) == GX_LIBRETRO_HOST_OK;
}

static void load_launcher_state()
{
    gx_config_file_ops *ops = &g_persistence.file_ops;
    size_t bytes_read = 0U;
    const int exists = ops->exists(ops->context, kLauncherStatePath);

    std::memset(g_state_favorites_temp, 0, sizeof(g_state_favorites_temp));
    std::memset(g_state_played_temp, 0, sizeof(g_state_played_temp));
    if (exists != 1)
        return;

    if (ops->read_all(ops->context, kLauncherStatePath,
                      g_launcher_state_buffer,
                      sizeof(g_launcher_state_buffer), &bytes_read) != 0 ||
        !gx_launcher_state_decode(g_launcher_state_buffer, bytes_read,
                                  g_rom_entries, g_state_favorites_temp,
                                  g_state_played_temp, g_scan_result.count)) {
        std::printf("[Genesis] Launcher state invalid; defaults retained\n");
        return;
    }

    std::memcpy(g_favorites, g_state_favorites_temp,
                sizeof(bool) * g_scan_result.count);
    std::memcpy(g_last_played, g_state_played_temp,
                sizeof(uint64_t) * g_scan_result.count);
}

static bool save_launcher_state()
{
    gx_config_file_ops *ops = &g_persistence.file_ops;
    size_t bytes_written = 0U;

    if (!g_persistence_ready || !g_library_ready ||
        g_scan_status != GX_ROM_SCAN_OK || g_scan_result.count == 0U)
        return false;
    if (!gx_launcher_state_encode(g_rom_entries, g_favorites, g_last_played,
                                  g_scan_result.count, g_launcher_state_buffer,
                                  sizeof(g_launcher_state_buffer),
                                  &bytes_written))
        return false;

    if (ops->write_all(ops->context, kLauncherStateTempPath,
                       g_launcher_state_buffer, bytes_written) != 0) {
        std::printf("[Genesis] Launcher state temporary write failed\n");
        return false;
    }
    if (ops->rename_file(ops->context, kLauncherStateTempPath,
                         kLauncherStatePath) != 0) {
        (void)ops->remove_file(ops->context, kLauncherStateTempPath);
        std::printf("[Genesis] Launcher state replace failed\n");
        return false;
    }
    return true;
}

static void scan_rom_library()
{
    /* Preserve the previous path-keyed state before rebuilding index order. */
    if (g_library_ready && g_persistence_ready)
        (void)save_launcher_state();
    std::memset(g_rom_entries, 0, sizeof(g_rom_entries));
    std::memset(g_favorites, 0, sizeof(g_favorites));
    std::memset(g_last_played, 0, sizeof(g_last_played));
    std::memset(&g_scan_result, 0, sizeof(g_scan_result));

    g_scan_status = gx_rom_catalog_scan(
        kRomRoot,
        g_host.system_info.valid_extensions,
        g_rom_entries,
        kMaxRoms,
        3U,
        &g_scan_result);

    if (g_persistence_ready)
        load_launcher_state();

    const gx_launcher_model_status status = gx_launcher_model_init(
        &g_library, g_rom_entries, g_favorites, g_last_played,
        g_scan_result.count, g_view_indices, kMaxRoms);
    g_library_ready = status != GX_LAUNCHER_MODEL_INVALID_ARGUMENT;
}

static bool save_settings(bool force)
{
    gx_config_status status;

    if (!g_persistence_ready)
        return false;
    if (!force && !gx_xsdk_persistence_is_dirty(&g_persistence))
        return true;

    status = gx_xsdk_persistence_save(&g_persistence);
    if (status == GX_CONFIG_OK) {
        g_settings_saved_notice = true;
        std::printf("[Genesis] Settings saved to %s\n", kSettingsPath);
        return true;
    }

    g_settings_saved_notice = false;
    std::printf("[Genesis] Settings save failed (%d)\n",
                static_cast<int>(status));
    return false;
}

static void mark_settings_dirty()
{
    if (g_persistence_ready) {
        gx_xsdk_persistence_mark_dirty(&g_persistence);
        g_settings_saved_notice = false;
    }
}

static_assert(static_cast<unsigned>(GX_VIDEO_SHADER_PROFILE_COUNT) ==
              static_cast<unsigned>(GX_SHADER_PROFILE_COUNT),
              "Persisted video shader IDs must match the Xenos renderer");

static void apply_video_shader_profile()
{
    const gx_video_settings *video =
        gx_libretro_host_get_video_settings(&g_host);
    if (video == nullptr)
        return;

    if (!g_video.set_shader_profile(
            static_cast<GxShaderProfile>(video->shader_profile))) {
        /* Never display a selected effect which this XEX failed to load. */
        (void)gx_libretro_host_set_video_shader_profile(
            &g_host, GX_VIDEO_SHADER_PIXEL_PERFECT);
        (void)g_video.set_shader_profile(GX_SHADER_PROFILE_PIXEL_PERFECT);
        mark_settings_dirty();
    }
}

static void apply_audio_settings()
{
    (void)g_audio.set_volume_percent(g_host.audio_volume_percent);
    g_audio.set_muted(g_host.audio_muted);
}

static void settings_changed(void *)
{
    mark_settings_dirty();
    apply_video_shader_profile();
    apply_audio_settings();
}

static void load_settings()
{
    gx_config_status status;

    if (!gx_xsdk_persistence_init(
            &g_persistence, &g_host, kSettingsPath,
            &g_persistence_workspace)) {
        std::printf("[Genesis] Settings persistence initialization failed\n");
        return;
    }

    g_persistence_ready = true;
    status = gx_xsdk_persistence_load(&g_persistence);
    if (status == GX_CONFIG_RECOVERED_BACKUP) {
        std::printf("[Genesis] Settings recovered from backup\n");
    } else if (status != GX_CONFIG_OK && status != GX_CONFIG_NOT_FOUND) {
        std::printf("[Genesis] Settings load failed (%d); defaults retained\n",
                    static_cast<int>(status));
    }
}

static uint64_t save_state_path_hash(const char *path)
{
    uint64_t hash = UINT64_C(14695981039346656037);
    const unsigned char *cursor =
        reinterpret_cast<const unsigned char *>(path);

    while (cursor != nullptr && *cursor != 0U) {
        hash ^= static_cast<uint64_t>(*cursor++);
        hash *= UINT64_C(1099511628211);
    }
    return hash;
}

static bool ensure_save_directory()
{
    struct stat status;
    if (stat(kSaveRoot, &status) == 0)
        return S_ISDIR(status.st_mode) != 0;
    if (errno != ENOENT)
        return false;
    if (mkdir(kSaveRoot, 0777) == 0)
        return true;
    return errno == EEXIST && stat(kSaveRoot, &status) == 0 &&
           S_ISDIR(status.st_mode) != 0;
}

static bool build_save_state_paths(char *state_path,
                                   std::size_t state_capacity,
                                   char *temporary_path,
                                   std::size_t temporary_capacity)
{
    const gx_rom_entry *entry = gx_launcher_model_current(&g_library);
    if (entry == nullptr || state_path == nullptr || temporary_path == nullptr)
        return false;

    const unsigned long long id =
        static_cast<unsigned long long>(save_state_path_hash(entry->path));
    const int state_length = std::snprintf(
        state_path, state_capacity, "%s/gx_%016llX.state", kSaveRoot, id);
    const int temporary_length = std::snprintf(
        temporary_path, temporary_capacity, "%s/gx_%016llX.state.tmp",
        kSaveRoot, id);
    return state_length > 0 &&
           static_cast<std::size_t>(state_length) < state_capacity &&
           temporary_length > 0 &&
           static_cast<std::size_t>(temporary_length) < temporary_capacity;
}

static void save_state_write_u32_le(unsigned char *destination,
                                      uint32_t value)
{
    destination[0] = static_cast<unsigned char>(value & 0xFFU);
    destination[1] = static_cast<unsigned char>((value >> 8U) & 0xFFU);
    destination[2] = static_cast<unsigned char>((value >> 16U) & 0xFFU);
    destination[3] = static_cast<unsigned char>((value >> 24U) & 0xFFU);
}

static uint32_t save_state_read_u32_le(const unsigned char *source)
{
    return static_cast<uint32_t>(source[0]) |
           (static_cast<uint32_t>(source[1]) << 8U) |
           (static_cast<uint32_t>(source[2]) << 16U) |
           (static_cast<uint32_t>(source[3]) << 24U);
}

static void save_state_write_u64_le(unsigned char *destination,
                                      uint64_t value)
{
    for (unsigned i = 0U; i < 8U; ++i)
        destination[i] = static_cast<unsigned char>(
            (value >> (i * 8U)) & UINT64_C(0xFF));
}

static uint64_t save_state_read_u64_le(const unsigned char *source)
{
    uint64_t value = 0U;
    for (unsigned i = 0U; i < 8U; ++i)
        value |= static_cast<uint64_t>(source[i]) << (i * 8U);
    return value;
}

static uint64_t save_state_checksum(const unsigned char *data,
                                    std::size_t bytes)
{
    uint64_t hash = UINT64_C(14695981039346656037);
    if (data == nullptr)
        return 0U;
    for (std::size_t i = 0U; i < bytes; ++i) {
        hash ^= static_cast<uint64_t>(data[i]);
        hash *= UINT64_C(1099511628211);
    }
    return hash;
}

static void set_quick_menu_status(const char *message)
{
    (void)std::snprintf(g_quick_menu_status, sizeof(g_quick_menu_status),
                        "%s", message != nullptr ? message : "");
}

static bool save_current_state()
{
    constexpr std::size_t kMaxSaveStateBytes = 16U * 1024U * 1024U;
    constexpr std::size_t kHeaderBytes = 20U;
    static const unsigned char kMagic[4] = { 'G', 'X', 'S', 'T' };
    char state_path[GX_ROM_PATH_MAX + 48U] = {};
    char temporary_path[GX_ROM_PATH_MAX + 56U] = {};
    gx_config_file_ops *ops = &g_persistence.file_ops;
    const std::size_t state_bytes = gx_libretro_host_serialize_size(&g_host);
    const std::size_t file_bytes = state_bytes + kHeaderBytes;
    std::size_t verified_bytes = 0U;
    unsigned char *buffer;
    uint64_t checksum;

    if (!g_persistence_ready || !gx_libretro_host_is_loaded(&g_host) ||
        state_bytes == 0U || state_bytes > kMaxSaveStateBytes ||
        file_bytes < state_bytes ||
        !build_save_state_paths(state_path, sizeof(state_path),
                                temporary_path, sizeof(temporary_path))) {
        set_quick_menu_status("Сохранение состояния недоступно.");
        return false;
    }

    buffer = static_cast<unsigned char *>(std::malloc(file_bytes));
    if (buffer == nullptr) {
        set_quick_menu_status("Недостаточно памяти для сохранения.");
        return false;
    }

    if (!gx_libretro_host_serialize(&g_host, buffer + kHeaderBytes,
                                    state_bytes)) {
        std::free(buffer);
        set_quick_menu_status("Ядро не смогло сериализовать состояние.");
        return false;
    }

    checksum = save_state_checksum(buffer + kHeaderBytes, state_bytes);
    std::memcpy(buffer, kMagic, sizeof(kMagic));
    save_state_write_u32_le(buffer + 4U, 1U);
    save_state_write_u32_le(
        buffer + 8U, static_cast<uint32_t>(state_bytes));
    save_state_write_u64_le(buffer + 12U, checksum);

    if (ops->write_all(ops->context, temporary_path,
                       reinterpret_cast<const char *>(buffer),
                       file_bytes) != 0 ||
        ops->read_all(ops->context, temporary_path,
                      reinterpret_cast<char *>(buffer), file_bytes,
                      &verified_bytes) != 0 ||
        verified_bytes != file_bytes ||
        std::memcmp(buffer, kMagic, sizeof(kMagic)) != 0 ||
        save_state_read_u32_le(buffer + 4U) != 1U ||
        save_state_read_u32_le(buffer + 8U) != state_bytes ||
        save_state_read_u64_le(buffer + 12U) != checksum ||
        save_state_checksum(buffer + kHeaderBytes, state_bytes) != checksum) {
        (void)ops->remove_file(ops->context, temporary_path);
        std::free(buffer);
        set_quick_menu_status("Ошибка записи или проверки файла состояния.");
        return false;
    }

    if (ops->rename_file(ops->context, temporary_path, state_path) != 0) {
        (void)ops->remove_file(ops->context, temporary_path);
        std::free(buffer);
        set_quick_menu_status("Не удалось заменить файл состояния.");
        return false;
    }

    std::free(buffer);
    set_quick_menu_status("Состояние игры сохранено и проверено.");
    return true;
}

static bool load_current_state()
{
    constexpr std::size_t kMaxSaveStateBytes = 16U * 1024U * 1024U;
    constexpr std::size_t kHeaderBytes = 20U;
    static const unsigned char kMagic[4] = { 'G', 'X', 'S', 'T' };
    char state_path[GX_ROM_PATH_MAX + 48U] = {};
    char unused_temporary_path[GX_ROM_PATH_MAX + 56U] = {};
    gx_config_file_ops *ops = &g_persistence.file_ops;
    const std::size_t expected_bytes = gx_libretro_host_serialize_size(&g_host);
    const std::size_t expected_file_bytes = expected_bytes + kHeaderBytes;
    std::size_t state_file_bytes = 0U;
    unsigned char *buffer;

    if (!g_persistence_ready || !gx_libretro_host_is_loaded(&g_host) ||
        expected_bytes == 0U || expected_bytes > kMaxSaveStateBytes ||
        expected_file_bytes < expected_bytes ||
        !build_save_state_paths(state_path, sizeof(state_path),
                                unused_temporary_path,
                                sizeof(unused_temporary_path))) {
        set_quick_menu_status("Загрузка состояния недоступна.");
        return false;
    }

    if (ops->exists(ops->context, state_path) != 1) {
        set_quick_menu_status("Слот сохранения для этой игры не найден.");
        return false;
    }

    buffer = static_cast<unsigned char *>(std::malloc(expected_file_bytes));
    if (buffer == nullptr) {
        set_quick_menu_status("Недостаточно памяти для загрузки.");
        return false;
    }

    if (ops->read_all(ops->context, state_path,
                      reinterpret_cast<char *>(buffer), expected_file_bytes,
                      &state_file_bytes) != 0 ||
        state_file_bytes != expected_file_bytes ||
        std::memcmp(buffer, kMagic, sizeof(kMagic)) != 0 ||
        save_state_read_u32_le(buffer + 4U) != 1U ||
        save_state_read_u32_le(buffer + 8U) != expected_bytes ||
        save_state_checksum(buffer + kHeaderBytes, expected_bytes) !=
            save_state_read_u64_le(buffer + 12U)) {
        std::free(buffer);
        set_quick_menu_status(
            "Сохранение повреждено, имеет неверную версию или несовместимо.");
        return false;
    }

    if (!gx_libretro_host_unserialize(
            &g_host, buffer + kHeaderBytes, expected_bytes)) {
        std::free(buffer);
        set_quick_menu_status("Ядро отклонило файл состояния.");
        return false;
    }

    std::free(buffer);
    set_quick_menu_status("Состояние игры загружено и проверено.");
    return true;
}

static bool start_selected_rom()
{
    const gx_rom_entry *entry = gx_launcher_model_current(&g_library);
    if (entry == nullptr)
        return false;

    (void)save_settings(false);
    if (gx_libretro_host_load_game(&g_host, entry->path) != GX_LIBRETRO_HOST_OK)
        return false;

    /* Do not replay the launch button/chord as a fresh launcher action on return. */
    g_previous_buttons = g_host.input.physical[0].gamepad.buttons;
    g_settings_chord_latched =
        (g_previous_buttons & (INPUT_GAMEPAD_LEFT_THUMB |
                               INPUT_GAMEPAD_RIGHT_THUMB)) ==
        (INPUT_GAMEPAD_LEFT_THUMB | INPUT_GAMEPAD_RIGHT_THUMB);

    (void)gx_launcher_model_mark_played(&g_library);
    (void)save_launcher_state();
    return true;
}

static bool navigation_repeat(int direction,
                              int *last_direction,
                              unsigned *repeat_frames,
                              unsigned initial_delay,
                              unsigned repeat_interval)
{
    if (last_direction == nullptr || repeat_frames == nullptr ||
        repeat_interval == 0U)
        return false;
    if (direction == 0) {
        *last_direction = 0;
        *repeat_frames = 0U;
        return false;
    }
    if (direction != *last_direction) {
        *last_direction = direction;
        *repeat_frames = 0U;
        return true;
    }
    ++(*repeat_frames);
    if (*repeat_frames < initial_delay)
        return false;
    return ((*repeat_frames - initial_delay) % repeat_interval) == 0U;
}

static void handle_settings_input(const INPUT_STATE &physical,
                                  uint16_t pressed)
{
    gx_settings_menu_result result = GX_SETTINGS_MENU_NO_CHANGE;
    const uint16_t held = physical.gamepad.buttons;
    constexpr int16_t deadzone = 16000;
    const int16_t left_x = physical.gamepad.thumb_lx;
    const int16_t left_y = physical.gamepad.thumb_ly;
    const int16_t right_x = physical.gamepad.thumb_rx;
    const int16_t right_y = physical.gamepad.thumb_ry;

    /* Left Y selects rows; right X changes values. Either stick works alone. */
    const bool left_vertical_active =
        left_y > deadzone || left_y < -deadzone;
    const bool right_horizontal_active =
        right_x > deadzone || right_x < -deadzone;
    const int16_t vertical_axis = left_vertical_active ? left_y : right_y;
    const int16_t horizontal_axis =
        right_horizontal_active ? right_x : left_x;

    int vertical_direction = 0;
    int horizontal_direction = 0;
    gx_settings_menu_input vertical_input = GX_SETTINGS_INPUT_UP;
    gx_settings_menu_input horizontal_input = GX_SETTINGS_INPUT_LEFT;

    if ((held & INPUT_GAMEPAD_DPAD_UP) != 0U ||
        vertical_axis > deadzone) {
        vertical_direction = 1;
        vertical_input = GX_SETTINGS_INPUT_UP;
    } else if ((held & INPUT_GAMEPAD_DPAD_DOWN) != 0U ||
               vertical_axis < -deadzone) {
        vertical_direction = 2;
        vertical_input = GX_SETTINGS_INPUT_DOWN;
    }

    if ((held & INPUT_GAMEPAD_DPAD_LEFT) != 0U ||
        horizontal_axis < -deadzone) {
        horizontal_direction = 3;
        horizontal_input = GX_SETTINGS_INPUT_LEFT;
    } else if ((held & INPUT_GAMEPAD_DPAD_RIGHT) != 0U ||
               horizontal_axis > deadzone) {
        horizontal_direction = 4;
        horizontal_input = GX_SETTINGS_INPUT_RIGHT;
    }

    if (navigation_repeat(vertical_direction,
                          &g_settings_repeat_direction,
                          &g_settings_repeat_frames, 18U, 5U)) {
        result = gx_settings_menu_handle_input(
            &g_settings_menu, vertical_input);
    }
    if (navigation_repeat(horizontal_direction,
                          &g_settings_horizontal_repeat_direction,
                          &g_settings_horizontal_repeat_frames, 12U, 3U)) {
        result = gx_settings_menu_handle_input(
            &g_settings_menu, horizontal_input);
    }

    if ((pressed & INPUT_GAMEPAD_A) != 0U)
        result = gx_settings_menu_handle_input(
            &g_settings_menu, GX_SETTINGS_INPUT_CONFIRM);

    if ((pressed & INPUT_GAMEPAD_B) != 0U) {
        result = gx_settings_menu_handle_input(
            &g_settings_menu, GX_SETTINGS_INPUT_BACK);
        if (result == GX_SETTINGS_MENU_CLOSED) {
            g_settings_page = false;
            (void)save_settings(false);
        }
    }
    (void)result;
}

static void toggle_launcher_settings()
{
    const bool leaving_settings = g_settings_page;
    g_settings_page = !g_settings_page;
    if (leaving_settings) {
        (void)save_settings(false);
    } else {
        (void)gx_settings_menu_show(&g_settings_menu);
        g_settings_repeat_direction = 0;
        g_settings_repeat_frames = 0U;
        g_settings_horizontal_repeat_direction = 0;
        g_settings_horizontal_repeat_frames = 0U;
    }
}

static void cycle_launcher_tab(int delta)
{
    int current = 0;
    int next;
    if (delta == 0)
        return;
    if (g_settings_page)
        current = 1;
    else if (g_achievements_page)
        current = 2;
    else if (g_authors_page)
        current = 3;
    next = (current + delta + 4) % 4;

    if (g_settings_page)
        (void)save_settings(false);
    g_settings_page = next == 1;
    g_achievements_page = next == 2;
    g_authors_page = next == 3;

    if (g_settings_page) {
        (void)gx_settings_menu_show(&g_settings_menu);
        g_settings_repeat_direction = 0;
        g_settings_repeat_frames = 0U;
        g_settings_horizontal_repeat_direction = 0;
        g_settings_horizontal_repeat_frames = 0U;
    }
}

static void process_launcher_input()
{
    const INPUT_STATE &physical = g_host.input.physical[0];
    const uint16_t buttons = physical.gamepad.buttons;
    const uint16_t pressed =
        static_cast<uint16_t>(buttons & ~g_previous_buttons);
    const bool start_pressed = (pressed & INPUT_GAMEPAD_START) != 0U;
    if (start_pressed)
        toggle_launcher_settings();

    const uint16_t stick_clicks = INPUT_GAMEPAD_LEFT_THUMB |
                                  INPUT_GAMEPAD_RIGHT_THUMB;
    const bool chord_down = (buttons & stick_clicks) == stick_clicks;
    if (chord_down && !g_settings_chord_latched) {
        if (!start_pressed)
            toggle_launcher_settings();
        g_settings_chord_latched = true;
    } else if (!chord_down) {
        g_settings_chord_latched = false;
    }

    if (g_settings_page) {
        handle_settings_input(physical, pressed);
    }

    /* Shoulder buttons switch sections even while the Settings page is open. */
    if ((pressed & INPUT_GAMEPAD_LEFT_SHOULDER) != 0U)
        cycle_launcher_tab(-1);
    if ((pressed & INPUT_GAMEPAD_RIGHT_SHOULDER) != 0U)
        cycle_launcher_tab(1);

    if (!g_settings_page) {
        /* Left stick / D-pad drive precise ImGui focus navigation.
         * Right stick supplies accelerated list movement and category switching. */
        if (!g_authors_page && !g_achievements_page) {
            constexpr int16_t deadzone = 16000;
            const int16_t right_x = physical.gamepad.thumb_rx;
            const int16_t right_y = physical.gamepad.thumb_ry;
            int page_direction = 0;
            if (right_y > deadzone)
                page_direction = 1;
            else if (right_y < -deadzone)
                page_direction = 2;

            if (navigation_repeat(page_direction,
                                  &g_library_right_repeat_direction,
                                  &g_library_right_repeat_frames, 10U, 3U)) {
                gx_launcher_model_page(
                    &g_library, page_direction == 1 ? -1 : 1, 8U);
            }

            int filter_direction = 0;
            if (right_x < -deadzone)
                filter_direction = 3;
            else if (right_x > deadzone)
                filter_direction = 4;

            if (navigation_repeat(filter_direction,
                                  &g_library_filter_repeat_direction,
                                  &g_library_filter_repeat_frames, 16U, 8U)) {
                unsigned filter = static_cast<unsigned>(g_library.filter);
                filter = (filter + (filter_direction == 3 ? 2U : 1U)) % 3U;
                (void)gx_launcher_model_set_filter(
                    &g_library, static_cast<gx_launcher_filter>(filter));
            }

            int trigger_direction = 0;
            if (physical.gamepad.left_trigger >= 160U)
                trigger_direction = 1;
            else if (physical.gamepad.right_trigger >= 160U)
                trigger_direction = 2;

            if (navigation_repeat(trigger_direction,
                                  &g_library_trigger_repeat_direction,
                                  &g_library_trigger_repeat_frames, 12U, 4U)) {
                gx_launcher_model_page(
                    &g_library, trigger_direction == 1 ? -1 : 1, 8U);
            }
        } else {
            (void)navigation_repeat(0, &g_library_right_repeat_direction,
                                    &g_library_right_repeat_frames, 10U, 3U);
            (void)navigation_repeat(0, &g_library_filter_repeat_direction,
                                    &g_library_filter_repeat_frames, 16U, 8U);
            (void)navigation_repeat(0, &g_library_trigger_repeat_direction,
                                    &g_library_trigger_repeat_frames, 12U, 4U);
        }

        if ((pressed & INPUT_GAMEPAD_X) != 0U &&
            gx_launcher_model_current(&g_library) != nullptr) {
            (void)gx_launcher_model_toggle_favorite(&g_library);
            (void)save_launcher_state();
        }
        if ((pressed & INPUT_GAMEPAD_Y) != 0U) {
            const unsigned next =
                (static_cast<unsigned>(g_library.sort) + 1U) % 4U;
            (void)gx_launcher_model_set_sort(
                &g_library, static_cast<gx_launcher_sort>(next));
        }

        /* B is a true back action with a predictable fallback to the root. */
        if ((pressed & INPUT_GAMEPAD_B) != 0U) {
            if (g_authors_page || g_achievements_page) {
                g_authors_page = false;
                g_achievements_page = false;
            } else if (g_exit_confirmation) {
                g_exit_confirmation = false;
            } else if (g_rom_search[0] != '\0') {
                g_rom_search[0] = '\0';
                (void)gx_launcher_model_set_search(&g_library, g_rom_search);
            } else if (g_library.filter != GX_LAUNCHER_FILTER_ALL) {
                (void)gx_launcher_model_set_filter(
                    &g_library, GX_LAUNCHER_FILTER_ALL);
            } else {
                g_exit_confirmation = true;
            }
        }
        if ((pressed & INPUT_GAMEPAD_BACK) != 0U)
            g_exit_confirmation = true;
    }
    g_previous_buttons = buttons;
}

static void draw_header();

static uint16_t read_u16_le(const unsigned char *p)
{
    return static_cast<uint16_t>(p[0] | (static_cast<uint16_t>(p[1]) << 8U));
}

static uint32_t read_u32_le(const unsigned char *p)
{
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8U) |
           (static_cast<uint32_t>(p[2]) << 16U) |
           (static_cast<uint32_t>(p[3]) << 24U);
}

/* Artwork contract: an uncompressed 24/32-bit BMP next to the ROM as
 * <rom filename>.bmp, for example Sonic.bin.bmp. Max decoded size: 256x256. */
static bool load_selected_cover(const gx_rom_entry *entry)
{
    char cover_path[GX_ROM_PATH_MAX + 8U];
    unsigned char header[54];
    unsigned char row[1024];
    FILE *file;
    uint32_t pixel_offset;
    int32_t width;
    int32_t signed_height;
    uint32_t raw_height;
    unsigned height;
    unsigned bits_per_pixel;
    unsigned bytes_per_pixel;
    unsigned row_bytes;
    unsigned y;

    if (entry == nullptr)
        return false;
    if (std::strcmp(g_cover_cached_rom, entry->path) == 0)
        return g_cover_valid;

    if (g_cover_texture_allocated &&
        !xsdk_gpu_fence_done(g_cover_fence))
        return false;

    if (g_cover_texture_allocated) {
        xsdk_texture_free(&g_cover_texture);
        g_cover_texture_allocated = false;
    }
    g_cover_valid = false;
    g_cover_width = 0U;
    g_cover_height = 0U;

    const std::size_t path_length = std::strlen(entry->path);
    if (path_length + sizeof(".bmp") > sizeof(cover_path))
        return false;
    std::memcpy(cover_path, entry->path, path_length);
    std::memcpy(cover_path + path_length, ".bmp", sizeof(".bmp"));

    file = std::fopen(cover_path, "rb");
    if (file == nullptr) {
        std::strncpy(g_cover_cached_rom, entry->path,
                     sizeof(g_cover_cached_rom) - 1U);
        g_cover_cached_rom[sizeof(g_cover_cached_rom) - 1U] = '\0';
        return false;
    }

    if (std::fread(header, 1U, sizeof(header), file) != sizeof(header) ||
        header[0] != 'B' || header[1] != 'M') {
        std::fclose(file);
        std::strncpy(g_cover_cached_rom, entry->path,
                     sizeof(g_cover_cached_rom) - 1U);
        g_cover_cached_rom[sizeof(g_cover_cached_rom) - 1U] = '\0';
        return false;
    }

    pixel_offset = read_u32_le(header + 10U);
    width = static_cast<int32_t>(read_u32_le(header + 18U));
    raw_height = read_u32_le(header + 22U);
    signed_height = static_cast<int32_t>(raw_height);
    bits_per_pixel = read_u16_le(header + 28U);

    if (read_u16_le(header + 26U) != 1U ||
        (bits_per_pixel != 24U && bits_per_pixel != 32U) ||
        read_u32_le(header + 30U) != 0U ||
        width <= 0 || width > static_cast<int32_t>(kCoverTextureSize) ||
        raw_height == 0U || raw_height == 0x80000000U) {
        std::fclose(file);
        std::strncpy(g_cover_cached_rom, entry->path,
                     sizeof(g_cover_cached_rom) - 1U);
        g_cover_cached_rom[sizeof(g_cover_cached_rom) - 1U] = '\0';
        return false;
    }

    height = static_cast<unsigned>(signed_height < 0 ?
        -signed_height : signed_height);
    if (height > kCoverTextureSize) {
        std::fclose(file);
        std::strncpy(g_cover_cached_rom, entry->path,
                     sizeof(g_cover_cached_rom) - 1U);
        g_cover_cached_rom[sizeof(g_cover_cached_rom) - 1U] = '\0';
        return false;
    }

    bytes_per_pixel = bits_per_pixel / 8U;
    row_bytes = ((static_cast<unsigned>(width) * bytes_per_pixel + 3U) / 4U) * 4U;
    if (row_bytes > sizeof(row) ||
        std::fseek(file, static_cast<long>(pixel_offset), SEEK_SET) != 0) {
        std::fclose(file);
        std::strncpy(g_cover_cached_rom, entry->path,
                     sizeof(g_cover_cached_rom) - 1U);
        g_cover_cached_rom[sizeof(g_cover_cached_rom) - 1U] = '\0';
        return false;
    }

    for (unsigned i = 0U; i < kCoverTextureSize * kCoverTextureSize; ++i)
        g_cover_pixels[i] = 0xFF10151EU;

    for (y = 0U; y < height; ++y) {
        if (std::fread(row, 1U, row_bytes, file) != row_bytes) {
            std::fclose(file);
            std::strncpy(g_cover_cached_rom, entry->path,
                         sizeof(g_cover_cached_rom) - 1U);
            g_cover_cached_rom[sizeof(g_cover_cached_rom) - 1U] = '\0';
            return false;
        }
        const unsigned destination_y = signed_height < 0 ?
            y : (height - 1U - y);
        for (unsigned x = 0U; x < static_cast<unsigned>(width); ++x) {
            const unsigned char *pixel = row + x * bytes_per_pixel;
            g_cover_pixels[destination_y * kCoverTextureSize + x] =
                0xFF000000U |
                (static_cast<uint32_t>(pixel[2]) << 16U) |
                (static_cast<uint32_t>(pixel[1]) << 8U) |
                static_cast<uint32_t>(pixel[0]);
        }
    }
    std::fclose(file);

    const NTSTATUS status = xsdk_texture_create(
        &g_cover_texture, XSDK_FORMAT_A8R8G8B8,
        kCoverTextureSize, kCoverTextureSize, 1U, true);
    if (!NT_SUCCESS(status)) {
        std::strncpy(g_cover_cached_rom, entry->path,
                     sizeof(g_cover_cached_rom) - 1U);
        g_cover_cached_rom[sizeof(g_cover_cached_rom) - 1U] = '\0';
        return false;
    }

    g_cover_texture_allocated = true;
    xsdk_texture_upload_rows(
        &g_cover_texture, 0U, 0U, kCoverTextureSize,
        g_cover_pixels, kCoverTextureSize * sizeof(uint32_t));
    g_cover_width = static_cast<unsigned>(width);
    g_cover_height = height;
    g_cover_valid = true;
    std::strncpy(g_cover_cached_rom, entry->path,
                 sizeof(g_cover_cached_rom) - 1U);
    g_cover_cached_rom[sizeof(g_cover_cached_rom) - 1U] = '\0';
    return true;
}

static void draw_selected_cover(const gx_rom_entry *entry)
{
    if (!load_selected_cover(entry)) {
        ImGui::BeginChild("##artwork-placeholder", ImVec2(-1.0f, 174.0f), true);
        ImGui::SetCursorPosY(48.0f);
        ImGui::SetCursorPosX(24.0f);
        ImGui::TextColored(ImVec4(0.88f, 0.73f, 0.46f, 1.0f),
                           "GENESIS  /  16-BIT");
        ImGui::SetCursorPosX(24.0f);
        ImGui::TextDisabled("ОБЛОЖКА НЕ ДОБАВЛЕНА");
        ImGui::EndChild();
        return;
    }

    ImGui::BeginChild("##game-cover", ImVec2(-1.0f, 174.0f), true);
    const float max_width = ImGui::GetContentRegionAvail().x;
    const float max_height = ImGui::GetContentRegionAvail().y;
    float scale = max_width / static_cast<float>(g_cover_width);
    const float height_scale = max_height / static_cast<float>(g_cover_height);
    if (height_scale < scale)
        scale = height_scale;
    const float image_width = static_cast<float>(g_cover_width) * scale;
    const float image_height = static_cast<float>(g_cover_height) * scale;
    ImGui::SetCursorPos(ImVec2(
        (max_width - image_width) * 0.5f,
        (max_height - image_height) * 0.5f));
    ImGui::Image(
        static_cast<ImTextureID>(reinterpret_cast<intptr_t>(
            &g_cover_texture)),
        ImVec2(image_width, image_height),
        ImVec2(0.0f, 0.0f),
        ImVec2(static_cast<float>(g_cover_width) / kCoverTextureSize,
               static_cast<float>(g_cover_height) / kCoverTextureSize));
    g_cover_drawn = true;
    ImGui::EndChild();
}

static void draw_achievements()
{
    draw_header();
    std::size_t played = 0U;
    std::size_t favorites = 0U;
    for (std::size_t i = 0U; i < g_scan_result.count; ++i) {
        if (g_last_played[i] != 0U)
            ++played;
        if (g_favorites[i])
            ++favorites;
    }

    struct Achievement {
        const char *title;
        const char *description;
        std::size_t progress;
        std::size_t target;
    };
    const Achievement achievements[] = {
        {"ПЕРВОЕ ЗНАКОМСТВО", "Добавьте хотя бы одну игру в библиотеку.",
         g_scan_result.count, 1U},
        {"ПЕРВЫЙ СТАРТ", "Запустите свою первую игру.",
         played, 1U},
        {"ЛЮБИМЧИК", "Добавьте первую игру в избранное.",
         favorites, 1U},
        {"ПЯТЬ ПРИКЛЮЧЕНИЙ", "Запустите пять разных игр.",
         played, 5U},
        {"КОЛЛЕКЦИОНЕР", "Соберите десять игр в избранном.",
         favorites, 10U},
        {"БОЛЬШАЯ КОЛЛЕКЦИЯ", "Добавьте 50 поддерживаемых ROM.",
         g_scan_result.count, 50U}
    };

    ImGui::SetCursorPos(ImVec2(24.0f, 82.0f));
    ImGui::BeginChild(
        "##achievements-panel",
        ImVec2(static_cast<float>(g_width) - 48.0f,
               static_cast<float>(g_height) - 116.0f), true);
    ImGui::TextColored(ImVec4(0.88f, 0.73f, 0.46f, 1.0f),
                       "ДОСТИЖЕНИЯ");
    ImGui::SameLine();
    ImGui::TextDisabled("ЛОКАЛЬНЫЙ ПРОФИЛЬ  /  OFFLINE");
    ImGui::Separator();
    ImGui::Text("ИГРЫ В БИБЛИОТЕКЕ: %u     ЗАПУЩЕНО: %u     ИЗБРАННОЕ: %u",
        static_cast<unsigned>(g_scan_result.count),
        static_cast<unsigned>(played),
        static_cast<unsigned>(favorites));
    ImGui::Spacing();

    for (const Achievement &achievement : achievements) {
        const bool unlocked = achievement.progress >= achievement.target;
        ImGui::BeginChild(achievement.title, ImVec2(0.0f, 62.0f), true);
        ImGui::TextColored(
            unlocked ? ImVec4(0.88f, 0.73f, 0.46f, 1.0f) :
                       ImVec4(0.55f, 0.58f, 0.64f, 1.0f),
            "%s  %s", unlocked ? "★" : "○", achievement.title);
        ImGui::SameLine();
        ImGui::TextDisabled("%u / %u",
            static_cast<unsigned>(achievement.progress),
            static_cast<unsigned>(achievement.target));
        ImGui::TextWrapped("%s", achievement.description);
        ImGui::EndChild();
    }
    ImGui::TextDisabled(
        "Прогресс рассчитывается по локальной библиотеке и истории запусков. "
        "Сетевые сервисы достижений не подключены.");
    ImGui::EndChild();
}

static void draw_header()
{
    const ImVec4 accent(0.88f, 0.73f, 0.46f, 1.0f);
    constexpr float nav_y = 16.0f;

    ImGui::SetCursorPos(ImVec2(24.0f, nav_y));
    ImGui::TextColored(accent, "GENESIS PLUS GX");
    ImGui::SameLine(258.0f);

    const auto nav_button = [](const char *label, float width, bool active) {
        if (active) {
            ImGui::PushStyleColor(
                ImGuiCol_Button, ImVec4(0.31f, 0.25f, 0.16f, 1.0f));
            ImGui::PushStyleColor(
                ImGuiCol_ButtonHovered, ImVec4(0.39f, 0.31f, 0.19f, 1.0f));
            ImGui::PushStyleColor(
                ImGuiCol_ButtonActive, ImVec4(0.46f, 0.36f, 0.22f, 1.0f));
        }
        const bool clicked = ImGui::Button(label, ImVec2(width, 42.0f));
        if (active)
            ImGui::PopStyleColor(3);
        return clicked;
    };

    const bool games_active =
        !g_settings_page && !g_authors_page && !g_achievements_page;
    if (nav_button("ИГРЫ", 96.0f, games_active)) {
        if (g_settings_page)
            (void)save_settings(false);
        g_settings_page = false;
        g_authors_page = false;
        g_achievements_page = false;
    }

    ImGui::SameLine(0.0f, 8.0f);
    if (nav_button("НАСТРОЙКИ", 150.0f, g_settings_page)) {
        if (!g_settings_page)
            (void)gx_settings_menu_show(&g_settings_menu);
        g_settings_page = true;
        g_authors_page = false;
        g_achievements_page = false;
    }

    ImGui::SameLine(0.0f, 8.0f);
    if (nav_button("ДОСТИЖЕНИЯ", 150.0f, g_achievements_page)) {
        if (g_settings_page)
            (void)save_settings(false);
        g_settings_page = false;
        g_authors_page = false;
        g_achievements_page = true;
    }

    ImGui::SameLine(0.0f, 8.0f);
    if (nav_button("АВТОРЫ", 92.0f, g_authors_page)) {
        if (g_settings_page)
            (void)save_settings(false);
        g_settings_page = false;
        g_achievements_page = false;
        g_authors_page = true;
    }

    ImGui::SameLine(0.0f, 8.0f);
    if (nav_button("ВЫХОД", 86.0f, false))
        g_exit_confirmation = true;

    ImGui::SameLine();
    ImGui::SetCursorPosX(ImGui::GetWindowWidth() - 118.0f);
    ImGui::TextDisabled("%u ИГР",
        static_cast<unsigned>(g_scan_result.count));
    ImGui::TextDisabled(
        "ЛЕВЫЙ СТИК / D-PAD — ВЫБОР    ПРАВЫЙ СТИК — БЫСТРАЯ ПРОКРУТКА    LB/RB — РАЗДЕЛЫ");
    ImGui::Separator();
}

static void draw_game_library()
{
    draw_header();

    /*
     * Shared 720p grid:
     * 24 px outer margins, 14 px gutters, identical panel baselines/heights.
     * At 1280x720 this resolves to 220 / 600 / 384 px columns.
     */
    constexpr float margin = 24.0f;
    constexpr float gutter = 14.0f;
    constexpr float panel_top = 82.0f;
    constexpr float bottom_margin = 34.0f;
    constexpr float filter_width = 220.0f;
    constexpr float details_width = 384.0f;

    const float screen_width = static_cast<float>(g_width);
    const float screen_height = static_cast<float>(g_height);
    const float panel_height =
        screen_height > panel_top + bottom_margin + 300.0f
            ? screen_height - panel_top - bottom_margin
            : 300.0f;
    const float usable_width = screen_width - 2.0f * margin - 2.0f * gutter;
    const float list_width = usable_width - filter_width - details_width;
    const float list_x = margin + filter_width + gutter;
    const float details_x = list_x + list_width + gutter;

    /* LEFT: library filters and repeatable catalogue actions. */
    ImGui::SetCursorPos(ImVec2(margin, panel_top));
    ImGui::BeginChild("##library-filter",
                      ImVec2(filter_width, panel_height), true);
    ImGui::TextColored(ImVec4(0.88f, 0.73f, 0.46f, 1.0f),
                       "КОЛЛЕКЦИЯ");
    ImGui::TextDisabled("%u ИГР В БИБЛИОТЕКЕ",
        static_cast<unsigned>(g_scan_result.count));
    ImGui::Separator();

    const auto category_button = [](const char *label,
                                    gx_launcher_filter filter) {
        const bool active = g_library.filter == filter;
        if (active) {
            ImGui::PushStyleColor(
                ImGuiCol_Button, ImVec4(0.31f, 0.25f, 0.16f, 1.0f));
            ImGui::PushStyleColor(
                ImGuiCol_ButtonHovered, ImVec4(0.39f, 0.31f, 0.19f, 1.0f));
        }
        const bool clicked = ImGui::Button(label, ImVec2(-1.0f, 44.0f));
        if (active)
            ImGui::PopStyleColor(2);
        if (clicked)
            (void)gx_launcher_model_set_filter(&g_library, filter);
    };

    category_button("ВСЕ ИГРЫ", GX_LAUNCHER_FILTER_ALL);
    category_button("НЕДАВНИЕ", GX_LAUNCHER_FILTER_RECENT);
    category_button("ИЗБРАННОЕ", GX_LAUNCHER_FILTER_FAVORITES);

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::TextColored(ImVec4(0.82f, 0.69f, 0.43f, 1.0f),
                       "СОРТИРОВКА");
    static const char *sort_names[] = {
        "ИМЯ: А — Я", "ИМЯ: Я — А",
        "СНАЧАЛА НЕДАВНИЕ", "СНАЧАЛА БОЛЬШИЕ"
    };
    const unsigned sort_index = static_cast<unsigned>(g_library.sort);
    ImGui::TextWrapped("%s", sort_names[sort_index < 4U ? sort_index : 0U]);
    if (ImGui::Button("ИЗМЕНИТЬ [Y]", ImVec2(-1.0f, 42.0f))) {
        const unsigned next = (sort_index + 1U) % 4U;
        (void)gx_launcher_model_set_sort(
            &g_library, static_cast<gx_launcher_sort>(next));
    }

    ImGui::Spacing();
    if (ImGui::Button("ОБНОВИТЬ СПИСОК", ImVec2(-1.0f, 42.0f)))
        scan_rom_library();
    ImGui::EndChild();

    /* CENTRE: searchable, clipped ROM list with one uniform row height. */
    ImGui::SetCursorPos(ImVec2(list_x, panel_top));
    ImGui::BeginChild("##library-games",
                      ImVec2(list_width, panel_height), true);
    ImGui::TextColored(ImVec4(0.91f, 0.92f, 0.93f, 1.0f),
                       "МОЯ КОЛЛЕКЦИЯ");
    ImGui::SameLine();
    ImGui::TextDisabled("/ %u",
        static_cast<unsigned>(g_library.view_count));
    ImGui::SetNextItemWidth(-1.0f);
    if (ImGui::InputTextWithHint(
            "##rom-search", "ПОИСК ПО НАЗВАНИЮ ИЛИ ПУТИ...",
            g_rom_search, sizeof(g_rom_search))) {
        (void)gx_launcher_model_set_search(&g_library, g_rom_search);
    }
    ImGui::Separator();

    if (g_scan_status == GX_ROM_SCAN_ROOT_ERROR) {
        ImGui::TextWrapped("Каталог Roms не найден: %s", kRomRoot);
        ImGui::TextDisabled("Создайте папку Roms рядом с эмулятором.");
        if (ImGui::Button("ПОВТОРИТЬ СКАНИРОВАНИЕ", ImVec2(-1.0f, 44.0f)))
            scan_rom_library();
    } else if (g_library.view_count == 0U) {
        if (g_rom_search[0] != '\0')
            ImGui::TextDisabled("По запросу ничего не найдено.");
        else if (g_library.filter == GX_LAUNCHER_FILTER_RECENT)
            ImGui::TextDisabled("Запущенные игры появятся здесь.");
        else if (g_library.filter == GX_LAUNCHER_FILTER_FAVORITES)
            ImGui::TextDisabled("Добавляйте игры кнопкой X.");
        else
            ImGui::TextDisabled("В каталоге пока нет поддерживаемых ROM.");
    } else {
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8.0f, 4.0f));
        ImGuiListClipper clipper;
        clipper.Begin(static_cast<int>(g_library.view_count), 46.0f);
        while (clipper.Step()) {
            for (int row = clipper.DisplayStart;
                 row < clipper.DisplayEnd; ++row) {
                const std::size_t view = static_cast<std::size_t>(row);
                const std::size_t index = g_library.view_indices[view];
                const bool selected = view == g_library.selected_view;
                char label[300];
                std::snprintf(label, sizeof(label), "%s  %s",
                    g_favorites[index] ? "★" : " ",
                    g_rom_entries[index].name);

                ImGui::PushID(static_cast<int>(index));
                if (selected) {
                    ImGui::PushStyleColor(
                        ImGuiCol_Header,
                        ImVec4(0.30f, 0.24f, 0.15f, 0.95f));
                }
                if (ImGui::Selectable(
                        label, selected, ImGuiSelectableFlags_None,
                        ImVec2(0.0f, 42.0f))) {
                    g_library.selected_view = view;
                }
                if (selected)
                    ImGui::PopStyleColor();
                if (ImGui::IsItemFocused())
                    g_library.selected_view = view;
                if (selected)
                    ImGui::SetScrollHereY(0.5f);
                ImGui::PopID();
            }
        }
        ImGui::PopStyleVar();
    }

    if (g_library.truncated || g_scan_result.truncated) {
        ImGui::Spacing();
        ImGui::TextColored(ImVec4(0.95f, 0.72f, 0.35f, 1.0f),
                           "ВНИМАНИЕ: ДОСТИГНУТ ЛИМИТ БИБЛИОТЕКИ");
    }
    ImGui::EndChild();

    /* RIGHT: artwork and metadata scroll independently from fixed actions. */
    ImGui::SetCursorPos(ImVec2(details_x, panel_top));
    ImGui::BeginChild("##library-details",
                      ImVec2(details_width, panel_height), true);
    ImGui::TextColored(ImVec4(0.88f, 0.73f, 0.46f, 1.0f),
                       "СЕЙЧАС ВЫБРАНО");
    ImGui::Separator();

    const gx_rom_entry *entry = gx_launcher_model_current(&g_library);
    const ImVec2 details_available = ImGui::GetContentRegionAvail();
    const float action_area_height = entry != nullptr ? 104.0f : 0.0f;
    const float info_height =
        details_available.y > action_area_height + 80.0f
            ? details_available.y - action_area_height
            : details_available.y;

    ImGui::BeginChild("##selected-game-info",
                      ImVec2(-1.0f, info_height), true);
    if (entry != nullptr) {
        draw_selected_cover(entry);
        ImGui::Spacing();
        ImGui::TextWrapped("%s", entry->name);
        if (entry->year[0] != '\0')
            ImGui::TextColored(ImVec4(0.82f, 0.69f, 0.43f, 1.0f),
                               "ГОД  %s", entry->year);
        if (entry->description[0] != '\0') {
            ImGui::Spacing();
            ImGui::TextWrapped("%s", entry->description);
        }
        if (entry->developer[0] != '\0')
            ImGui::TextDisabled("РАЗРАБОТЧИК  %s", entry->developer);
        if (entry->publisher[0] != '\0')
            ImGui::TextDisabled("ИЗДАТЕЛЬ  %s", entry->publisher);
        if (entry->genre[0] != '\0')
            ImGui::TextDisabled("ЖАНР  %s", entry->genre);
        ImGui::Spacing();
        ImGui::TextWrapped("%s", entry->path);
        if (entry->size_bytes >= 1024ULL * 1024ULL) {
            const unsigned long long mb =
                static_cast<unsigned long long>(
                    entry->size_bytes / (1024ULL * 1024ULL));
            const unsigned long long tenth =
                static_cast<unsigned long long>(
                    (entry->size_bytes % (1024ULL * 1024ULL)) * 10ULL /
                    (1024ULL * 1024ULL));
            ImGui::TextDisabled("РАЗМЕР  %llu.%llu МБ", mb, tenth);
        } else {
            const unsigned long long kb =
                static_cast<unsigned long long>(
                    (entry->size_bytes + 512ULL) / 1024ULL);
            ImGui::TextDisabled("РАЗМЕР  %llu КБ", kb);
        }
    } else {
        ImGui::TextDisabled("Выберите игру в центральном списке.");
        ImGui::TextDisabled("Здесь появятся обложка и сведения о ROM.");
    }
    ImGui::EndChild();

    if (entry != nullptr) {
        if (ImGui::Button("ЗАПУСТИТЬ ИГРУ  [A]", ImVec2(-1.0f, 48.0f)))
            (void)start_selected_rom();
        if (ImGui::Button(
                g_favorites[gx_launcher_model_current_index(&g_library)]
                    ? "УБРАТЬ ИЗ ИЗБРАННОГО  [X]"
                    : "ДОБАВИТЬ В ИЗБРАННОЕ  [X]",
                ImVec2(-1.0f, 42.0f))) {
            (void)gx_launcher_model_toggle_favorite(&g_library);
            (void)save_launcher_state();
        }
    }
    ImGui::EndChild();
}

static const char *settings_value_text(
    const gx_settings_menu_item_view &item)
{
    static char numeric_value[32];

    if (item.value_text != nullptr && item.value_text[0] != '\0')
        return item.value_text;
    if (item.kind == GX_SETTINGS_ITEM_SUBMENU)
        return "ОТКРЫТЬ  ›";
    if (item.kind == GX_SETTINGS_ITEM_ACTION)
        return "ВЫПОЛНИТЬ  ›";
    if (!item.enabled)
        return "НЕДОСТУПНО";
    if (item.kind == GX_SETTINGS_ITEM_SLIDER) {
        std::snprintf(numeric_value, sizeof(numeric_value), "%d%s",
            item.value, item.suffix != nullptr ? item.suffix : "");
        return numeric_value;
    }
    return "";
}

static void draw_authors()
{
    draw_header();
    ImGui::SetCursorPos(ImVec2(24.0f, 82.0f));
    ImGui::BeginChild(
        "##authors-panel",
        ImVec2(static_cast<float>(g_width) - 48.0f,
               static_cast<float>(g_height) - 116.0f), true);
    ImGui::TextColored(ImVec4(0.88f, 0.73f, 0.46f, 1.0f),
                       "АВТОРЫ И БЛАГОДАРНОСТИ");
    ImGui::Separator();
    ImGui::Spacing();
    ImGui::Text("Genesis Plus GX");
    ImGui::TextWrapped("Автор оригинального эмулятора — Eke-Eke; благодарность всем участникам проекта Genesis Plus GX.");
    ImGui::Spacing();
    ImGui::Text("Xbox 360 port / frontend");
    ImGui::TextWrapped("Портирование, интеграция Xbox 360 host, интерфейс NOIR / CHAMPAGNE и сборочная инфраструктура — проект Genesis Plus GX for Xbox 360 (FREEBOOT/RUS).");
    ImGui::Spacing();
    ImGui::Text("Технологии");
    ImGui::BulletText("xSDK / XenosWorks — Xbox 360 toolchain и низкоуровневый backend.");
    ImGui::BulletText("Dear ImGui — интерфейс лаунчера; автор Omar Cornut и contributors.");
    ImGui::BulletText("Libretro — API интеграции эмуляторного ядра.");
    ImGui::Spacing();
    ImGui::Separator();
    ImGui::TextDisabled("Сторонние компоненты сохраняют собственные лицензии и авторские права.");
    ImGui::TextDisabled("Версия сборки и контрольные суммы указаны в BUILD_MANIFEST.txt.");
    ImGui::EndChild();
}

static void draw_exit_confirmation()
{
    if (!g_exit_confirmation)
        return;
    ImGui::OpenPopup("ВЫХОД ИЗ ЭМУЛЯТОРА");
    ImGui::SetNextWindowSize(ImVec2(480.0f, 190.0f));
    if (ImGui::BeginPopupModal("ВЫХОД ИЗ ЭМУЛЯТОРА", nullptr,
            ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings)) {
        ImGui::TextWrapped("Закрыть Genesis Plus GX и вернуться в оболочку Xbox 360?");
        ImGui::Spacing();
        if (ImGui::Button("ВЫЙТИ", ImVec2(210.0f, 48.0f))) {
            (void)save_settings(false);
            (void)save_launcher_state();
            g_quit = true;
            g_exit_confirmation = false;
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("ОТМЕНА", ImVec2(210.0f, 48.0f))) {
            g_exit_confirmation = false;
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

static void draw_settings()
{
    draw_header();

    constexpr float margin = 24.0f;
    constexpr float panel_top = 82.0f;
    constexpr float bottom_margin = 34.0f;
    constexpr float column_gap = 14.0f;
    constexpr float footer_height = 42.0f;
    constexpr float row_height = 46.0f;

    const float screen_width = static_cast<float>(g_width);
    const float screen_height = static_cast<float>(g_height);
    const float shell_width = screen_width - 2.0f * margin;
    const float shell_height =
        screen_height > panel_top + bottom_margin + 300.0f
            ? screen_height - panel_top - bottom_margin
            : 300.0f;

    ImGui::SetCursorPos(ImVec2(margin, panel_top));
    ImGui::BeginChild("##settings-shell",
                      ImVec2(shell_width, shell_height), true);

    const gx_settings_page_id page =
        gx_settings_menu_current_page(&g_settings_menu);
    const std::size_t count = gx_settings_menu_item_count(&g_settings_menu);
    const std::size_t selected =
        gx_settings_menu_selected_index(&g_settings_menu);
    gx_settings_menu_item_view selected_item = {};
    const bool has_selected =
        count > 0U &&
        gx_settings_menu_get_item(&g_settings_menu, selected, &selected_item);

    ImGui::TextColored(ImVec4(0.82f, 0.69f, 0.43f, 1.0f),
                       "НАСТРОЙКИ  /  %s",
                       gx_settings_menu_page_title(page));
    ImGui::TextDisabled("D-PAD / СТИКИ — НАВИГАЦИЯ     A — ВЫБРАТЬ     B — НАЗАД");
    ImGui::Separator();

    const ImVec2 body_available = ImGui::GetContentRegionAvail();
    const float panels_height =
        body_available.y > footer_height + 120.0f
            ? body_available.y - footer_height - 10.0f
            : body_available.y;
    const float columns_width = body_available.x - column_gap;
    const float list_width = columns_width * 0.62f;
    const float description_width = columns_width - list_width;

    /* LEFT COLUMN: labels and values are drawn in separate aligned regions. */
    ImGui::BeginChild("##settings-list",
                      ImVec2(list_width, panels_height), true);
    ImGui::TextDisabled("ПАРАМЕТР");
    ImGui::Separator();
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8.0f, 4.0f));
    for (std::size_t i = 0U; i < count; ++i) {
        gx_settings_menu_item_view item = {};
        if (!gx_settings_menu_get_item(&g_settings_menu, i, &item))
            continue;

        if (item.kind == GX_SETTINGS_ITEM_SEPARATOR) {
            ImGui::Separator();
            continue;
        }

        const char *value = settings_value_text(item);
        ImGui::PushID(static_cast<int>(i));
        if (!item.enabled)
            ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 0.48f);

        (void)ImGui::Selectable(
            "##settings-row", i == selected,
            ImGuiSelectableFlags_None, ImVec2(0.0f, row_height));

        const ImVec2 row_min = ImGui::GetItemRectMin();
        const ImVec2 row_max = ImGui::GetItemRectMax();
        const float text_y = row_min.y +
            (row_height - ImGui::GetTextLineHeight()) * 0.5f;
        ImDrawList *draw_list = ImGui::GetWindowDrawList();

        if (i == selected) {
            draw_list->AddRectFilled(
                ImVec2(row_min.x + 3.0f, row_min.y + 6.0f),
                ImVec2(row_min.x + 6.0f, row_max.y - 6.0f),
                ImGui::GetColorU32(ImGuiCol_CheckMark), 2.0f);
        }

        const char *label =
            item.label != nullptr ? item.label : "Параметр";
        const float value_width =
            value[0] != '\0'
                ? ImGui::CalcTextSize(value).x
                : 0.0f;
        const float value_column_width = 238.0f;
        const float label_x = row_min.x + 16.0f;
        const float value_left = row_max.x - value_column_width - 12.0f;
        const float value_x = row_max.x - 14.0f -
            (value_width < value_column_width
                ? value_width : value_column_width);

        draw_list->PushClipRect(
            ImVec2(label_x, row_min.y + 2.0f),
            ImVec2(value_left - 8.0f, row_max.y - 2.0f), true);
        draw_list->AddText(
            ImVec2(label_x, text_y),
            ImGui::GetColorU32(
                item.enabled ? ImGuiCol_Text : ImGuiCol_TextDisabled),
            label);
        draw_list->PopClipRect();

        if (value[0] != '\0') {
            draw_list->PushClipRect(
                ImVec2(value_left, row_min.y + 2.0f),
                ImVec2(row_max.x - 8.0f, row_max.y - 2.0f), true);
            draw_list->AddText(
                ImVec2(value_x, text_y),
                ImGui::GetColorU32(
                    i == selected ? ImGuiCol_CheckMark : ImGuiCol_TextDisabled),
                value);
            draw_list->PopClipRect();
        }

        if (i == selected)
            ImGui::SetScrollHereY(0.5f);
        if (!item.enabled)
            ImGui::PopStyleVar();
        ImGui::PopID();
    }
    ImGui::PopStyleVar();
    ImGui::EndChild();

    /* RIGHT COLUMN: one stable description surface, never competing for width. */
    ImGui::SameLine(0.0f, column_gap);
    ImGui::BeginChild("##settings-description",
                      ImVec2(description_width, panels_height), true);
    ImGui::TextColored(ImVec4(0.82f, 0.69f, 0.43f, 1.0f),
                       "ОПИСАНИЕ");
    ImGui::Separator();

    if (has_selected) {
        ImGui::TextWrapped("%s",
            selected_item.label != nullptr ? selected_item.label : "");
        ImGui::Spacing();
        const char *selected_value = settings_value_text(selected_item);
        if (selected_value[0] != '\0') {
            ImGui::TextColored(ImVec4(0.91f, 0.78f, 0.54f, 1.0f),
                               "%s", selected_value);
            ImGui::Spacing();
        }
        if (selected_item.help != nullptr)
            ImGui::TextWrapped("%s", selected_item.help);
        if (!selected_item.enabled) {
            ImGui::Spacing();
            ImGui::TextDisabled(
                "Этот параметр недоступен в текущем режиме.");
        }
    } else {
        ImGui::TextDisabled(
            "В этом разделе пока нет доступных параметров.");
    }

    ImGui::Spacing();
    ImGui::Separator();
    if (gx_settings_menu_confirmation_pending(&g_settings_menu)) {
        ImGui::TextColored(ImVec4(0.95f, 0.72f, 0.35f, 1.0f),
                           "%s",
                           gx_settings_menu_confirmation_title(&g_settings_menu));
        ImGui::TextWrapped("%s",
            gx_settings_menu_confirmation_message(&g_settings_menu));
        ImGui::TextDisabled("A — ПОДТВЕРДИТЬ     B — ОТМЕНИТЬ");
    } else if (g_settings_saved_notice) {
        ImGui::TextDisabled("✓ НАСТРОЙКИ СОХРАНЕНЫ");
    } else {
        ImGui::TextDisabled(
            "Изменения применяются сразу. Сохранение выполняется при выходе.");
    }
    ImGui::EndChild();

    ImGui::Separator();
    ImGui::TextDisabled(
        "ЛЕВЫЙ СТИК / D-PAD — ВЫБОР     ПРАВЫЙ СТИК — ИЗМЕНЕНИЕ / БЫСТРАЯ НАВИГАЦИЯ     "
        "A — ПОДТВЕРДИТЬ     B — НАЗАД");
    ImGui::EndChild();
}

static void draw_game()
{
    ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f));
    ImGui::SetNextWindowSize(ImVec2(static_cast<float>(g_width),
                                    static_cast<float>(g_height)));
    ImGui::Begin("##game-view", nullptr,
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav);

    if (g_video.has_frame()) {
        gx_video_settings default_settings;
        const gx_video_settings *video_settings =
            gx_libretro_host_get_video_settings(&g_host);
        gx_video_viewport viewport;

        if (video_settings == nullptr) {
            gx_video_settings_init(&default_settings);
            video_settings = &default_settings;
        }

        /* Use the tested 64-bit viewport policy; preserve aspect and center it. */
        if (gx_video_settings_compute_viewport(
                video_settings, g_width, g_height, &viewport)) {
            g_video.draw_game_image(
                static_cast<float>(viewport.x),
                static_cast<float>(viewport.y),
                static_cast<float>(viewport.width),
                static_cast<float>(viewport.height),
                video_settings->smoothing_enabled);
        }
    }

    if (gx_libretro_host_quick_menu_open(&g_host)) {
        const float quick_width = 560.0f;
        const float quick_height = 540.0f;
        ImGui::SetNextWindowPos(ImVec2(
            (static_cast<float>(g_width) - quick_width) * 0.5f,
            (static_cast<float>(g_height) - quick_height) * 0.5f));
        ImGui::SetNextWindowSize(ImVec2(quick_width, quick_height));
        ImGui::Begin("БЫСТРОЕ МЕНЮ", nullptr,
            ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings);
        ImGui::TextColored(ImVec4(0.88f, 0.73f, 0.46f, 1.0f),
                           "ИГРА ПРИОСТАНОВЛЕНА");
        ImGui::TextDisabled("L3 + R3  /  БЫСТРЫЙ ДОСТУП");
        ImGui::Separator();
        if (ImGui::Button("ПРОДОЛЖИТЬ ИГРУ", ImVec2(-1.0f, 46.0f))) {
            g_reset_confirmation = false;
            g_unload_game_confirmation = false;
            g_load_state_confirmation = false;
            (void)save_settings(false);
            (void)gx_libretro_host_resume_game(&g_host);
        }
        if (ImGui::Button(
                g_host.audio_muted ? "ВКЛЮЧИТЬ ЗВУК" : "ВЫКЛЮЧИТЬ ЗВУК",
                ImVec2(-1.0f, 38.0f))) {
            gx_libretro_host_set_audio_muted(&g_host, !g_host.audio_muted);
            mark_settings_dirty();
            apply_audio_settings();
        }
        int quick_volume = static_cast<int>(g_host.audio_volume_percent);
        ImGui::SetNextItemWidth(-1.0f);
        if (ImGui::SliderInt("ГРОМКОСТЬ", &quick_volume, 0, 100, "%d%%")) {
            if (gx_libretro_host_set_audio_volume(
                    &g_host, static_cast<unsigned>(quick_volume))) {
                mark_settings_dirty();
                apply_audio_settings();
            }
        }

        const bool save_state_supported =
            g_persistence_ready &&
            gx_libretro_host_serialize_size(&g_host) > 0U;
        if (save_state_supported) {
            if (ImGui::Button("СОХРАНИТЬ СОСТОЯНИЕ", ImVec2(-1.0f, 40.0f)))
                (void)save_current_state();

            if (!g_load_state_confirmation) {
                if (ImGui::Button("ЗАГРУЗИТЬ СОСТОЯНИЕ", ImVec2(-1.0f, 40.0f))) {
                    g_reset_confirmation = false;
                    g_unload_game_confirmation = false;
                    g_load_state_confirmation = true;
                }
            } else {
                ImGui::TextWrapped(
                    "Загрузить сохранение для этой игры? Текущий прогресс "
                    "будет заменён состоянием из файла.");
                const float state_button_width =
                    (ImGui::GetContentRegionAvail().x - 10.0f) * 0.5f;
                if (ImGui::Button(
                        "ЗАГРУЗИТЬ", ImVec2(state_button_width, 40.0f))) {
                    (void)load_current_state();
                    g_load_state_confirmation = false;
                }
                ImGui::SameLine(0.0f, 10.0f);
                if (ImGui::Button(
                        "ОТМЕНА", ImVec2(state_button_width, 40.0f)))
                    g_load_state_confirmation = false;
            }
        } else {
            ImGui::TextDisabled("СОХРАНЕНИЕ СОСТОЯНИЯ НЕДОСТУПНО");
        }

        if (g_quick_menu_status[0] != '\0')
            ImGui::TextWrapped("%s", g_quick_menu_status);

        if (ImGui::Button("ПЕРЕЗАПУСТИТЬ ИГРУ", ImVec2(-1.0f, 42.0f))) {
            g_load_state_confirmation = false;
            g_unload_game_confirmation = false;
            g_reset_confirmation = true;
        }
        if (g_reset_confirmation) {
            ImGui::TextWrapped("Перезапустить текущую игру? Текущий игровой прогресс может быть потерян.");
            const float confirm_width =
                (ImGui::GetContentRegionAvail().x - 10.0f) * 0.5f;
            if (ImGui::Button("ПОДТВЕРДИТЬ", ImVec2(confirm_width, 44.0f))) {
                (void)gx_libretro_host_reset(&g_host);
                g_reset_confirmation = false;
            }
            ImGui::SameLine(0.0f, 10.0f);
            if (ImGui::Button("ОТМЕНА", ImVec2(confirm_width, 44.0f)))
                g_reset_confirmation = false;
        }
        if (!g_unload_game_confirmation) {
            if (ImGui::Button("В БИБЛИОТЕКУ", ImVec2(-1.0f, 42.0f))) {
                g_reset_confirmation = false;
                g_load_state_confirmation = false;
                g_unload_game_confirmation = true;
            }
        } else {
            ImGui::TextWrapped(
                "Выйти из текущей игры и вернуться в библиотеку? "
                "Неподтверждённый игровой прогресс может быть потерян.");
            const float confirm_width =
                (ImGui::GetContentRegionAvail().x - 10.0f) * 0.5f;
            if (ImGui::Button("ВЫЙТИ", ImVec2(confirm_width, 44.0f))) {
                (void)save_settings(false);
                (void)save_launcher_state();
                /* Avoid turning a held Quick Menu chord/button into a new launcher action. */
                g_previous_buttons = g_host.input.physical[0].gamepad.buttons;
                g_settings_chord_latched =
                    (g_previous_buttons & (INPUT_GAMEPAD_LEFT_THUMB |
                                           INPUT_GAMEPAD_RIGHT_THUMB)) ==
                    (INPUT_GAMEPAD_LEFT_THUMB | INPUT_GAMEPAD_RIGHT_THUMB);
                gx_libretro_host_unload_game(&g_host);
                g_settings_page = false;
                g_reset_confirmation = false;
                g_load_state_confirmation = false;
                g_unload_game_confirmation = false;
            }
            ImGui::SameLine(0.0f, 10.0f);
            if (ImGui::Button("ОСТАТЬСЯ", ImVec2(confirm_width, 44.0f)))
                g_unload_game_confirmation = false;
        }
        ImGui::TextDisabled("D-PAD / СТИКИ — ВЫБОР     A — ПОДТВЕРДИТЬ");
        ImGui::End();
    }
    ImGui::End();
}

static void shutdown_runtime()
{
    (void)save_settings(false);
    (void)save_launcher_state();
    if (g_core_ready) {
        gx_libretro_host_deinit(&g_host);
        g_core_ready = false;
    }
    if (g_audio_ready) {
        g_audio.shutdown();
        g_audio_ready = false;
    }
    if (g_imgui_backend_ready) {
        ImGui_ImplXsdk_Shutdown();
        g_imgui_backend_ready = false;
    }
    if (g_imgui_context_ready) {
        ImGui::DestroyContext();
        g_imgui_context_ready = false;
    }
    if (g_cover_texture_allocated) {
        if (xsdk_gpu_fence_done(g_cover_fence))
            xsdk_texture_free(&g_cover_texture);
        g_cover_texture_allocated = false;
    }
    if (g_video_ready) {
        g_video.shutdown();
        g_video_ready = false;
    }
    if (g_present_ready) {
        xsdk_present_close();
        g_present_ready = false;
    }
    if (g_gpu_ready) {
        xsdk_gpu_close();
        g_gpu_ready = false;
    }
}

} // namespace

int main()
{
    xsdk_splash_show(1000U);

    if (!NT_SUCCESS(xsdk_gpu_open()))
        return 1;
    g_gpu_ready = true;

    if (!NT_SUCCESS(xsdk_present_open(
            XSDK_DISPLAY_720P, 2U, 1U, &g_width, &g_height))) {
        shutdown_runtime();
        return 1;
    }
    g_present_ready = true;

    if (!g_video.init()) {
        shutdown_runtime();
        return 1;
    }
    g_video_ready = true;

    if (!g_audio.init()) {
        shutdown_runtime();
        return 1;
    }
    g_audio_ready = true;

    ImGui::CreateContext();
    g_imgui_context_ready = true;
    setup_style();
    if (!ImGui_ImplXsdk_Init()) {
        shutdown_runtime();
        return 1;
    }
    g_imgui_backend_ready = true;

    if (!setup_core()) {
        shutdown_runtime();
        return 1;
    }
    g_core_ready = true;

    if (!ensure_save_directory())
        std::printf("[Genesis] Save directory is unavailable: %s\\n", kSaveRoot);
    load_settings();
    apply_audio_settings();
    gx_settings_menu_init(&g_settings_menu, &g_host,
                          settings_changed, nullptr);
    apply_video_shader_profile();
    (void)gx_settings_menu_show(&g_settings_menu);
    scan_rom_library();

    while (!g_quit) {
        if (gx_libretro_host_is_loaded(&g_host)) {
            /*
             * run_frame owns the one XInput sample for this emulation frame.
             * Do not poll once here and again inside run_frame: ImGui and the
             * quick menu consume the same cached sample later in this loop.
             */
            gx_quick_menu_event ignored = GX_QUICK_MENU_EVENT_NONE;
            (void)gx_libretro_host_run_frame(&g_host, &ignored);
        } else {
            /* The launcher still needs one fresh sample while no ROM is loaded. */
            (void)gx_libretro_host_poll_input(&g_host);
        }

        (void)g_video.upload_pending();

        if (g_settings_page)
            ImGui::GetIO().ConfigFlags &= ~ImGuiConfigFlags_NavEnableGamepad;
        else
            ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;

        if (g_host.input.sampled)
            ImGui_ImplXsdk_ProcessGamepad(&g_host.input.physical[0].gamepad);

        if (!gx_libretro_host_is_loaded(&g_host))
            process_launcher_input();

        apply_menu_style();
        ImGui_ImplXsdk_NewFrame(g_width, g_height);
        ImGui::NewFrame();
        if (gx_libretro_host_is_loaded(&g_host)) {
            /* The gameplay viewport owns its own full-screen ImGui window. */
            draw_game();
        } else {
            /*
             * All launcher screens and child panels share one real parent
             * window. This keeps BeginChild/SetCursorPos calls valid and
             * anchors the complete UI to the same 1280x720 coordinate grid.
             */
            ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f));
            ImGui::SetNextWindowSize(ImVec2(
                static_cast<float>(g_width),
                static_cast<float>(g_height)));
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,
                                ImVec2(0.0f, 0.0f));
            ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
            const bool root_visible = ImGui::Begin(
                "##frontend-root", nullptr,
                ImGuiWindowFlags_NoDecoration |
                ImGuiWindowFlags_NoMove |
                ImGuiWindowFlags_NoResize |
                ImGuiWindowFlags_NoSavedSettings);
            ImGui::PopStyleVar(3);

            if (root_visible) {
                if (g_settings_page)
                    draw_settings();
                else if (g_achievements_page)
                    draw_achievements();
                else if (g_authors_page)
                    draw_authors();
                else
                    draw_game_library();

                draw_exit_confirmation();
            }
            ImGui::End();
        }
        ImGui::Render();

        uint32_t backbuffer = 0U;
        if (NT_SUCCESS(xsdk_present_begin(&backbuffer, 100U)) &&
            backbuffer != 0U) {
            xsdk_gpu_set_target(g_width, g_height);
            if (gx_libretro_host_is_loaded(&g_host))
                (void)g_video.render_shader_pass(
                    static_cast<float>(g_width),
                    static_cast<float>(g_height));
            ImGui_ImplXsdk_RenderDrawData(ImGui::GetDrawData());
            xsdk_gpu_resolve(backbuffer, g_width, g_height, 0xFF080B12U);
            xsdk_present_end();
            if (gx_libretro_host_is_loaded(&g_host))
                g_video.mark_current_texture_used();
            if (g_cover_drawn) {
                g_cover_fence = xsdk_gpu_fence();
                g_cover_drawn = false;
            }
        }

        gx_libretro_host_end_frontend_frame(&g_host);
    }

    shutdown_runtime();
    return 0;
}
