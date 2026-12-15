#include <cstdint>
#include <cstdio>
#include <cstring>

#include "imgui.h"
#include "imgui_impl_xsdk.h"

#include "menu/library_menu_imgui.hpp"
#include "menu/library_menu.h"
#include "library/rom_scanner.h"
#include "platform/xbox360/background_dds.hpp"
#include "core/genesis_plus_gx_static.h"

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
}

int main()
{
    xsdk_log_write("GENESIS PRO: boot");
    const unsigned core_api = gx_genesis_plus_gx_linked_api_version();
    xsdk_log_write("GENESIS PRO: static Genesis Plus GX archive linked; libretro API %u",
                   core_api);
    const NTSTATUS splash = xsdk_splash_show(kSplashMs);
    if (!NT_SUCCESS(splash))
        xsdk_log_write("GENESIS PRO: splash failed 0x%08X", static_cast<unsigned>(splash));

    NTSTATUS status = xsdk_gpu_open();
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("GENESIS PRO: xsdk_gpu_open failed 0x%08X", static_cast<unsigned>(status));
        return 1;
    }

    uint32_t width = 0;
    uint32_t height = 0;
    status = xsdk_present_open(XSDK_DISPLAY_720P, 3, 1, &width, &height);
    if (!NT_SUCCESS(status)) {
        xsdk_log_write("GENESIS PRO: xsdk_present_open failed 0x%08X", static_cast<unsigned>(status));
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
    if (!gx_xbox360_background_load(&background, "assets/background/menu_background.dds"))
        xsdk_log_write("GENESIS PRO: DDS background unavailable; UI fallback background will be used");

    gx_rom_library library{};
    char scan_error[160] = {};
    const bool scan_ok = gx_rom_library_scan(&library, "game:/roms",
                                              scan_error, sizeof(scan_error));
    xsdk_log_write("GENESIS PRO: ROM scan %s, %u entries",
        scan_ok ? "complete" : "failed", static_cast<unsigned>(library.game_count));
    if (!scan_ok)
        xsdk_log_write("GENESIS PRO: ROM scan detail: %s", scan_error);

    gx_library_menu menu{};
    gx_library_menu_init(&menu, library.games, library.game_count);
    gx_imgui::MenuSettings settings{};
    const char* status_text = scan_ok
        ? "Библиотека загружена. Инициализация игрового адаптера ещё впереди."
        : "Создайте каталог roms рядом с XEX и добавьте ROM-файлы.";

    uint16_t previous_buttons = 0;
    bool previous_overlay_combo = false;
    bool overlay_open = false;
    const bool game_active = false; // becomes true when the static core adapter is linked
    bool running = true;

    while (running) {
        INPUT_STATE input{};
        const bool input_ok = XamInputGetState(0, 0, &input) == ERROR_SUCCESS;
        const uint16_t buttons = input_ok ? input.gamepad.buttons : 0U;

        if (input_ok) {
            ImGui_ImplXsdk_ProcessGamepad(&input.gamepad);

            const bool lb = (buttons & INPUT_GAMEPAD_LEFT_SHOULDER) != 0U;
            const bool rb = (buttons & INPUT_GAMEPAD_RIGHT_SHOULDER) != 0U;
            const bool was_lb = (previous_buttons & INPUT_GAMEPAD_LEFT_SHOULDER) != 0U;
            const bool was_rb = (previous_buttons & INPUT_GAMEPAD_RIGHT_SHOULDER) != 0U;

            if (lb && !was_lb) {
                const int next = (static_cast<int>(gx_library_menu_get_filter(&menu)) +
                                  static_cast<int>(kFilterCount) - 1) %
                                  static_cast<int>(kFilterCount);
                gx_library_menu_set_filter(&menu, static_cast<gx_library_filter>(next));
            }
            if (rb && !was_rb) {
                const int next = (static_cast<int>(gx_library_menu_get_filter(&menu)) + 1) %
                                  static_cast<int>(kFilterCount);
                gx_library_menu_set_filter(&menu, static_cast<gx_library_filter>(next));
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
                if (overlay_open) {
                    overlay_open = false;
                } else if (gx_library_menu_get_filter(&menu) != GX_LIBRARY_FILTER_ALL) {
                    gx_library_menu_set_filter(&menu, GX_LIBRARY_FILTER_ALL);
                }
            }
        } else {
            previous_overlay_combo = false;
        }
        previous_buttons = buttons;

        ImGui_ImplXsdk_NewFrame(width, height);
        ImGui::NewFrame();

        const gx_library_game* game_for_cover = gx_library_menu_selected_game(&menu);
        const char* next_cover_path = game_for_cover != nullptr
            ? game_for_cover->cover_path : nullptr;
        if (next_cover_path != nullptr && next_cover_path[0] != '\0') {
            if (std::strcmp(loaded_cover_path, next_cover_path) != 0) {
                gx_xbox360_background_free(&selected_cover);
                std::snprintf(loaded_cover_path, sizeof(loaded_cover_path), "%s",
                              next_cover_path);
                if (!gx_xbox360_background_load(&selected_cover, loaded_cover_path))
                    xsdk_log_write("GENESIS PRO: cover unavailable: %s", loaded_cover_path);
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
        if (action == gx_imgui::MenuAction::LaunchRequested) {
            const gx_library_game* game = gx_library_menu_selected_game(&menu);
            if (game != nullptr) {
                xsdk_log_write("GENESIS PRO: launch requested; static core is linked, but ROM lifecycle adapter is not wired: %s",
                               game->rom_path != nullptr ? game->rom_path : "(null)");
            }
        }

        if (overlay_open) {
            ImGui::SetNextWindowPos(ImVec2(300.0f, 180.0f), ImGuiCond_Always);
            ImGui::SetNextWindowSize(ImVec2(680.0f, 340.0f), ImGuiCond_Always);
            ImGui::Begin("ИГРОВОЙ OVERLAY", &overlay_open);
            ImGui::Text("Core integration required for Resume, Reset, Save and Load.");
            ImGui::TextDisabled("Video / Audio / Controls / SRAM / Save States");
            ImGui::End();
        }

        ImGui::Render();
        uint32_t address = 0;
        status = xsdk_present_begin(&address, kFrameTimeoutMs);
        if (!NT_SUCCESS(status)) {
            xsdk_log_write("GENESIS PRO: present_begin failed 0x%08X", static_cast<unsigned>(status));
            running = false;
            continue;
        }
        xsdk_gpu_set_target(width, height);
        ImGui_ImplXsdk_RenderDrawData(ImGui::GetDrawData());
        xsdk_gpu_resolve(address, width, height, kClearArgb);
        xsdk_present_end();
    }

    xsdk_present_close();
    gx_rom_library_destroy(&library);
    gx_xbox360_background_free(&selected_cover);
    gx_xbox360_background_free(&background);
    ImGui_ImplXsdk_Shutdown();
    ImGui::DestroyContext();
    status = xsdk_gpu_close();
    if (!NT_SUCCESS(status))
        xsdk_log_write("GENESIS PRO: xsdk_gpu_close failed 0x%08X", static_cast<unsigned>(status));
    xsdk_log_write("GENESIS PRO: shutdown");
    return 0;
}
