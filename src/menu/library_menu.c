#include "library_menu.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

static int gx_compare_titles(const gx_library_game *a,
                             const gx_library_game *b)
{
    const unsigned char *left = (const unsigned char *)
        (a->title != NULL ? a->title : "");
    const unsigned char *right = (const unsigned char *)
        (b->title != NULL ? b->title : "");

    while (*left != '\0' && *right != '\0') {
        const int difference = tolower(*left) - tolower(*right);
        if (difference != 0)
            return difference;
        ++left;
        ++right;
    }
    if (*left != '\0')
        return 1;
    if (*right != '\0')
        return -1;
    return strcmp(a->title != NULL ? a->title : "",
                  b->title != NULL ? b->title : "");
}

static int gx_compare_by_title(const void *left, const void *right)
{
    return gx_compare_titles((const gx_library_game *)left,
                             (const gx_library_game *)right);
}

static int gx_compare_by_system(const void *left, const void *right)
{
    const gx_library_game *a = (const gx_library_game *)left;
    const gx_library_game *b = (const gx_library_game *)right;
    if (a->system != b->system)
        return (int)a->system - (int)b->system;
    return gx_compare_titles(a, b);
}

static void gx_sort_games(gx_library_menu *menu)
{
    if (menu == NULL || menu->games == NULL || menu->game_count < 2U)
        return;
    qsort(menu->games, menu->game_count, sizeof(gx_library_game),
          menu->sort == GX_LIBRARY_SORT_SYSTEM
              ? gx_compare_by_system : gx_compare_by_title);
}

static bool gx_game_matches_filter(const gx_library_menu *menu,
                                   const gx_library_game *game)
{
    if (menu == NULL || game == NULL)
        return false;
    if (menu->favorites_only && !game->favorite)
        return false;

    switch (menu->filter) {
    case GX_LIBRARY_FILTER_ALL:
        return true;
    case GX_LIBRARY_FILTER_MEGA_DRIVE:
        return game->system == GX_LIBRARY_SYSTEM_MEGA_DRIVE;
    case GX_LIBRARY_FILTER_MASTER_SYSTEM:
        return game->system == GX_LIBRARY_SYSTEM_MASTER_SYSTEM;
    case GX_LIBRARY_FILTER_GAME_GEAR:
        return game->system == GX_LIBRARY_SYSTEM_GAME_GEAR;
    case GX_LIBRARY_FILTER_SG1000:
        return game->system == GX_LIBRARY_SYSTEM_SG1000;
    default:
        return false;
    }
}

void gx_library_menu_init(gx_library_menu *menu,
                          gx_library_game *games,
                          size_t game_count)
{
    if (menu == NULL)
        return;

    menu->games = NULL;
    menu->game_count = 0U;
    menu->selected_visible_index = 0U;
    menu->filter = GX_LIBRARY_FILTER_ALL;
    menu->sort = GX_LIBRARY_SORT_TITLE;
    menu->favorites_only = false;
    gx_library_menu_set_games(menu, games, game_count);
}

void gx_library_menu_set_games(gx_library_menu *menu,
                               gx_library_game *games,
                               size_t game_count)
{
    if (menu == NULL)
        return;

    menu->games = games;
    menu->game_count = games != NULL ? game_count : 0U;
    menu->selected_visible_index = 0U;
    gx_sort_games(menu);
}

bool gx_library_menu_set_filter(gx_library_menu *menu,
                                gx_library_filter filter)
{
    if (menu == NULL || filter < GX_LIBRARY_FILTER_ALL ||
        filter >= GX_LIBRARY_FILTER_COUNT)
        return false;

    if (menu->filter != filter) {
        menu->filter = filter;
        menu->selected_visible_index = 0U;
    }
    return true;
}

gx_library_filter gx_library_menu_get_filter(const gx_library_menu *menu)
{
    return menu != NULL ? menu->filter : GX_LIBRARY_FILTER_ALL;
}

bool gx_library_menu_set_sort(gx_library_menu *menu, gx_library_sort sort)
{
    if (menu == NULL || sort < GX_LIBRARY_SORT_TITLE ||
        sort >= GX_LIBRARY_SORT_COUNT)
        return false;
    if (menu->sort != sort) {
        menu->sort = sort;
        gx_sort_games(menu);
        menu->selected_visible_index = 0U;
    }
    return true;
}

gx_library_sort gx_library_menu_get_sort(const gx_library_menu *menu)
{
    return menu != NULL ? menu->sort : GX_LIBRARY_SORT_TITLE;
}

