#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <cerrno>
#include <sys/stat.h>
#include <libretro.h>

#include "imgui.h"
#include "imgui_impl_xsdk.h"

#include "menu/library_menu_imgui.hpp"
#include "menu/library_menu.h"
#include "library/rom_scanner.h"
#include "platform/xbox360/background_dds.hpp"
#include "core/genesis_plus_gx_static.h"
#include "core/genesis_plus_gx_host.h"

#include "xsdk/gpu.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/present.h"
#include "xsdk/splash.h"


namespace {
constexpr uint32_t kSplashMs = 1200;
constexpr uint32_t kFrameTimeoutMs = 5000;
constexpr uint32_t kClearArgb = 0xFF050B1E;
constexpr uint32_t kFilterCount = GX_LIBRARY_FILTER_COUNT;
constexpr char kConfigPath[] = "game:/config/genesis_pro.cfg";
constexpr char kConfigTempPath[] = "game:/config/genesis_pro.cfg.tmp";
constexpr char kFavoritesPath[] = "game:/config/genesis_pro_favorites.cfg";
constexpr char kFavoritesTempPath[] = "game:/config/genesis_pro_favorites.cfg.tmp";

constexpr unsigned kBindableRetroButtons[] = {
    RETRO_DEVICE_ID_JOYPAD_B, RETRO_DEVICE_ID_JOYPAD_Y,
    RETRO_DEVICE_ID_JOYPAD_SELECT, RETRO_DEVICE_ID_JOYPAD_START,
    RETRO_DEVICE_ID_JOYPAD_UP, RETRO_DEVICE_ID_JOYPAD_DOWN,
    RETRO_DEVICE_ID_JOYPAD_LEFT, RETRO_DEVICE_ID_JOYPAD_RIGHT,
    RETRO_DEVICE_ID_JOYPAD_A, RETRO_DEVICE_ID_JOYPAD_X,
    RETRO_DEVICE_ID_JOYPAD_L, RETRO_DEVICE_ID_JOYPAD_R,
    RETRO_DEVICE_ID_JOYPAD_L3, RETRO_DEVICE_ID_JOYPAD_R3
};
constexpr const char* kBindableLabels[] = {
    "B", "Y", "BACK", "START", "UP", "DOWN", "LEFT", "RIGHT",
    "A", "X", "LB", "RB", "L3", "R3"
};
constexpr uint16_t kPhysicalButtonMasks[] = {
    INPUT_GAMEPAD_A, INPUT_GAMEPAD_B, INPUT_GAMEPAD_X, INPUT_GAMEPAD_Y,
    INPUT_GAMEPAD_BACK, INPUT_GAMEPAD_START,
    INPUT_GAMEPAD_DPAD_UP, INPUT_GAMEPAD_DPAD_DOWN,
    INPUT_GAMEPAD_DPAD_LEFT, INPUT_GAMEPAD_DPAD_RIGHT,
    INPUT_GAMEPAD_LEFT_SHOULDER, INPUT_GAMEPAD_RIGHT_SHOULDER,
    INPUT_GAMEPAD_LEFT_THUMB, INPUT_GAMEPAD_RIGHT_THUMB
};

int parse_config_int(const char* value, int minimum, int maximum, int fallback)
{
    if (value == nullptr || value[0] == '\0')
        return fallback;
    char* end = nullptr;
    const long parsed = std::strtol(value, &end, 10);
    if (end == value || *end != '\0' || parsed < minimum || parsed > maximum)
        return fallback;
    return static_cast<int>(parsed);
}

bool is_bindable_retro_button(unsigned button)
{
    for (unsigned id : kBindableRetroButtons)
        if (id == button)
            return true;
    return false;
}

void load_frontend_config(gx_imgui::MenuSettings* settings, int* save_slot)
{
    if (settings == nullptr || save_slot == nullptr)
        return;
    FILE* file = std::fopen(kConfigPath, "rb");
    if (file == nullptr)
        return;

    char line[256];
    while (std::fgets(line, sizeof(line), file) != nullptr) {
        char* equals = std::strchr(line, '=');
        if (equals == nullptr)
            continue;
        *equals++ = '\0';
        line[std::strcspn(line, "\r\n")] = '\0';
        equals[std::strcspn(equals, "\r\n")] = '\0';
        if (line[0] == '\0' || equals[0] == '\0')
            continue;

        if (std::strcmp(line, "video_filter") == 0)
            settings->video_filter = parse_config_int(equals, 0, 1, settings->video_filter);
        else if (std::strcmp(line, "scaling") == 0)
            settings->scaling = parse_config_int(equals, 0, 3, settings->scaling);
        else if (std::strcmp(line, "aspect") == 0)
            settings->aspect = parse_config_int(equals, 0, 1, settings->aspect);
        else if (std::strcmp(line, "overscan_percent") == 0)
            settings->overscan_percent = parse_config_int(equals, 0, 8, settings->overscan_percent);
        else if (std::strcmp(line, "audio_volume") == 0)
            settings->audio_volume = parse_config_int(equals, 0, 100, settings->audio_volume);
        else if (std::strcmp(line, "audio_mute") == 0)
            settings->audio_mute = parse_config_int(equals, 0, 1, settings->audio_mute ? 1 : 0) != 0;
        else if (std::strcmp(line, "library_sort") == 0)
            settings->library_sort = parse_config_int(equals, 0,
                static_cast<int>(GX_LIBRARY_SORT_COUNT) - 1, settings->library_sort);
        else if (std::strcmp(line, "favorites_only") == 0)
            settings->favorites_only = parse_config_int(equals, 0, 1,
                settings->favorites_only ? 1 : 0) != 0;
        else if (std::strcmp(line, "save_slot") == 0)
            *save_slot = parse_config_int(equals, 0, 9, *save_slot);
        else if (std::strncmp(line, "core.", 5U) == 0)
            (void)gx_gpgx_core_option_set(line + 5U, equals);
        else if (std::strncmp(line, "bind.", 5U) == 0) {
            unsigned port = 0U;
            unsigned button = 0U;
            if (std::sscanf(line, "bind.p%u.%u", &port, &button) == 2 &&
                port < 2U && is_bindable_retro_button(button)) {
                char* end = nullptr;
                const unsigned long mask = std::strtoul(equals, &end, 0);
                if (end != equals && *end == '\0' && mask <= 0xFFFFUL)
                    (void)gx_gpgx_set_button_mapping(port, button,
                        static_cast<uint16_t>(mask));
            }
        }
    }
    std::fclose(file);
}

void load_library_favorites(gx_rom_library* library)
{
    if (library == nullptr)
        return;

    for (size_t i = 0U; i < library->game_count; ++i)
        library->games[i].favorite = false;

    FILE* file = std::fopen(kFavoritesPath, "rb");
    if (file == nullptr)
        return;

    char line[64];
    while (std::fgets(line, sizeof(line), file) != nullptr) {
        char* equals = std::strchr(line, '=');
        if (equals == nullptr)
            continue;
        *equals++ = '\0';
        line[std::strcspn(line, "\r\n")] = '\0';
        equals[std::strcspn(equals, "\r\n")] = '\0';
        if (std::strlen(line) != 8U || parse_config_int(equals, 0, 1, 0) != 1)
            continue;

        for (size_t i = 0U; i < library->game_count; ++i) {
            const char* crc32 = library->games[i].crc32;
            if (crc32 != nullptr && std::strcmp(crc32, line) == 0)
                library->games[i].favorite = true;
        }
    }
    std::fclose(file);
}

bool save_library_favorites(const gx_rom_library& library)
{
    (void)mkdir("game:/config", 0777);
    FILE* file = std::fopen(kFavoritesTempPath, "wb");
    if (file == nullptr)
        return false;

    bool ok = true;
    for (size_t i = 0U; ok && i < library.game_count; ++i) {
        const gx_library_game& game = library.games[i];
        if (!game.favorite || game.crc32 == nullptr ||
            std::strlen(game.crc32) != 8U)
            continue;
        ok = std::fprintf(file, "%s=1\n", game.crc32) > 0;
    }

    ok = ok && std::fflush(file) == 0;
    ok = std::fclose(file) == 0 && ok;
    if (!ok) {
        std::remove(kFavoritesTempPath);
        return false;
    }
    if (std::rename(kFavoritesTempPath, kFavoritesPath) == 0)
        return true;
    if (std::remove(kFavoritesPath) == 0 &&
        std::rename(kFavoritesTempPath, kFavoritesPath) == 0)
        return true;
    std::remove(kFavoritesTempPath);
    return false;
}

bool save_frontend_config(const gx_imgui::MenuSettings& settings, int save_slot)
{
    (void)mkdir("game:/config", 0777);
    FILE* file = std::fopen(kConfigTempPath, "wb");
    if (file == nullptr)
        return false;

    bool ok = true;
    ok = ok && std::fprintf(file, "video_filter=%d\n", settings.video_filter) > 0;
    ok = ok && std::fprintf(file, "scaling=%d\n", settings.scaling) > 0;
    ok = ok && std::fprintf(file, "aspect=%d\n", settings.aspect) > 0;
    ok = ok && std::fprintf(file, "overscan_percent=%d\n", settings.overscan_percent) > 0;
    ok = ok && std::fprintf(file, "audio_volume=%d\n", settings.audio_volume) > 0;
    ok = ok && std::fprintf(file, "audio_mute=%d\n", settings.audio_mute ? 1 : 0) > 0;
    ok = ok && std::fprintf(file, "library_sort=%d\n", settings.library_sort) > 0;
    ok = ok && std::fprintf(file, "favorites_only=%d\n", settings.favorites_only ? 1 : 0) > 0;
    ok = ok && std::fprintf(file, "save_slot=%d\n", save_slot) > 0;

    for (size_t i = 0U; ok && i < gx_gpgx_core_option_count(); ++i) {
        const gx_core_option* option = gx_gpgx_core_option_at(i);
        if (option != nullptr && option->selected_index < option->value_count)
            ok = std::fprintf(file, "core.%s=%s\n", option->key,
                              option->values[option->selected_index]) > 0;
    }
    for (unsigned port = 0U; ok && port < 2U; ++port) {
        for (unsigned button : kBindableRetroButtons) {
            const uint16_t mask = gx_gpgx_get_button_mapping(port, button);
            ok = std::fprintf(file, "bind.p%u.%u=0x%04X\n",
                              port, button, static_cast<unsigned>(mask)) > 0;
            if (!ok)
                break;
        }
    }

    ok = ok && std::fflush(file) == 0;
    ok = std::fclose(file) == 0 && ok;
    if (!ok) {
        std::remove(kConfigTempPath);
        return false;
    }
    if (std::rename(kConfigTempPath, kConfigPath) == 0)
        return true;
    if (std::remove(kConfigPath) == 0 &&
        std::rename(kConfigTempPath, kConfigPath) == 0)
        return true;
    std::remove(kConfigTempPath);
    return false;
}

void draw_core_options_tab()
{
    const size_t count = gx_gpgx_core_option_count();
    if (count == 0U) {
        ImGui::TextDisabled("ЯДРО НЕ ПРЕДОСТАВИЛО ПАРАМЕТРЫ.");
        return;
    }
    ImGui::BeginChild("##genesis_core_options", ImVec2(0.0f, 0.0f), false);
    for (size_t i = 0U; i < count; ++i) {
        const gx_core_option* option = gx_gpgx_core_option_at(i);
        if (option == nullptr || option->value_count == 0U ||
            option->selected_index >= option->value_count)
            continue;
        ImGui::PushID(static_cast<int>(i));
        ImGui::Text("%s", option->description);
        ImGui::SetNextItemWidth(420.0f);
        if (ImGui::BeginCombo(option->key, option->values[option->selected_index])) {
            for (size_t value = 0U; value < option->value_count; ++value) {
                const bool selected = value == option->selected_index;
                if (ImGui::Selectable(option->values[value], selected))
                    (void)gx_gpgx_core_option_select(i, value);
                if (selected)
                    ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }
        ImGui::Separator();
        ImGui::PopID();
    }
    ImGui::EndChild();
}

void draw_controls_tab(int* player, int* target_button,
                       bool* capture, unsigned* capture_player,
                       unsigned* capture_button, bool* capture_dirty)
{
    static const char* const players[] = { "ИГРОК 1", "ИГРОК 2" };
    int target_index = 0;
    for (size_t i = 0U; i < sizeof(kBindableRetroButtons) / sizeof(kBindableRetroButtons[0]); ++i)
        if (kBindableRetroButtons[i] == static_cast<unsigned>(*target_button))
            target_index = static_cast<int>(i);

    ImGui::Combo("ПОРТ", player, players, 2);
    ImGui::Combo("КНОПКА ЭМУЛЯТОРА", &target_index,
                 kBindableLabels, static_cast<int>(sizeof(kBindableLabels) / sizeof(kBindableLabels[0])));
    *target_button = static_cast<int>(kBindableRetroButtons[target_index]);

    const uint16_t mapping = gx_gpgx_get_button_mapping(
        static_cast<unsigned>(*player), static_cast<unsigned>(*target_button));
    ImGui::Text("ТЕКУЩЕЕ НАЗНАЧЕНИЕ: 0x%04X", static_cast<unsigned>(mapping));
    if (ImGui::Button("НАЗНАЧИТЬ КНОПКУ", ImVec2(260.0f, 42.0f))) {
        *capture = true;
        *capture_player = static_cast<unsigned>(*player);
        *capture_button = static_cast<unsigned>(*target_button);
        *capture_dirty = false;
    }
    if (*capture)
        ImGui::TextColored(ImVec4(0.35f, 0.85f, 1.0f, 1.0f),
                           "НАЖМИТЕ ФИЗИЧЕСКУЮ КНОПКУ НА ВЫБРАННОМ ГЕЙМПАДЕ.");
    ImGui::TextDisabled("ПОДДЕРЖИВАЮТСЯ ABXY, D-PAD, LB/RB, START/BACK, L3/R3.");
}

void draw_overlay_video(gx_imgui::MenuSettings* settings)
{
    static const char* const filters[] = { "NEAREST", "BILINEAR" };
    static const char* const scales[] = { "ORIGINAL", "INTEGER", "FIT", "STRETCH" };
    static const char* const aspects[] = { "4:3", "16:9" };
    ImGui::Combo("ВИДЕОФИЛЬТР", &settings->video_filter, filters, 2);
    ImGui::Combo("МАСШТАБ", &settings->scaling, scales, 4);
    ImGui::Combo("ASPECT RATIO", &settings->aspect, aspects, 2);
    ImGui::SliderInt("OVERSCAN", &settings->overscan_percent, 0, 8, "%d%%");
    ImGui::TextDisabled("CRT / SCANLINES НЕ ВКЛЮЧЕНЫ: XENOS RUNTIME PASS НЕ ПОДКЛЮЧЁН.");
}

}

int main()
{
    xsdk_log_write("GENESIS PRO: boot");
    const unsigned core_api = gx_genesis_plus_gx_linked_api_version();
    xsdk_log_write("GENESIS PRO: static Genesis Plus GX archive linked; libretro API %u",
                   core_api);

    const NTSTATUS splash = xsdk_splash_show(kSplashMs);
    if (!NT_SUCCESS(splash)) {
        xsdk_log_write("GENESIS PRO: splash failed 0x%08X",
                       static_cast<unsigned>(splash));
        // xsdk_gpu_open can time out after the ring and writeback memory have
        // been handed to the command processor. In that case XSDK deliberately
        // keeps those allocations alive; opening the GPU again would hit
        // xsdk_gpu_open's !ring assertion and could free memory still in use.
        xsdk_log_write("GENESIS PRO: stopping after splash GPU failure; refusing unsafe GPU re-open");
        return 1;
    }

    NTSTATUS status = xsdk_gpu_open();
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("GENESIS PRO: xsdk_gpu_open failed 0x%08X",
                       static_cast<unsigned>(status));
        return 1;
    }

