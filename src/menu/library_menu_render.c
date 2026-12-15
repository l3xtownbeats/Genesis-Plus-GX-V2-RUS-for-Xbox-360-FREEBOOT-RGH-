#include "library_menu_render.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define GX_ROWS_VISIBLE 5U

static const gx_menu_color C_CLEAR = { 0.015f, 0.035f, 0.090f, 0.94f };
static const gx_menu_color C_PANEL = { 0.018f, 0.055f, 0.145f, 0.86f };
static const gx_menu_color C_PANEL_DARK = { 0.010f, 0.025f, 0.075f, 0.92f };
static const gx_menu_color C_CYAN = { 0.05f, 0.68f, 1.00f, 0.96f };
static const gx_menu_color C_CYAN_DIM = { 0.08f, 0.36f, 0.68f, 0.70f };
static const gx_menu_color C_WHITE = { 0.91f, 0.94f, 1.00f, 1.00f };
static const gx_menu_color C_MUTED = { 0.62f, 0.71f, 0.88f, 0.92f };
static const gx_menu_color C_GOLD = { 1.00f, 0.61f, 0.06f, 1.00f };
static const gx_menu_color C_GREEN = { 0.04f, 0.94f, 0.46f, 1.00f };
static const gx_menu_color C_RED = { 1.00f, 0.24f, 0.32f, 1.00f };

static gx_menu_rect gx_rect(float x, float y, float w, float h)
{
    gx_menu_rect r;
    r.x = x; r.y = y; r.width = w; r.height = h;
    return r;
}

static gx_menu_rect gx_inner(const gx_menu_rect *r,
                             float left, float top,
                             float right, float bottom)
{
    return gx_rect(r->x + left, r->y + top,
                   r->width - left - right,
                   r->height - top - bottom);
}

static void gx_text(const gx_menu_draw_ops *ops, void *ctx,
                    const gx_menu_rect *r, const char *text,
                    gx_menu_text_role role, gx_menu_text_align align,
                    float scale)
{
    if (ops->draw_text != NULL && text != NULL)
        ops->draw_text(ctx, r, text, role, align, scale);
}

static void gx_panel(const gx_menu_draw_ops *ops, void *ctx,
                     const gx_menu_rect *r, float glow)
{
    if (ops->draw_rect != NULL)
        ops->draw_rect(ctx, r, C_PANEL, C_CYAN_DIM, 13.0f, 1.5f, glow);
}

static void gx_line(const gx_menu_draw_ops *ops, void *ctx,
                    float x, float y, float width)
{
    gx_menu_rect r = gx_rect(x, y, width, 1.0f);
    if (ops->draw_rect != NULL)
        ops->draw_rect(ctx, &r, C_CYAN_DIM, C_CYAN_DIM, 0.0f, 0.0f, 0.0f);
}

static const char *gx_safe(const char *s)
{
    return gx_library_metadata_or_unknown(s);
}

static void gx_draw_filter_chips(const gx_library_menu *menu,
                                 const gx_main_menu_layout *layout,
                                 const gx_menu_draw_ops *ops, void *ctx)
{
    static const gx_library_filter filters[] = {
        GX_LIBRARY_FILTER_ALL,
        GX_LIBRARY_FILTER_MEGA_DRIVE,
        GX_LIBRARY_FILTER_MASTER_SYSTEM,
        GX_LIBRARY_FILTER_GAME_GEAR,
        GX_LIBRARY_FILTER_SG1000
    };
    static const float widths[] = { 0.078f, 0.050f, 0.060f, 0.048f, 0.110f };
    float x = layout->library_categories.x;
    size_t i;

    for (i = 0U; i < sizeof(filters) / sizeof(filters[0]); ++i) {
        float w = layout->library_categories.width * widths[i];
        gx_menu_rect chip = gx_rect(x, layout->library_categories.y, w,
                                    layout->library_categories.height);
        bool active = gx_library_menu_get_filter(menu) == filters[i];
        if (ops->draw_rect != NULL && active)
            ops->draw_rect(ctx, &chip, C_CYAN, C_CYAN, 7.0f, 1.0f, 0.25f);
        gx_text(ops, ctx, &chip, gx_library_filter_label(filters[i]),
                active ? GX_MENU_TEXT_SELECTED : GX_MENU_TEXT_BODY,
                GX_MENU_ALIGN_CENTER, active ? 0.92f : 0.86f);
        x += w + layout->canvas.width * 0.010f;
    }
}

