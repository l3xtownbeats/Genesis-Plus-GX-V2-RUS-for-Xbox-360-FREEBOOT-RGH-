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
    const bool core_ready = gx_gpgx_initialize();
    char status_text[192] = {};
    std::snprintf(status_text, sizeof(status_text), "%s",
        !scan_ok
            ? "Создайте каталог roms рядом с XEX и добавьте ROM-файлы."
            : (core_ready ? "ЯДРО ГОТОВО. ВЫБЕРИТЕ ИГРУ."
                          : "ОШИБКА ИНИЦИАЛИЗАЦИИ GENESIS PLUS GX"));

    uint16_t previous_buttons = 0;
    bool previous_overlay_combo = false;
    bool overlay_open = false;
    int save_slot = 0;
    bool running = true;

    while (running) {
        INPUT_STATE input{};
        const bool input_ok = XamInputGetState(0, 0, &input) == ERROR_SUCCESS;
        const uint16_t buttons = input_ok ? input.gamepad.buttons : 0U;
        const bool game_active = gx_gpgx_is_active();
        gx_gpgx_set_input(buttons,
            input_ok ? input.gamepad.left_trigger : 0U,
            input_ok ? input.gamepad.right_trigger : 0U);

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
                    xsdk_log_write("GENESIS PRO: quick save slot %d complete", save_slot + 1);
                else
                    xsdk_log_write("GENESIS PRO: quick save slot %d failed", save_slot + 1);
            }
        } else {
            previous_overlay_combo = false;
        }
        previous_buttons = buttons;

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
                const float aspect = gx_gpgx_video_aspect() > 0.1f
                    ? gx_gpgx_video_aspect()
                    : static_cast<float>(game_width) / static_cast<float>(game_height);
                float draw_width = display.x;
                float draw_height = draw_width / aspect;
                if (draw_height > display.y) {
                    draw_height = display.y;
                    draw_width = draw_height * aspect;
                }
                const ImVec2 top_left((display.x - draw_width) * 0.5f,
                                      (display.y - draw_height) * 0.5f);
                const ImVec2 bottom_right(top_left.x + draw_width,
                                          top_left.y + draw_height);
                game_draw->AddRectFilled(ImVec2(0.0f, 0.0f), display,
                                         IM_COL32(0, 0, 0, 255));
                game_draw->AddImage((ImTextureID)(intptr_t)game_texture,
                                    top_left, bottom_right);
            } else {
                ImGui::SetCursorPos(ImVec2(40.0f, 40.0f));
                ImGui::TextColored(ImVec4(0.4f, 0.8f, 1.0f, 1.0f),
                                   "ОЖИДАНИЕ ВИДЕОКАДРА GENESIS PLUS GX...");
            }
            ImGui::End();
        } else {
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
            if (game != nullptr && core_ready) {
                const bool loaded = gx_gpgx_load_game(game->rom_path, game->crc32);
                std::snprintf(status_text, sizeof(status_text), "%s",
                    loaded ? "ИГРА ЗАПУЩЕНА" : "НЕ УДАЛОСЬ ЗАПУСТИТЬ ROM");
                if (loaded)
                    xsdk_log_write("GENESIS PRO: ROM launched: %s", game->rom_path);
            } else {
                std::snprintf(status_text, sizeof(status_text), "%s",
                              "ЯДРО НЕ ИНИЦИАЛИЗИРОВАНО");
            }
        }
        } /* library view */

        if (game_active && overlay_open) {
            ImGui::SetNextWindowPos(ImVec2(320.0f, 150.0f), ImGuiCond_Always);
            ImGui::SetNextWindowSize(ImVec2(640.0f, 420.0f), ImGuiCond_Always);
            ImGui::Begin("GENESIS PRO — ИГРОВОЕ МЕНЮ", &overlay_open);
            ImGui::Text("GENESIS PLUS GX");
            ImGui::Separator();
            static const char* const slot_names[] = {
                "Слот 1", "Слот 2", "Слот 3", "Слот 4", "Слот 5",
                "Слот 6", "Слот 7", "Слот 8", "Слот 9", "Слот 10"
            };
            ImGui::Combo("СОХРАНЕНИЕ", &save_slot, slot_names, 10);
            if (ImGui::Button("ПРОДОЛЖИТЬ", ImVec2(185.0f, 42.0f)))
                overlay_open = false;
            ImGui::SameLine();
            if (ImGui::Button("СБРОСИТЬ ИГРУ", ImVec2(185.0f, 42.0f)))
                gx_gpgx_reset();
            if (ImGui::Button("СОХРАНИТЬ СОСТОЯНИЕ", ImVec2(260.0f, 42.0f))) {
                const bool ok = gx_gpgx_save_state(static_cast<unsigned>(save_slot));
                xsdk_log_write("GENESIS PRO: save state slot %d %s",
                               save_slot + 1, ok ? "saved" : "failed");
            }
            ImGui::SameLine();
            if (ImGui::Button("ЗАГРУЗИТЬ СОСТОЯНИЕ", ImVec2(260.0f, 42.0f))) {
                const bool ok = gx_gpgx_load_state(static_cast<unsigned>(save_slot));
                xsdk_log_write("GENESIS PRO: load state slot %d %s",
                               save_slot + 1, ok ? "loaded" : "failed");
            }
            if (ImGui::Button("СОХРАНИТЬ SRAM", ImVec2(260.0f, 42.0f))) {
                const bool ok = gx_gpgx_save_sram();
                xsdk_log_write("GENESIS PRO: SRAM %s", ok ? "saved" : "not saved");
            }
            ImGui::SameLine();
            if (ImGui::Button("В БИБЛИОТЕКУ", ImVec2(260.0f, 42.0f))) {
                gx_gpgx_unload_game();
                overlay_open = false;
            }
            ImGui::Separator();
            ImGui::TextDisabled("L3 + R3 — открыть / закрыть меню");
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

    gx_gpgx_shutdown();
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
