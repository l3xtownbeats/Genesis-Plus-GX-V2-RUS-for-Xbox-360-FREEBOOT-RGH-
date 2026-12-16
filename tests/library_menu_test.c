#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "library_menu.h"

static void test_filtering_and_selection(void)
{
    static gx_library_game games[] = {
        { "Sonic 2", "roms/sonic2.bin", "covers/sonic2.png",
          "NTSC-U", "1.0", "8A2C4F19",
          GX_LIBRARY_SYSTEM_MEGA_DRIVE, GX_LIBRARY_LAUNCH_READY,
          2U, true, false },
        { "Alex Kidd", "roms/alex.sms", NULL,
          NULL, NULL, NULL,
          GX_LIBRARY_SYSTEM_MASTER_SYSTEM, GX_LIBRARY_LAUNCH_NOT_CHECKED,
          0U, false, false },
        { "Shinobi", "roms/shinobi.md", NULL,
          "PAL", NULL, "1234ABCD",
          GX_LIBRARY_SYSTEM_MEGA_DRIVE, GX_LIBRARY_LAUNCH_CORE_UNAVAILABLE,
          0U, false, true },
        { "GG Game", "roms/game.gg", NULL,
          "NTSC-J", "Rev A", "00ABCDEF",
          GX_LIBRARY_SYSTEM_GAME_GEAR, GX_LIBRARY_LAUNCH_READY,
          1U, true, false }
    };
    gx_library_menu menu;
    const gx_library_game *selected;

    gx_library_menu_init(&menu, games, sizeof(games) / sizeof(games[0]));
    assert(gx_library_menu_visible_count(&menu) == 4U);
    assert(strcmp(gx_library_filter_label(
        gx_library_menu_get_filter(&menu)), "ВСЕ") == 0);

    selected = gx_library_menu_selected_game(&menu);
    assert(selected != NULL && strcmp(selected->title, "Alex Kidd") == 0);
    assert(gx_library_menu_move_selection(&menu, 1));
    selected = gx_library_menu_selected_game(&menu);
    assert(selected != NULL && strcmp(selected->title, "GG Game") == 0);

    assert(gx_library_menu_set_filter(&menu,
                                      GX_LIBRARY_FILTER_MEGA_DRIVE));
    assert(gx_library_menu_visible_count(&menu) == 2U);
    selected = gx_library_menu_selected_game(&menu);
    assert(selected != NULL && strcmp(selected->title, "Shinobi") == 0);
    assert(gx_library_menu_move_selection(&menu, 1));
    selected = gx_library_menu_selected_game(&menu);
    assert(selected != NULL && strcmp(selected->title, "Sonic 2") == 0);
    assert(!gx_library_menu_move_selection(&menu, 1));

    assert(gx_library_menu_set_filter(&menu, GX_LIBRARY_FILTER_GAME_GEAR));
    assert(gx_library_menu_visible_count(&menu) == 1U);
    selected = gx_library_menu_selected_game(&menu);
    assert(selected != NULL && strcmp(selected->title, "GG Game") == 0);
}

static void test_favorites_filter_toggle_and_sort(void)
{
    gx_library_game games[] = {
        { "Sonic 2", "roms/sonic2.bin", NULL, NULL, NULL, "8A2C4F19",
          GX_LIBRARY_SYSTEM_MEGA_DRIVE, GX_LIBRARY_LAUNCH_NOT_CHECKED,
          0U, false, false },
        { "Alex Kidd", "roms/alex.sms", NULL, NULL, NULL, "11112222",
          GX_LIBRARY_SYSTEM_MASTER_SYSTEM, GX_LIBRARY_LAUNCH_NOT_CHECKED,
          0U, false, false },
        { "Shinobi", "roms/shinobi.md", NULL, NULL, NULL, "1234ABCD",
          GX_LIBRARY_SYSTEM_MEGA_DRIVE, GX_LIBRARY_LAUNCH_NOT_CHECKED,
          0U, false, true },
        { "GG Game", "roms/game.gg", NULL, NULL, NULL, "00ABCDEF",
          GX_LIBRARY_SYSTEM_GAME_GEAR, GX_LIBRARY_LAUNCH_NOT_CHECKED,
          0U, false, false }
    };
    gx_library_menu menu;
    gx_library_game *selected;

    gx_library_menu_init(&menu, games, sizeof(games) / sizeof(games[0]));
    assert(gx_library_menu_get_sort(&menu) == GX_LIBRARY_SORT_TITLE);
    assert(gx_library_menu_visible_count(&menu) == 4U);
    selected = gx_library_menu_selected_game(&menu);
    assert(selected != NULL && strcmp(selected->title, "Alex Kidd") == 0);

    assert(gx_library_menu_set_sort(&menu, GX_LIBRARY_SORT_SYSTEM));
    assert(gx_library_menu_get_sort(&menu) == GX_LIBRARY_SORT_SYSTEM);
    selected = gx_library_menu_selected_game(&menu);
    assert(selected != NULL && strcmp(selected->title, "Shinobi") == 0);
    assert(gx_library_menu_move_selection(&menu, 1));
    selected = gx_library_menu_selected_game(&menu);
    assert(selected != NULL && strcmp(selected->title, "Sonic 2") == 0);

    assert(gx_library_menu_set_favorites_only(&menu, true));
    assert(gx_library_menu_favorites_only(&menu));
    assert(gx_library_menu_visible_count(&menu) == 1U);
    selected = gx_library_menu_selected_game(&menu);
    assert(selected != NULL && strcmp(selected->title, "Shinobi") == 0);
    assert(gx_library_menu_toggle_selected_favorite(&menu));
    assert(!selected->favorite);
    assert(gx_library_menu_visible_count(&menu) == 0U);

    assert(gx_library_menu_set_favorites_only(&menu, false));
    assert(gx_library_menu_visible_count(&menu) == 4U);
    assert(gx_library_menu_toggle_selected_favorite(&menu));
    selected = gx_library_menu_selected_game(&menu);
    assert(selected != NULL && selected->favorite);
    assert(gx_library_menu_set_sort(&menu, GX_LIBRARY_SORT_TITLE));
    assert(gx_library_menu_selected_game(&menu) != NULL);
}