    uint32_t width = 0U;
    uint32_t height = 0U;
    status = xsdk_present_open(XSDK_DISPLAY_720P, 3, 1, &width, &height);
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("GENESIS PRO: xsdk_present_open failed 0x%08X",
                       static_cast<unsigned>(status));
        xsdk_gpu_close();
        return 1;
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
    io.IniFilename = nullptr;
    ImGui::StyleColorsDark();
    ImGui::GetStyle().FontSizeBase = 19.0f;

    if (!ImGui_ImplXsdk_Init()) {
        xsdk_log_write("GENESIS PRO: ImGui_ImplXsdk_Init failed");
        ImGui::DestroyContext();
        xsdk_present_close();
        xsdk_gpu_close();
        return 1;
    }

    gx_xbox360_background background{};
    gx_xbox360_background selected_cover{};
    char loaded_cover_path[1024] = {};
    if (!gx_xbox360_background_load(&background,
                                    "assets/background/menu_background.dds")) {
        xsdk_log_write("GENESIS PRO: DDS background unavailable; UI fallback background will be used");
    }

    gx_rom_library library{};
    char scan_error[160] = {};
    bool scan_ok = gx_rom_library_scan(&library, "game:/roms",
                                       scan_error, sizeof(scan_error));
    if (scan_ok)
        load_library_favorites(&library);
    xsdk_log_write("GENESIS PRO: ROM scan %s, %u entries",
                   scan_ok ? "complete" : "failed",
                   static_cast<unsigned>(library.game_count));
    if (!scan_ok)
        xsdk_log_write("GENESIS PRO: ROM scan detail: %s", scan_error);