bool gx_library_menu_set_favorites_only(gx_library_menu *menu, bool enabled)
{
    if (menu == NULL)
        return false;
    if (menu->favorites_only != enabled) {
        menu->favorites_only = enabled;
        menu->selected_visible_index = 0U;
    }
    return true;
}

bool gx_library_menu_favorites_only(const gx_library_menu *menu)
{
    return menu != NULL && menu->favorites_only;
}

bool gx_library_menu_toggle_selected_favorite(gx_library_menu *menu)
{
    gx_library_game *game;
    size_t visible_count;
    if (menu == NULL)
        return false;
    game = gx_library_menu_selected_game(menu);
    if (game == NULL)
        return false;
    game->favorite = !game->favorite;
    visible_count = gx_library_menu_visible_count(menu);
    if (visible_count == 0U)
        menu->selected_visible_index = 0U;
    else if (menu->selected_visible_index >= visible_count)
        menu->selected_visible_index = visible_count - 1U;
    return true;
}

size_t gx_library_menu_visible_count(const gx_library_menu *menu)
{
    size_t i;
    size_t count = 0U;

    if (menu == NULL || menu->games == NULL)
        return 0U;

    for (i = 0U; i < menu->game_count; ++i) {
        if (gx_game_matches_filter(menu, &menu->games[i]))
            ++count;
    }
    return count;
}

gx_library_game *gx_library_menu_get_visible_game(
    const gx_library_menu *menu, size_t visible_index)
{
    size_t i;
    size_t current = 0U;

    if (menu == NULL || menu->games == NULL)
        return NULL;

    for (i = 0U; i < menu->game_count; ++i) {
        if (!gx_game_matches_filter(menu, &menu->games[i]))
            continue;
        if (current == visible_index)
            return &menu->games[i];
        ++current;
    }
    return NULL;
}

gx_library_game *gx_library_menu_selected_game(
    const gx_library_menu *menu)
{
    if (menu == NULL)
        return NULL;
    return gx_library_menu_get_visible_game(
        menu, menu->selected_visible_index);
}

bool gx_library_menu_move_selection(gx_library_menu *menu, int direction)
{
    size_t count;
    size_t next;

    if (menu == NULL || direction == 0)
        return false;

    count = gx_library_menu_visible_count(menu);
    if (count == 0U)
        return false;

    next = menu->selected_visible_index;
    if (direction < 0) {
        if (next == 0U)
            return false;
        --next;
    } else {
        if (next + 1U >= count)
            return false;
        ++next;
    }

    if (next == menu->selected_visible_index)
        return false;

    menu->selected_visible_index = next;
    return true;
}

const char *gx_library_filter_label(gx_library_filter filter)
{
    switch (filter) {
    case GX_LIBRARY_FILTER_ALL: return "ВСЕ";
    case GX_LIBRARY_FILTER_MEGA_DRIVE: return "MD";
    case GX_LIBRARY_FILTER_MASTER_SYSTEM: return "SMS";
    case GX_LIBRARY_FILTER_GAME_GEAR: return "GG";
    case GX_LIBRARY_FILTER_SG1000: return "SG-1000";
    default: return "ВСЕ";
    }
}

const char *gx_library_sort_label(gx_library_sort sort)
{
    switch (sort) {
    case GX_LIBRARY_SORT_TITLE: return "НАЗВАНИЕ";
    case GX_LIBRARY_SORT_SYSTEM: return "СИСТЕМА";
    default: return "НАЗВАНИЕ";
    }
}

const char *gx_library_system_label(gx_library_system system)
{
    switch (system) {
    case GX_LIBRARY_SYSTEM_MEGA_DRIVE: return "MEGA DRIVE";
    case GX_LIBRARY_SYSTEM_MASTER_SYSTEM: return "MASTER SYSTEM";
    case GX_LIBRARY_SYSTEM_GAME_GEAR: return "GAME GEAR";
    case GX_LIBRARY_SYSTEM_SG1000: return "SG-1000";
    case GX_LIBRARY_SYSTEM_UNKNOWN:
    default: return "НЕ ОПРЕДЕЛЕНО";
    }
}

const char *gx_library_metadata_or_unknown(const char *value)
{
    return value != NULL && value[0] != '\0'
        ? value
        : "НЕ ОПРЕДЕЛЕНО";
}