static void gx_draw_game_list(const gx_library_menu *menu,
                              const gx_main_menu_layout *layout,
                              const gx_menu_draw_ops *ops, void *ctx,
                              float pulse)
{
    size_t count = gx_library_menu_visible_count(menu);
    size_t selected = menu->selected_visible_index;
    size_t first = selected >= GX_ROWS_VISIBLE
                 ? selected - (GX_ROWS_VISIBLE - 1U) : 0U;
    size_t row;
    float row_h = layout->library_list.height / (float)GX_ROWS_VISIBLE;

    for (row = 0U; row < GX_ROWS_VISIBLE && first + row < count; ++row) {
        size_t index = first + row;
        const gx_library_game *game =
            gx_library_menu_get_visible_game(menu, index);
        gx_menu_rect row_rect = gx_rect(layout->library_list.x,
            layout->library_list.y + (float)row * row_h,
            layout->library_list.width, row_h * 0.88f);
        gx_menu_rect marker = gx_inner(&row_rect, 7.0f, 0.0f,
                                       row_rect.width - 8.0f, 0.0f);
        char label[256];
        if (game == NULL)
            continue;

        if (index == selected) {
            if (ops->draw_rect != NULL)
                ops->draw_rect(ctx, &row_rect, C_PANEL_DARK, C_CYAN,
                               7.0f, 2.0f, pulse);
            gx_text(ops, ctx, &marker, "▶", GX_MENU_TEXT_ACCENT,
                    GX_MENU_ALIGN_LEFT, 1.0f);
            row_rect.x += row_rect.width * 0.10f;
            row_rect.width *= 0.86f;
            gx_text(ops, ctx, &row_rect, gx_safe(game->title),
                    GX_MENU_TEXT_SELECTED, GX_MENU_ALIGN_LEFT, 0.94f);
        } else {
            snprintf(label, sizeof(label), "%s", gx_safe(game->title));
            row_rect.x += row_rect.width * 0.12f;
            row_rect.width *= 0.84f;
            gx_text(ops, ctx, &row_rect, label, GX_MENU_TEXT_BODY,
                    GX_MENU_ALIGN_LEFT, 0.91f);
        }
    }

    {
        char count_text[64];
        gx_menu_rect r = gx_rect(layout->library_panel.x +
            layout->library_panel.width * 0.055f,
            layout->library_panel.y + layout->library_panel.height * 0.91f,
            layout->library_panel.width * 0.88f,
            layout->library_panel.height * 0.055f);
        snprintf(count_text, sizeof(count_text), "НАЙДЕНО: %lu ИГР",
                 (unsigned long)count);
        gx_text(ops, ctx, &r, count_text, GX_MENU_TEXT_ACCENT,
                GX_MENU_ALIGN_LEFT, 0.78f);
    }
}