static void test_unknown_metadata_and_launch_status(void)
{
    assert(strcmp(gx_library_metadata_or_unknown(NULL),
                  "НЕ ОПРЕДЕЛЕНО") == 0);
    assert(strcmp(gx_library_metadata_or_unknown(""),
                  "НЕ ОПРЕДЕЛЕНО") == 0);
    assert(strcmp(gx_library_metadata_or_unknown("NTSC-U"),
                  "NTSC-U") == 0);
    assert(strcmp(gx_library_system_label(GX_LIBRARY_SYSTEM_UNKNOWN),
                  "НЕ ОПРЕДЕЛЕНО") == 0);
    assert(strcmp(gx_library_launch_status_label(
                  GX_LIBRARY_LAUNCH_READY), "ГОТОВ К ЗАПУСКУ") == 0);
    assert(strcmp(gx_library_launch_status_label(
                  GX_LIBRARY_LAUNCH_NOT_CHECKED), "СТАТУС НЕ ПРОВЕРЕН") == 0);
}

static void test_reference_layout_and_safe_area(void)
{
    gx_main_menu_layout layout;

    assert(gx_main_menu_layout_compute(1280.0f, 720.0f,
                                       24.0f, 18.0f, &layout));
    assert(layout.canvas.width <= 1280.0f);
    assert(layout.canvas.height <= 720.0f);
    assert(layout.library_panel.x < layout.selected_game_panel.x);
    assert(layout.library_panel.width > layout.canvas.width * 0.38f);
    assert(layout.library_panel.width < layout.canvas.width * 0.40f);
    assert(layout.library_panel.height > layout.canvas.height * 0.53f);
    assert(layout.library_panel.height < layout.canvas.height * 0.56f);
    assert(layout.selected_game_panel.width > layout.canvas.width * 0.31f);
    assert(layout.selected_game_panel.width < layout.canvas.width * 0.33f);
    assert(layout.selected_game_panel.height > layout.canvas.height * 0.70f);
    assert(layout.selected_game_panel.height < layout.canvas.height * 0.73f);
    assert(layout.selected_game_panel.x -
           (layout.library_panel.x + layout.library_panel.width) >
           layout.canvas.width * 0.15f);
    assert(layout.selected_game_cover.x >= layout.selected_game_panel.x);
    assert(layout.selected_game_cover.y >= layout.selected_game_panel.y);
    assert(layout.selected_game_cover.width > layout.canvas.width * 0.26f);
    assert(layout.selected_game_cover.x + layout.selected_game_cover.width <
           layout.selected_game_panel.x + layout.selected_game_panel.width);
    assert(layout.controller_hints.y + layout.controller_hints.height
           <= layout.canvas.y + layout.canvas.height + 0.1f);
    assert(layout.controller_hints.width > layout.canvas.width * 0.95f);
    assert(layout.controller_hints.height > layout.canvas.height * 0.05f);

    assert(gx_main_menu_layout_compute(1280.0f, 960.0f,
                                       24.0f, 18.0f, &layout));
    assert(layout.canvas.width < 1280.0f);
    assert(layout.canvas.height < 960.0f);
    assert(layout.canvas.y > 0.0f);

    assert(!gx_main_menu_layout_compute(0.0f, 720.0f,
                                        0.0f, 0.0f, &layout));
}

int main(void)
{
    test_filtering_and_selection();
    test_favorites_filter_toggle_and_sort();
    test_unknown_metadata_and_launch_status();
    test_reference_layout_and_safe_area();
    puts("PASS: GENESIS PRO library menu model tests");
    return 0;
}