const char *gx_library_launch_status_label(gx_library_launch_state state)
{
    switch (state) {
    case GX_LIBRARY_LAUNCH_READY:
        return "ГОТОВ К ЗАПУСКУ";
    case GX_LIBRARY_LAUNCH_FILE_MISSING:
        return "ФАЙЛ НЕ НАЙДЕН";
    case GX_LIBRARY_LAUNCH_CORE_UNAVAILABLE:
        return "ЯДРО НЕ НАЙДЕНО";
    case GX_LIBRARY_LAUNCH_UNSUPPORTED:
        return "ФОРМАТ НЕ ПОДДЕРЖИВАЕТСЯ";
    case GX_LIBRARY_LAUNCH_NOT_CHECKED:
    default:
        return "СТАТУС НЕ ПРОВЕРЕН";
    }
}

static gx_menu_rect gx_layout_rect(const gx_menu_rect *canvas,
                                   float x, float y,
                                   float width, float height)
{
    gx_menu_rect result;
    result.x = canvas->x + x * canvas->width;
    result.y = canvas->y + y * canvas->height;
    result.width = width * canvas->width;
    result.height = height * canvas->height;
    return result;
}

bool gx_main_menu_layout_compute(float viewport_width,
                                 float viewport_height,
                                 float safe_inset_x,
                                 float safe_inset_y,
                                 gx_main_menu_layout *layout)
{
    float available_width;
    float available_height;
    float canvas_width;
    float canvas_height;

    if (layout == NULL || viewport_width <= 0.0f ||
        viewport_height <= 0.0f)
        return false;

    if (safe_inset_x < 0.0f) safe_inset_x = 0.0f;
    if (safe_inset_y < 0.0f) safe_inset_y = 0.0f;

    if (safe_inset_x * 2.0f >= viewport_width ||
        safe_inset_y * 2.0f >= viewport_height)
        return false;

    available_width = viewport_width - 2.0f * safe_inset_x;
    available_height = viewport_height - 2.0f * safe_inset_y;

    if (available_width / available_height > (16.0f / 9.0f)) {
        canvas_height = available_height;
        canvas_width = canvas_height * (16.0f / 9.0f);
    } else {
        canvas_width = available_width;
        canvas_height = canvas_width * (9.0f / 16.0f);
    }

    layout->canvas.x = (viewport_width - canvas_width) * 0.5f;
    layout->canvas.y = (viewport_height - canvas_height) * 0.5f;
    layout->canvas.width = canvas_width;
    layout->canvas.height = canvas_height;

    /* Reference composition is authored at exactly 1280x720.
       Ratios below preserve the measured pixel rectangles at 720p and scale
       proportionally to 1080p without shifting the panels into safe-area
       margins. */
#define GX_X(value) ((value) / 1280.0f)
#define GX_Y(value) ((value) / 720.0f)
    layout->brand = gx_layout_rect(&layout->canvas,
        GX_X(42), GX_Y(19), GX_X(340), GX_Y(74));
    layout->platform_logos = gx_layout_rect(&layout->canvas,
        GX_X(897), GX_Y(25), GX_X(343), GX_Y(40));

    layout->library_panel = gx_layout_rect(&layout->canvas,
        GX_X(113), GX_Y(105), GX_X(500), GX_Y(394));
    layout->library_categories = gx_layout_rect(&layout->canvas,
        GX_X(158), GX_Y(163), GX_X(382), GX_Y(30));
    layout->library_list = gx_layout_rect(&layout->canvas,
        GX_X(126), GX_Y(207), GX_X(474), GX_Y(255));

    layout->selected_game_panel = gx_layout_rect(&layout->canvas,
        GX_X(831), GX_Y(103), GX_X(408), GX_Y(522));
    layout->selected_game_cover = gx_layout_rect(&layout->canvas,
        GX_X(861), GX_Y(154), GX_X(353), GX_Y(145));
    layout->selected_game_title = gx_layout_rect(&layout->canvas,
        GX_X(861), GX_Y(314), GX_X(353), GX_Y(34));
    layout->selected_game_metadata = gx_layout_rect(&layout->canvas,
        GX_X(861), GX_Y(357), GX_X(353), GX_Y(91));
    layout->quick_settings = gx_layout_rect(&layout->canvas,
        GX_X(861), GX_Y(455), GX_X(353), GX_Y(128));
    layout->launch_status = gx_layout_rect(&layout->canvas,
        GX_X(861), GX_Y(590), GX_X(353), GX_Y(24));

    layout->controller_hints = gx_layout_rect(&layout->canvas,
        GX_X(18), GX_Y(657), GX_X(1243), GX_Y(41));
#undef GX_X
#undef GX_Y

    return true;
}
