#ifndef GX_LIBRARY_MENU_H
#define GX_LIBRARY_MENU_H

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum gx_library_system {
    GX_LIBRARY_SYSTEM_UNKNOWN = 0,
    GX_LIBRARY_SYSTEM_MEGA_DRIVE,
    GX_LIBRARY_SYSTEM_MASTER_SYSTEM,
    GX_LIBRARY_SYSTEM_GAME_GEAR,
    GX_LIBRARY_SYSTEM_SG1000
} gx_library_system;

typedef enum gx_library_filter {
    GX_LIBRARY_FILTER_ALL = 0,
    GX_LIBRARY_FILTER_MEGA_DRIVE,
    GX_LIBRARY_FILTER_MASTER_SYSTEM,
    GX_LIBRARY_FILTER_GAME_GEAR,
    GX_LIBRARY_FILTER_SG1000,
    GX_LIBRARY_FILTER_COUNT
} gx_library_filter;

typedef enum gx_library_sort {
    GX_LIBRARY_SORT_TITLE = 0,
    GX_LIBRARY_SORT_SYSTEM,
    GX_LIBRARY_SORT_COUNT
} gx_library_sort;

typedef enum gx_library_launch_state {
    GX_LIBRARY_LAUNCH_NOT_CHECKED = 0,
    GX_LIBRARY_LAUNCH_READY,
    GX_LIBRARY_LAUNCH_FILE_MISSING,
    GX_LIBRARY_LAUNCH_CORE_UNAVAILABLE,
    GX_LIBRARY_LAUNCH_UNSUPPORTED
} gx_library_launch_state;

/*
 * Non-owning record supplied by the ROM scanner/metadata layer.
 * All string pointers must remain valid while the menu uses the record.
 * Empty or NULL metadata is displayed as "НЕ ОПРЕДЕЛЕНО".
 */
typedef struct gx_library_game {
    const char *title;
    const char *rom_path;
    const char *cover_path;
    const char *region;
    const char *revision;
    const char *crc32;
    gx_library_system system;
    gx_library_launch_state launch_state;
    size_t save_state_count;
    bool has_sram;
    bool favorite;
} gx_library_game;

typedef struct gx_library_menu {
    gx_library_game *games;
    size_t game_count;
    size_t selected_visible_index;
    gx_library_filter filter;
    gx_library_sort sort;
    bool favorites_only;
} gx_library_menu;

typedef struct gx_menu_rect {
    float x;
    float y;
    float width;
    float height;
} gx_menu_rect;

/*
 * Absolute pixel rectangles calculated from a centered 16:9 design canvas.
 * A backend maps these rectangles to its own drawing primitives.
 */
typedef struct gx_main_menu_layout {
    gx_menu_rect canvas;
    gx_menu_rect brand;
    gx_menu_rect platform_logos;
    gx_menu_rect library_panel;
    gx_menu_rect library_categories;
    gx_menu_rect library_list;
    gx_menu_rect selected_game_panel;
    gx_menu_rect selected_game_cover;
    gx_menu_rect selected_game_title;
    gx_menu_rect selected_game_metadata;
    gx_menu_rect quick_settings;
    gx_menu_rect launch_status;
    gx_menu_rect controller_hints;
} gx_main_menu_layout;

void gx_library_menu_init(gx_library_menu *menu,
                          gx_library_game *games,
                          size_t game_count);
void gx_library_menu_set_games(gx_library_menu *menu,
                               gx_library_game *games,
                               size_t game_count);
bool gx_library_menu_set_filter(gx_library_menu *menu,
                                gx_library_filter filter);
gx_library_filter gx_library_menu_get_filter(const gx_library_menu *menu);
bool gx_library_menu_set_sort(gx_library_menu *menu, gx_library_sort sort);
gx_library_sort gx_library_menu_get_sort(const gx_library_menu *menu);
bool gx_library_menu_set_favorites_only(gx_library_menu *menu, bool enabled);
bool gx_library_menu_favorites_only(const gx_library_menu *menu);
bool gx_library_menu_toggle_selected_favorite(gx_library_menu *menu);
size_t gx_library_menu_visible_count(const gx_library_menu *menu);
gx_library_game *gx_library_menu_get_visible_game(
    const gx_library_menu *menu, size_t visible_index);
gx_library_game *gx_library_menu_selected_game(
    const gx_library_menu *menu);
bool gx_library_menu_move_selection(gx_library_menu *menu, int direction);

const char *gx_library_filter_label(gx_library_filter filter);
const char *gx_library_sort_label(gx_library_sort sort);
const char *gx_library_system_label(gx_library_system system);
const char *gx_library_metadata_or_unknown(const char *value);
const char *gx_library_launch_status_label(gx_library_launch_state state);

/*
 * Computes the composition shown in the approved screenshot.
 * safe_inset_x/y are pixel insets applied to all four sides before a
 * centered 16:9 canvas is fitted. Returns false for invalid dimensions.
 */
bool gx_main_menu_layout_compute(float viewport_width,
                                 float viewport_height,
                                 float safe_inset_x,
                                 float safe_inset_y,
                                 gx_main_menu_layout *layout);

#ifdef __cplusplus
}
#endif

#endif /* GX_LIBRARY_MENU_H */