    gx_library_menu menu{};
    gx_library_menu_init(&menu, library.games, library.game_count);

    gx_imgui::MenuSettings settings{};
    const bool core_ready = gx_gpgx_initialize();
    int save_slot = 0;
    load_frontend_config(&settings, &save_slot);
    (void)gx_library_menu_set_sort(&menu,
        static_cast<gx_library_sort>(settings.library_sort));
    (void)gx_library_menu_set_favorites_only(&menu, settings.favorites_only);
    gx_gpgx_set_audio_mix(static_cast<unsigned>(settings.audio_volume),
                          settings.audio_mute);

    char status_text[192] = {};
    std::snprintf(status_text, sizeof(status_text), "%s",
        !scan_ok
            ? "Создайте каталог roms рядом с XEX и добавьте ROM-файлы."
            : (core_ready ? "ЯДРО ГОТОВО. ВЫБЕРИТЕ ИГРУ."
                          : "ОШИБКА ИНИЦИАЛИЗАЦИИ GENESIS PLUS GX"));

    uint16_t previous_buttons = 0U;
    uint16_t previous_buttons_p2 = 0U;
    bool previous_overlay_combo = false;
    bool overlay_open = false;
    bool capture_binding = false;
    int pending_save_overwrite = -1;
    int pending_state_load = -1;
    bool confirm_game_reset = false;
    bool confirm_return_library = false;
    bool capture_dirty = false;
    unsigned capture_player = 0U;
    unsigned capture_button = RETRO_DEVICE_ID_JOYPAD_A;
    int bind_player = 0;
    int bind_target = RETRO_DEVICE_ID_JOYPAD_A;
    bool running = true;