static void gx_draw_selected_game(const gx_library_menu *menu,
                                  const gx_main_menu_layout *layout,
                                  const gx_menu_draw_ops *ops, void *ctx,
                                  const gx_menu_render_options *options,
                                  float pulse)
{
    const gx_library_game *game = gx_library_menu_selected_game(menu);
    gx_menu_rect r;
    char state_text[96];
    const char *title;
    const char *system;
    const char *status;
    float label_h;

    r = gx_rect(layout->selected_game_panel.x +
                layout->selected_game_panel.width * 0.055f,
                layout->selected_game_panel.y +
                layout->selected_game_panel.height * 0.025f,
                layout->selected_game_panel.width * 0.90f,
                layout->selected_game_panel.height * 0.050f);
    gx_text(ops, ctx, &r, "СЕЙЧАС ВЫБРАНО", GX_MENU_TEXT_HEADER,
            GX_MENU_ALIGN_LEFT, 1.0f);

    if (game == NULL) {
        gx_text(ops, ctx, &layout->selected_game_cover,
                "БИБЛИОТЕКА ПУСТА", GX_MENU_TEXT_MUTED,
                GX_MENU_ALIGN_CENTER, 0.95f);
        return;
    }

    if (ops->draw_rect != NULL)
        ops->draw_rect(ctx, &layout->selected_game_cover, C_PANEL_DARK,
                       C_CYAN_DIM, 4.0f, 1.0f, 0.0f);

    if (ops->draw_image != NULL) {
        if (game->cover_path != NULL && game->cover_path[0] != '\0')
            ops->draw_image(ctx, &layout->selected_game_cover,
                            game->cover_path, false);
        else {
            gx_text(ops, ctx, &layout->selected_game_cover,
                    "ОБЛОЖКА НЕ НАЙДЕНА", GX_MENU_TEXT_MUTED,
                    GX_MENU_ALIGN_CENTER, 0.78f);
        }
    }

    title = gx_safe(game->title);
    system = gx_library_system_label(game->system);
    status = gx_library_launch_status_label(game->launch_state);

    r = layout->selected_game_title;
    gx_text(ops, ctx, &r, title, GX_MENU_TEXT_SELECTED,
            GX_MENU_ALIGN_LEFT, 0.93f);

    label_h = layout->selected_game_metadata.height / 4.0f;
    r = gx_rect(layout->selected_game_metadata.x,
                layout->selected_game_metadata.y,
                layout->selected_game_metadata.width, label_h);
    gx_text(ops, ctx, &r, system, GX_MENU_TEXT_BODY,
            GX_MENU_ALIGN_LEFT, 0.82f);
    r.y += label_h;
    gx_text(ops, ctx, &r, gx_safe(game->region), GX_MENU_TEXT_BODY,
            GX_MENU_ALIGN_LEFT, 0.82f);
    r.y += label_h;
    gx_text(ops, ctx, &r, gx_safe(game->revision), GX_MENU_TEXT_BODY,
            GX_MENU_ALIGN_LEFT, 0.82f);
    r.y += label_h;
    gx_text(ops, ctx, &r, gx_safe(game->crc32), GX_MENU_TEXT_BODY,
            GX_MENU_ALIGN_LEFT, 0.82f);

    gx_line(ops, ctx, layout->quick_settings.x,
            layout->quick_settings.y,
            layout->quick_settings.width);

    r = gx_rect(layout->quick_settings.x,
                layout->quick_settings.y + 2.0f,
                layout->quick_settings.width, label_h);
    gx_text(ops, ctx, &r, "БЫСТРЫЕ НАСТРОЙКИ",
            GX_MENU_TEXT_HEADER, GX_MENU_ALIGN_LEFT, 0.90f);

    r.y += label_h;
    gx_text(ops, ctx, &r, "Видеофильтр", GX_MENU_TEXT_MUTED,
            GX_MENU_ALIGN_LEFT, 0.76f);
    r.x += r.width * 0.48f; r.width *= 0.52f;
    gx_text(ops, ctx, &r, gx_safe(options != NULL ? options->video_filter : NULL),
            GX_MENU_TEXT_BODY, GX_MENU_ALIGN_LEFT, 0.76f);

    r = gx_rect(layout->quick_settings.x,
                layout->quick_settings.y + 2.0f + 2.0f * label_h,
                layout->quick_settings.width, label_h);
    gx_text(ops, ctx, &r, "Масштаб", GX_MENU_TEXT_MUTED,
            GX_MENU_ALIGN_LEFT, 0.76f);
    r.x += r.width * 0.48f; r.width *= 0.52f;
    gx_text(ops, ctx, &r, gx_safe(options != NULL ? options->scaling_mode : NULL),
            GX_MENU_TEXT_BODY, GX_MENU_ALIGN_LEFT, 0.76f);

    r = gx_rect(layout->quick_settings.x,
                layout->quick_settings.y + 3.0f * label_h,
                layout->quick_settings.width, label_h);
    gx_text(ops, ctx, &r, "Звук", GX_MENU_TEXT_MUTED,
            GX_MENU_ALIGN_LEFT, 0.76f);
    r.x += r.width * 0.48f; r.width *= 0.52f;
    gx_text(ops, ctx, &r, gx_safe(options != NULL ? options->audio_mode : NULL),
            GX_MENU_TEXT_BODY, GX_MENU_ALIGN_LEFT, 0.76f);

    r = gx_rect(layout->quick_settings.x,
                layout->quick_settings.y + 4.0f * label_h,
                layout->quick_settings.width, label_h);
    gx_text(ops, ctx, &r, "Регион", GX_MENU_TEXT_MUTED,
            GX_MENU_ALIGN_LEFT, 0.76f);
    r.x += r.width * 0.48f; r.width *= 0.52f;
    gx_text(ops, ctx, &r, gx_safe(options != NULL ? options->region : NULL),
            GX_MENU_TEXT_BODY, GX_MENU_ALIGN_LEFT, 0.76f);

    gx_line(ops, ctx, layout->launch_status.x,
            layout->launch_status.y - 2.0f,
            layout->launch_status.width);

    snprintf(state_text, sizeof(state_text), "STATES: %lu  |  SRAM: %s",
             (unsigned long)game->save_state_count,
             game->has_sram ? "YES" : "NO");
    r = layout->launch_status;
    if (ops->draw_rect != NULL && game->launch_state == GX_LIBRARY_LAUNCH_READY)
        ops->draw_rect(ctx, &gx_rect(0,0,0,0), C_GREEN, C_GREEN, 0, 0, 0);
    gx_text(ops, ctx, &r, state_text, GX_MENU_TEXT_MUTED,
            GX_MENU_ALIGN_LEFT, 0.70f);
    r.y += r.height * 0.55f;
    gx_text(ops, ctx, &r, status,
            game->launch_state == GX_LIBRARY_LAUNCH_READY
                ? GX_MENU_TEXT_GOOD : GX_MENU_TEXT_WARNING,
            GX_MENU_ALIGN_LEFT, 0.82f);
    (void)pulse;
}

