#include "library_menu.h"

static bool gx_game_matches_filter(const gx_library_game *game,
                                   gx_library_filter filter)
{
    if (game == NULL || filter == GX_LIBRARY_FILTER_ALL)
        return game != NULL;

    switch (filter) {
    case GX_LIBRARY_FILTER_MEGA_DRIVE:
        return game->system == GX_LIBRARY_SYSTEM_MEGA_DRIVE;
    case GX_LIBRARY_FILTER_MASTER_SYSTEM:
        return game->system == GX_LIBRARY_SYSTEM_MASTER_SYSTEM;
    case GX_LIBRARY_FILTER_GAME_GEAR:
        return game->system == GX_LIBRARY_SYSTEM_GAME_GEAR;
    case GX_LIBRARY_FILTER_SG1000:
        return game->system == GX_LIBRARY_SYSTEM_SG1000;
    case GX_LIBRARY_FILTER_ALL:
        return true;
    default:
        return false;
    }
}

void gx_library_menu_init(gx_library_menu *menu,
                          const gx_library_game *games,
                          size_t game_count)
{
    if (menu == NULL)
        return;

    menu->games = NULL;
    menu->game_count = 0U;
    menu->selected_visible_index = 0U;
    menu->filter = GX_LIBRARY_FILTER_ALL;
    gx_library_menu_set_games(menu, games, game_count);
}

void gx_library_menu_set_games(gx_library_menu *menu,
                               const gx_library_game *games,
                               size_t game_count)
{
    if (menu == NULL)
        return;

    menu->games = games;
    menu->game_count = games != NULL ? game_count : 0U;
    menu->selected_visible_index = 0U;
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

size_t gx_library_menu_visible_count(const gx_library_menu *menu)
{
    size_t i;
    size_t count = 0U;

    if (menu == NULL || menu->games == NULL)
        return 0U;

    for (i = 0U; i < menu->game_count; ++i) {
        if (gx_game_matches_filter(&menu->games[i], menu->filter))
            ++count;
    }
    return count;
}

const gx_library_game *gx_library_menu_get_visible_game(
    const gx_library_menu *menu, size_t visible_index)
{
    size_t i;
    size_t current = 0U;

    if (menu == NULL || menu->games == NULL)
        return NULL;

    for (i = 0U; i < menu->game_count; ++i) {
        if (!gx_game_matches_filter(&menu->games[i], menu->filter))
            continue;
        if (current == visible_index)
            return &menu->games[i];
        ++current;
    }
    return NULL;
}

const gx_library_game *gx_library_menu_selected_game(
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

    /* Proportions are taken from the approved 16:9 menu reference. */
    /* Geometry is locked to the approved GENESIS PRO menu screenshot.
       At 1280x720 the library occupies the left 614 px, the details panel
       the right 546 px, with a 48 px visual gutter. */
    layout->brand = gx_layout_rect(&layout->canvas,
        0.032f, 0.022f, 0.340f, 0.095f);
    layout->platform_logos = gx_layout_rect(&layout->canvas,
        0.720f, 0.025f, 0.250f, 0.085f);

    layout->library_panel = gx_layout_rect(&layout->canvas,
        0.028f, 0.140f, 0.480f, 0.700f);
    layout->library_categories = gx_layout_rect(&layout->canvas,
        0.052f, 0.225f, 0.432f, 0.058f);
    layout->library_list = gx_layout_rect(&layout->canvas,
        0.045f, 0.292f, 0.446f, 0.360f);

    layout->selected_game_panel = gx_layout_rect(&layout->canvas,
        0.545f, 0.140f, 0.427f, 0.720f);
    layout->selected_game_cover = gx_layout_rect(&layout->canvas,
        0.572f, 0.210f, 0.373f, 0.200f);
    layout->selected_game_title = gx_layout_rect(&layout->canvas,
        0.574f, 0.425f, 0.370f, 0.045f);
    layout->selected_game_metadata = gx_layout_rect(&layout->canvas,
        0.574f, 0.480f, 0.370f, 0.135f);
    layout->quick_settings = gx_layout_rect(&layout->canvas,
        0.574f, 0.630f, 0.370f, 0.190f);
    layout->launch_status = gx_layout_rect(&layout->canvas,
        0.574f, 0.826f, 0.370f, 0.032f);

    layout->controller_hints = gx_layout_rect(&layout->canvas,
        0.014f, 0.900f, 0.972f, 0.078f);

    return true;
}