    while (running) {
        const gx_imgui::MenuSettings settings_before = settings;
        const int save_slot_before = save_slot;
        const uint32_t core_revision_before = gx_gpgx_core_options_revision();

        INPUT_STATE input{};
        INPUT_STATE input2{};
        const bool input_ok = XamInputGetState(0, 0, &input) == ERROR_SUCCESS;
        const bool input2_ok = XamInputGetState(1, 0, &input2) == ERROR_SUCCESS;
        const uint16_t buttons = input_ok ? input.gamepad.buttons : 0U;
        const uint16_t buttons2 = input2_ok ? input2.gamepad.buttons : 0U;
        const bool game_active = gx_gpgx_is_active();

        gx_gpgx_set_input_port(0U, buttons,
            input_ok ? input.gamepad.left_trigger : 0U,
            input_ok ? input.gamepad.right_trigger : 0U);
        gx_gpgx_set_input_port(1U, buttons2,
            input2_ok ? input2.gamepad.left_trigger : 0U,
            input2_ok ? input2.gamepad.right_trigger : 0U);

        const bool was_capturing_binding = capture_binding;
        if (capture_binding) {
            const uint16_t newly_pressed = capture_player == 0U
                ? static_cast<uint16_t>(buttons & ~previous_buttons)
                : static_cast<uint16_t>(buttons2 & ~previous_buttons_p2);
            const bool controller_available =
                capture_player == 0U ? input_ok : input2_ok;

            if (controller_available) {
                for (uint16_t physical : kPhysicalButtonMasks) {
                    if ((newly_pressed & physical) == 0U)
                        continue;
                    if (gx_gpgx_set_button_mapping(capture_player,
                                                   capture_button, physical)) {
                        capture_binding = false;
                        capture_dirty = true;
                        std::snprintf(status_text, sizeof(status_text),
                                      "НАЗНАЧЕНИЕ ИГРОКА %u ОБНОВЛЕНО",
                                      capture_player + 1U);
                    }
                    break;
                }
            }
        }

        if (input_ok && !was_capturing_binding) {
            ImGui_ImplXsdk_ProcessGamepad(&input.gamepad);

            const bool lb = (buttons & INPUT_GAMEPAD_LEFT_SHOULDER) != 0U;
            const bool rb = (buttons & INPUT_GAMEPAD_RIGHT_SHOULDER) != 0U;
            const bool was_lb =
                (previous_buttons & INPUT_GAMEPAD_LEFT_SHOULDER) != 0U;
            const bool was_rb =
                (previous_buttons & INPUT_GAMEPAD_RIGHT_SHOULDER) != 0U;

            if (lb && !was_lb) {
                const int next =
                    (static_cast<int>(gx_library_menu_get_filter(&menu)) +
                     static_cast<int>(kFilterCount) - 1) %
                    static_cast<int>(kFilterCount);
                gx_library_menu_set_filter(&menu,
                    static_cast<gx_library_filter>(next));
            }
            if (rb && !was_rb) {
                const int next =
                    (static_cast<int>(gx_library_menu_get_filter(&menu)) + 1) %
                    static_cast<int>(kFilterCount);
                gx_library_menu_set_filter(&menu,
                    static_cast<gx_library_filter>(next));
            }

            const bool overlay_combo =
                (buttons & INPUT_GAMEPAD_LEFT_THUMB) != 0U &&
                (buttons & INPUT_GAMEPAD_RIGHT_THUMB) != 0U;
            if (game_active && overlay_combo && !previous_overlay_combo)
                overlay_open = !overlay_open;
            previous_overlay_combo = overlay_combo;

            const bool b_pressed =
                (buttons & INPUT_GAMEPAD_B) != 0U &&
                (previous_buttons & INPUT_GAMEPAD_B) == 0U;
            if (b_pressed) {
                if (game_active && overlay_open) {
                    overlay_open = false;
                } else if (!game_active &&
                           gx_library_menu_get_filter(&menu) != GX_LIBRARY_FILTER_ALL) {
                    gx_library_menu_set_filter(&menu, GX_LIBRARY_FILTER_ALL);
                }
            }

            const bool start_pressed =
                (buttons & INPUT_GAMEPAD_START) != 0U &&
                (previous_buttons & INPUT_GAMEPAD_START) == 0U;
            if (game_active && !overlay_open && start_pressed) {
                if (gx_gpgx_save_state(static_cast<unsigned>(save_slot)))
                    xsdk_log_write("GENESIS PRO: quick save slot %d complete",
                                   save_slot + 1);
                else
                    xsdk_log_write("GENESIS PRO: quick save slot %d failed",
                                   save_slot + 1);
            }
        } else if (!input_ok) {
            previous_overlay_combo = false;
        }

        previous_buttons = buttons;
        previous_buttons_p2 = buttons2;

        gx_gpgx_set_audio_mix(static_cast<unsigned>(settings.audio_volume),
                              settings.audio_mute);
        if (game_active && !overlay_open)
            gx_gpgx_run_frame();

        ImGui_ImplXsdk_NewFrame(width, height);
        ImGui::NewFrame();

        if (game_active) {
            const ImVec2 display = ImGui::GetIO().DisplaySize;
            ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f), ImGuiCond_Always);
            ImGui::SetNextWindowSize(display, ImGuiCond_Always);
            const ImGuiWindowFlags game_flags =
                ImGuiWindowFlags_NoDecoration |
                ImGuiWindowFlags_NoMove |
                ImGuiWindowFlags_NoSavedSettings |
                ImGuiWindowFlags_NoBringToFrontOnFocus |
                ImGuiWindowFlags_NoBackground;
            ImGui::Begin("##genesis_game_view", nullptr, game_flags);