bool gx_library_menu_render(const gx_library_menu *menu,
                            float viewport_width,
                            float viewport_height,
                            const gx_menu_draw_ops *ops,
                            void *renderer_context,
                            const gx_menu_render_options *options)
{
    gx_main_menu_layout layout;
    gx_menu_rect full;
    gx_menu_rect r;
    float pulse;

    if (menu == NULL || ops == NULL ||
        ops->draw_rect == NULL || ops->draw_text == NULL)
        return false;

    if (!gx_main_menu_layout_compute(viewport_width, viewport_height,
            options != NULL ? options->safe_inset_x : 0.0f,
            options != NULL ? options->safe_inset_y : 0.0f, &layout))
        return false;

    pulse = 0.50f;
    if (options != NULL)
        pulse = 0.50f + 0.50f *
            (float)sin(options->animation_time_seconds * 2.2f);

    full = layout.canvas;
    if (options != NULL && options->background_asset != NULL &&
        options->background_asset[0] != '\0' && ops->draw_image != NULL)
        ops->draw_image(renderer_context, &full, options->background_asset, false);
    else
        ops->draw_rect(renderer_context, &full, C_CLEAR, C_CLEAR, 0.0f, 0.0f, 0.0f);

    if (options != NULL && options->brand_asset != NULL &&
        ops->draw_image != NULL)
        ops->draw_image(renderer_context, &layout.brand,
                        options->brand_asset, true);
    else {
        gx_text(ops, renderer_context, &layout.brand, "GENESIS",
                GX_MENU_TEXT_BRAND, GX_MENU_ALIGN_LEFT, 1.35f);
        r = layout.brand;
        r.y += r.height * 0.48f;
        gx_text(ops, renderer_context, &r, "PLUS GX",
                GX_MENU_TEXT_BRAND, GX_MENU_ALIGN_LEFT, 1.05f);
    }

    if (options != NULL && options->sega_logo_asset != NULL &&
        ops->draw_image != NULL)
        ops->draw_image(renderer_context, &layout.platform_logos,
                        options->sega_logo_asset, true);
    else
        gx_text(ops, renderer_context, &layout.platform_logos, "SEGA",
                GX_MENU_TEXT_ACCENT, GX_MENU_ALIGN_RIGHT, 0.95f);

    gx_panel(ops, renderer_context, &layout.library_panel, pulse);
    gx_panel(ops, renderer_context, &layout.selected_game_panel, pulse * 0.7f);

    r = gx_rect(layout.library_panel.x +
                layout.library_panel.width * 0.05f,
                layout.library_panel.y +
                layout.library_panel.height * 0.035f,
                layout.library_panel.width * 0.90f,
                layout.library_panel.height * 0.075f);
    gx_text(ops, renderer_context, &r, "БИБЛИОТЕКА ИГР",
            GX_MENU_TEXT_HEADER, GX_MENU_ALIGN_CENTER, 1.0f);

    gx_draw_filter_chips(menu, &layout, ops, renderer_context);
    gx_draw_game_list(menu, &layout, ops, renderer_context, pulse);
    gx_draw_selected_game(menu, &layout, ops, renderer_context,
                          options, pulse);

    gx_panel(ops, renderer_context, &layout.controller_hints, 0.35f);
    r = gx_inner(&layout.controller_hints,
                 layout.controller_hints.width * 0.012f, 0.0f,
                 layout.controller_hints.width * 0.012f, 0.0f);
    gx_text(ops, renderer_context, &r,
            "A — ЗАПУСК    B — НАЗАД    LS / D-PAD — НАВИГАЦИЯ"
            "    L3 + R3 — МЕНЮ В ИГРЕ    LB / RB — ФИЛЬТР",
            GX_MENU_TEXT_SELECTED, GX_MENU_ALIGN_CENTER, 0.78f);

    if (options != NULL && options->xbox_logo_asset != NULL &&
        ops->draw_image != NULL) {
        r = gx_rect(layout.platform_logos.x,
                    layout.platform_logos.y + layout.platform_logos.height * 0.48f,
                    layout.platform_logos.width,
                    layout.platform_logos.height * 0.52f);
        ops->draw_image(renderer_context, &r, options->xbox_logo_asset, true);
    }

    return true;
}