            ImDrawList* game_draw = ImGui::GetWindowDrawList();
            const XsdkTexture* game_texture = gx_gpgx_video_texture();
            const uint32_t game_width = gx_gpgx_video_width();
            const uint32_t game_height = gx_gpgx_video_height();

            if (game_texture != nullptr && game_width > 0U && game_height > 0U) {
                const float safe_x =
                    display.x * static_cast<float>(settings.overscan_percent) / 100.0f;
                const float safe_y =
                    display.y * static_cast<float>(settings.overscan_percent) / 100.0f;
                const float available_width = display.x - 2.0f * safe_x;
                const float available_height = display.y - 2.0f * safe_y;
                const float core_aspect = gx_gpgx_video_aspect() > 0.1f
                    ? gx_gpgx_video_aspect()
                    : static_cast<float>(game_width) /
                      static_cast<float>(game_height);
                const float requested_aspect = settings.aspect == 1
                    ? (16.0f / 9.0f) : (4.0f / 3.0f);

                float draw_width = available_width;
                float draw_height = available_height;

                if (settings.scaling == 3) {
                    /* Stretch fills the overscan-safe viewport. */
                } else if (settings.scaling == 1) {
                    float integer_scale = std::floor(std::min(
                        available_width / static_cast<float>(game_width),
                        available_height / static_cast<float>(game_height)));
                    if (integer_scale < 1.0f) {
                        integer_scale = std::min(
                            available_width / static_cast<float>(game_width),
                            available_height / static_cast<float>(game_height));
                    }
                    draw_width = static_cast<float>(game_width) * integer_scale;
                    draw_height = static_cast<float>(game_height) * integer_scale;
                } else {
                    const float aspect = settings.scaling == 2
                        ? core_aspect : requested_aspect;
                    draw_height = available_height;
                    draw_width = draw_height * aspect;
                    if (draw_width > available_width) {
                        draw_width = available_width;
                        draw_height = draw_width / aspect;
                    }
                }

                const ImVec2 top_left(
                    safe_x + (available_width - draw_width) * 0.5f,
                    safe_y + (available_height - draw_height) * 0.5f);
                const ImVec2 bottom_right(top_left.x + draw_width,
                                          top_left.y + draw_height);

                game_draw->AddRectFilled(ImVec2(0.0f, 0.0f), display,
                                         IM_COL32(0, 0, 0, 255));
                game_draw->AddCallback(
                    settings.video_filter == 0
                        ? ImGui_ImplXsdk_SetSamplerNearestCallback
                        : ImGui_ImplXsdk_SetSamplerLinearCallback, nullptr);
                game_draw->AddImage((ImTextureID)(intptr_t)game_texture,
                                    top_left, bottom_right);
                game_draw->AddCallback(ImGui_ImplXsdk_SetSamplerLinearCallback,
                                        nullptr);
            } else {
                ImGui::SetCursorPos(ImVec2(40.0f, 40.0f));
                ImGui::TextColored(ImVec4(0.4f, 0.8f, 1.0f, 1.0f),
                                   "ОЖИДАНИЕ ВИДЕОКАДРА GENESIS PLUS GX...");
            }
            ImGui::End();
        } else {
            const gx_library_game* game_for_cover =
                gx_library_menu_selected_game(&menu);
            const char* next_cover_path = game_for_cover != nullptr
                ? game_for_cover->cover_path : nullptr;

            if (next_cover_path != nullptr && next_cover_path[0] != '\0') {
                if (std::strcmp(loaded_cover_path, next_cover_path) != 0) {
                    gx_xbox360_background_free(&selected_cover);
                    std::snprintf(loaded_cover_path, sizeof(loaded_cover_path),
                                  "%s", next_cover_path);
                    if (!gx_xbox360_background_load(&selected_cover,
                                                     loaded_cover_path)) {
                        xsdk_log_write("GENESIS PRO: cover unavailable: %s",
                                       loaded_cover_path);
                    }
                }
            } else if (loaded_cover_path[0] != '\0') {
                gx_xbox360_background_free(&selected_cover);
                loaded_cover_path[0] = '\0';
            }

            const gx_imgui::MenuAction action = gx_imgui::draw_library_menu(
                &menu,
                background.ready ? &background.texture : nullptr,
                selected_cover.ready ? &selected_cover.texture : nullptr,
                &settings, status_text);

            if (action == gx_imgui::MenuAction::FavoritesChanged) {
                if (!save_library_favorites(library))
                    xsdk_log_write("GENESIS PRO: favorite list save failed");
            }

            if (action == gx_imgui::MenuAction::RescanRequested) {
                (void)save_library_favorites(library);
                gx_rom_library_destroy(&library);
                scan_ok = gx_rom_library_scan(&library, "game:/roms",
                                              scan_error, sizeof(scan_error));
                if (scan_ok)
                    load_library_favorites(&library);
                gx_library_menu_set_games(&menu, library.games,
                                          library.game_count);
                gx_xbox360_background_free(&selected_cover);
                loaded_cover_path[0] = '\0';
                std::snprintf(status_text, sizeof(status_text), "%s",
                    scan_ok ? "СКАНИРОВАНИЕ ЗАВЕРШЕНО"
                            : "ОШИБКА СКАНИРОВАНИЯ ROM");
                xsdk_log_write("GENESIS PRO: rescan %s, %u entries",
                    scan_ok ? "complete" : "failed",
                    static_cast<unsigned>(library.game_count));
            }

            if (action == gx_imgui::MenuAction::LaunchRequested) {
                const gx_library_game* game =
                    gx_library_menu_selected_game(&menu);
                if (game != nullptr && core_ready) {
                    const bool loaded =
                        gx_gpgx_load_game(game->rom_path, game->crc32);
                    std::snprintf(status_text, sizeof(status_text), "%s",
                        loaded ? "ИГРА ЗАПУЩЕНА"
                               : "НЕ УДАЛОСЬ ЗАПУСТИТЬ ROM");
                    if (loaded)
                        xsdk_log_write("GENESIS PRO: ROM launched: %s",
                                       game->rom_path);
                } else {
                    std::snprintf(status_text, sizeof(status_text), "%s",
                                  "ЯДРО НЕ ИНИЦИАЛИЗИРОВАНО");
                }
            }
        }

        /* L3+R3 overlay is intentionally outside the library/game view branch. */
        if (game_active && overlay_open) {
            ImGui::SetNextWindowPos(ImVec2(
                (ImGui::GetIO().DisplaySize.x - 820.0f) * 0.5f,
                (ImGui::GetIO().DisplaySize.y - 540.0f) * 0.5f),
                ImGuiCond_Always);
            ImGui::SetNextWindowSize(ImVec2(820.0f, 540.0f),
                                     ImGuiCond_Always);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 14.0f);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,
                                ImVec2(18.0f, 16.0f));
            ImGui::Begin("GENESIS PRO — ИГРОВОЕ МЕНЮ", &overlay_open,
                         ImGuiWindowFlags_NoCollapse);
            ImGui::TextColored(ImVec4(0.20f, 0.82f, 1.0f, 1.0f),
                               "GENESIS PLUS GX  /  ИГРОВОЕ МЕНЮ");
            ImGui::Separator();

            if (ImGui::BeginTabBar("##genesis_overlay_tabs")) {
                if (ImGui::BeginTabItem("ИГРА")) {
                    static const char* const slot_names[] = {
                        "Слот 1", "Слот 2", "Слот 3", "Слот 4", "Слот 5",
                        "Слот 6", "Слот 7", "Слот 8", "Слот 9", "Слот 10"
                    };
                    ImGui::Combo("СОХРАНЕНИЕ", &save_slot, slot_names, 10);
                    gx_save_slot_info selected_slot{};
                    const bool slot_info_ready = gx_gpgx_save_slot_info(
                        static_cast<unsigned>(save_slot), &selected_slot);
                    if (slot_info_ready && selected_slot.exists && selected_slot.valid) {
                        const std::time_t saved_at =
                            static_cast<std::time_t>(selected_slot.saved_at_utc);
                        const std::tm* local_time = std::localtime(&saved_at);
                        char saved_label[64] = "ВРЕМЯ НЕ ОПРЕДЕЛЕНО";
                        if (local_time != nullptr)
                            (void)std::strftime(saved_label, sizeof(saved_label),
                                                "%d.%m.%Y  %H:%M", local_time);
                        ImGui::TextColored(ImVec4(0.20f, 0.90f, 0.58f, 1.0f),
                            "СЛОТ %02d  •  %s  •  %u КБ",
                            save_slot + 1, saved_label,
                            static_cast<unsigned>((selected_slot.payload_bytes + 1023U) / 1024U));
                    } else if (slot_info_ready && selected_slot.exists) {
                        ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.30f, 1.0f),
                            "СЛОТ %02d  •  ПОВРЕЖДЁН / НЕСОВМЕСТИМ", save_slot + 1);
                    } else {
                        ImGui::TextDisabled("СЛОТ %02d  •  ПУСТ", save_slot + 1);
                    }

                    if (ImGui::Button("ПРОДОЛЖИТЬ", ImVec2(185.0f, 42.0f)))
                        overlay_open = false;
                    ImGui::SameLine();
                    if (ImGui::Button("СБРОСИТЬ ИГРУ", ImVec2(185.0f, 42.0f))) {
                        confirm_game_reset = true;
                        ImGui::OpenPopup("Подтвердить сброс##gx_reset");
                    }

                    if (ImGui::Button("СОХРАНИТЬ СОСТОЯНИЕ",
                                      ImVec2(250.0f, 42.0f))) {
                        if (selected_slot.exists) {
                            pending_save_overwrite = save_slot;
                            ImGui::OpenPopup("Перезаписать слот##gx_save_overwrite");
                        } else {
                            const bool ok = gx_gpgx_save_state(
                                static_cast<unsigned>(save_slot));
                            xsdk_log_write("GENESIS PRO: save state slot %d %s",
                                           save_slot + 1, ok ? "saved" : "failed");
                        }
                    }
                    ImGui::SameLine();
                    if (ImGui::Button("ЗАГРУЗИТЬ СОСТОЯНИЕ",
                                      ImVec2(250.0f, 42.0f))) {
                        if (selected_slot.exists && selected_slot.valid) {
                            pending_state_load = save_slot;
                            ImGui::OpenPopup("Подтвердить загрузку##gx_load_state");
                        } else {
                            std::snprintf(status_text, sizeof(status_text), "%s",
                                selected_slot.exists ? "СЛОТ ПОВРЕЖДЁН" : "СЛОТ ПУСТ");
                        }
                    }

                    if (ImGui::Button("СОХРАНИТЬ SRAM",
                                      ImVec2(250.0f, 42.0f))) {
                        const bool ok = gx_gpgx_save_sram();
                        xsdk_log_write("GENESIS PRO: SRAM %s",
                                       ok ? "saved" : "not saved");
                    }
                    ImGui::SameLine();
                    if (ImGui::Button("В БИБЛИОТЕКУ",
                                      ImVec2(250.0f, 42.0f))) {
                        confirm_return_library = true;
                        ImGui::OpenPopup("Вернуться в библиотеку##gx_return_library");
                    }
                    ImGui::EndTabItem();
                }

                if (ImGui::BeginTabItem("ВИДЕО")) {
                    draw_overlay_video(&settings);
                    ImGui::EndTabItem();
                }

                if (ImGui::BeginTabItem("ЗВУК")) {
                    ImGui::SliderInt("ГРОМКОСТЬ ИГРЫ",
                                     &settings.audio_volume, 0, 100, "%d%%");
                    ImGui::Checkbox("MUTE", &settings.audio_mute);
                    ImGui::Separator();
                    ImGui::TextDisabled(
                        "ФОНОВАЯ МУЗЫКА МЕНЮ: ИСТОЧНИК НЕ ПОДКЛЮЧЁН.");
                    ImGui::TextDisabled(
                        "UI-ЗВУКИ: БАНК ЗВУКОВ НЕ ПОДКЛЮЧЁН.");
                    ImGui::EndTabItem();
                }

                if (ImGui::BeginTabItem("УПРАВЛЕНИЕ")) {
                    draw_controls_tab(&bind_player, &bind_target,
                                      &capture_binding, &capture_player,
                                      &capture_button, &capture_dirty);
                    ImGui::EndTabItem();
                }

                if (ImGui::BeginTabItem("CORE OPTIONS")) {
                    draw_core_options_tab();
                    ImGui::EndTabItem();
                }

                if (ImGui::BeginTabItem("СИСТЕМА")) {
                    ImGui::Text("СОСТОЯНИЕ CORE: %s",
                                gx_gpgx_is_active() ? "ACTIVE" : "INACTIVE");
                    ImGui::Text("ROM В БИБЛИОТЕКЕ: %u",
                                static_cast<unsigned>(library.game_count));
                    ImGui::Text("CORE OPTIONS: %u",
                                static_cast<unsigned>(gx_gpgx_core_option_count()));
                    ImGui::Text("SAVE SLOT: %d / 10", save_slot + 1);
                    ImGui::TextDisabled(
                        "XENOS: NEAREST / LINEAR SAMPLER ACTIVE.");
                    ImGui::TextDisabled(
                        "CRT / SCANLINES: RUNTIME PASS НЕ ПОДКЛЮЧЁН.");
                    if (ImGui::Button("СОХРАНИТЬ КОНФИГУРАЦИЮ",
                                      ImVec2(280.0f, 40.0f))) {
                        capture_dirty = true;
                    }
                    ImGui::EndTabItem();
                }
                ImGui::EndTabBar();
            }

            if (ImGui::BeginPopupModal("Перезаписать слот##gx_save_overwrite",
                                       nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
                ImGui::Text("Слот %d уже содержит сохранение.", pending_save_overwrite + 1);
                ImGui::Text("Старое состояние будет заменено новым.");
                if (ImGui::Button("ПЕРЕЗАПИСАТЬ", ImVec2(190.0f, 40.0f))) {
                    const int slot = pending_save_overwrite;
                    const bool ok = slot >= 0 &&
                        gx_gpgx_save_state(static_cast<unsigned>(slot));
                    xsdk_log_write("GENESIS PRO: overwrite save slot %d %s",
                                   slot + 1, ok ? "saved" : "failed");
                    pending_save_overwrite = -1;
                    ImGui::CloseCurrentPopup();
                }
                ImGui::SameLine();
                if (ImGui::Button("ОТМЕНА", ImVec2(130.0f, 40.0f))) {
                    pending_save_overwrite = -1;
                    ImGui::CloseCurrentPopup();
                }
                ImGui::EndPopup();
            }

            if (ImGui::BeginPopupModal("Подтвердить загрузку##gx_load_state",
                                       nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
                ImGui::Text("Загрузить сохранение из слота %d?", pending_state_load + 1);
                ImGui::Text("Текущее состояние игры будет заменено.");
                if (ImGui::Button("ЗАГРУЗИТЬ", ImVec2(170.0f, 40.0f))) {
                    const int slot = pending_state_load;
                    const bool ok = slot >= 0 &&
                        gx_gpgx_load_state(static_cast<unsigned>(slot));
                    xsdk_log_write("GENESIS PRO: load state slot %d %s",
                                   slot + 1, ok ? "loaded" : "failed");
                    pending_state_load = -1;
                    ImGui::CloseCurrentPopup();
                }
                ImGui::SameLine();
                if (ImGui::Button("ОТМЕНА", ImVec2(130.0f, 40.0f))) {
                    pending_state_load = -1;
                    ImGui::CloseCurrentPopup();
                }
                ImGui::EndPopup();
            }

            if (ImGui::BeginPopupModal("Подтвердить сброс##gx_reset",
                                       nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
                ImGui::Text("Сбросить игру и начать эмуляцию заново?");
                if (ImGui::Button("СБРОСИТЬ", ImVec2(170.0f, 40.0f))) {
                    gx_gpgx_reset();
                    confirm_game_reset = false;
                    ImGui::CloseCurrentPopup();
                }
                ImGui::SameLine();
                if (ImGui::Button("ОТМЕНА", ImVec2(130.0f, 40.0f))) {
                    confirm_game_reset = false;
                    ImGui::CloseCurrentPopup();
                }
                ImGui::EndPopup();
            }

            if (ImGui::BeginPopupModal("Вернуться в библиотеку##gx_return_library",
                                       nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
                ImGui::Text("Выгрузить игру и вернуться в библиотеку?");
                if (ImGui::Button("В БИБЛИОТЕКУ", ImVec2(190.0f, 40.0f))) {
                    gx_gpgx_unload_game();
                    overlay_open = false;
                    confirm_return_library = false;
                    ImGui::CloseCurrentPopup();
                }
                ImGui::SameLine();
                if (ImGui::Button("ОТМЕНА", ImVec2(130.0f, 40.0f))) {
                    confirm_return_library = false;
                    ImGui::CloseCurrentPopup();
                }
                ImGui::EndPopup();
            }

            ImGui::Separator();
            ImGui::TextDisabled("L3 + R3 — закрыть меню  |  B — назад");
            ImGui::End();
            ImGui::PopStyleVar(2);
        }

        gx_gpgx_set_audio_mix(static_cast<unsigned>(settings.audio_volume),
                              settings.audio_mute);
        const bool settings_changed =
            settings.video_filter != settings_before.video_filter ||
            settings.scaling != settings_before.scaling ||
            settings.aspect != settings_before.aspect ||
            settings.overscan_percent != settings_before.overscan_percent ||
            settings.audio_volume != settings_before.audio_volume ||
            settings.audio_mute != settings_before.audio_mute ||
            settings.library_sort != settings_before.library_sort ||
            settings.favorites_only != settings_before.favorites_only ||
            save_slot != save_slot_before ||
            gx_gpgx_core_options_revision() != core_revision_before ||
            capture_dirty;

        if (settings_changed) {
            if (!save_frontend_config(settings, save_slot))
                xsdk_log_write("GENESIS PRO: configuration save failed");
            capture_dirty = false;
        }

        ImGui::Render();

        uint32_t address = 0U;
        status = xsdk_present_begin(&address, kFrameTimeoutMs);
        if (!NT_SUCCESS(status)) {
            xsdk_log_write("GENESIS PRO: present_begin failed 0x%08X",
                           static_cast<unsigned>(status));
            running = false;
            continue;
        }

        xsdk_gpu_set_target(width, height);
        ImGui_ImplXsdk_RenderDrawData(ImGui::GetDrawData());
        xsdk_gpu_resolve(address, width, height, kClearArgb);
        xsdk_present_end();
    }

    if (scan_ok && !save_library_favorites(library))
        xsdk_log_write("GENESIS PRO: final favorite list save failed");
    gx_gpgx_shutdown();
    xsdk_present_close();
    gx_rom_library_destroy(&library);
    gx_xbox360_background_free(&selected_cover);
    gx_xbox360_background_free(&background);
    ImGui_ImplXsdk_Shutdown();
    ImGui::DestroyContext();

    status = xsdk_gpu_close();
    if (!NT_SUCCESS(status))
        xsdk_log_write("GENESIS PRO: xsdk_gpu_close failed 0x%08X",
                       static_cast<unsigned>(status));
    xsdk_log_write("GENESIS PRO: shutdown");
    return 0;
}
