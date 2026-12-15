#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "library_menu_render.h"

typedef struct fake_renderer {
    unsigned rects;
    unsigned texts;
    unsigned images;
    bool saw_selected_title;
    bool saw_second_title;
    bool saw_controller_hints;
    bool saw_unknown;
} fake_renderer;

static void fake_rect(void *context, const gx_menu_rect *rect,
                      gx_menu_color fill, gx_menu_color border,
                      float radius, float border_width, float glow)
{
    fake_renderer *f = (fake_renderer *)context;
    assert(rect != NULL);
    (void)fill; (void)border; (void)radius; (void)border_width; (void)glow;
    ++f->rects;
}

static void fake_text(void *context, const gx_menu_rect *rect,
                      const char *text, gx_menu_text_role role,
                      gx_menu_text_align align, float scale)
{
    fake_renderer *f = (fake_renderer *)context;
    assert(rect != NULL && text != NULL);
    (void)role; (void)align; (void)scale;
    ++f->texts;
    if (strcmp(text, "Sonic 2") == 0) f->saw_selected_title = true;
    if (strcmp(text, "Alex Kidd") == 0) f->saw_second_title = true;
    if (strstr(text, "L3 + R3") != NULL) f->saw_controller_hints = true;
    if (strcmp(text, "НЕ ОПРЕДЕЛЕНО") == 0) f->saw_unknown = true;
}

static void fake_image(void *context, const gx_menu_rect *rect,
                       const char *asset_path, bool contain)
{
    fake_renderer *f = (fake_renderer *)context;
    assert(rect != NULL && asset_path != NULL);
    (void)contain;
    ++f->images;
}

int main(void)
{
    static const gx_library_game games[] = {
        { "Sonic 2", "roms/sonic2.bin", NULL, NULL, NULL, NULL,
          GX_LIBRARY_SYSTEM_MEGA_DRIVE, GX_LIBRARY_LAUNCH_READY,
          0U, false, false },
        { "Alex Kidd", "roms/alex.sms", NULL, "PAL", NULL, "ABCD1234",
          GX_LIBRARY_SYSTEM_MASTER_SYSTEM, GX_LIBRARY_LAUNCH_NOT_CHECKED,
          0U, false, false }
    };
    const gx_menu_draw_ops ops = { fake_rect, fake_text, fake_image };
    gx_menu_render_options options;
    gx_library_menu menu;
    fake_renderer fake;

    memset(&options, 0, sizeof(options));
    memset(&fake, 0, sizeof(fake));
    options.background_asset = "assets/background/space_clean.png";
    options.video_filter = "CRT LIGHT";
    options.scaling_mode = "INTEGER";
    options.audio_mode = "YM2612";
    options.region = "AUTO";
    options.animation_time_seconds = 0.5f;
    options.safe_inset_x = 16.0f;
    options.safe_inset_y = 12.0f;

    gx_library_menu_init(&menu, games, sizeof(games) / sizeof(games[0]));
    assert(gx_library_menu_render(&menu, 1280.0f, 720.0f,
                                  &ops, &fake, &options));
    assert(fake.rects >= 4U);
    assert(fake.texts > 15U);
    assert(fake.images >= 1U);
    assert(fake.saw_selected_title);
    assert(fake.saw_controller_hints);
    assert(fake.saw_unknown);

    assert(gx_library_menu_move_selection(&menu, 1));
    memset(&fake, 0, sizeof(fake));
    assert(gx_library_menu_render(&menu, 1280.0f, 720.0f,
                                  &ops, &fake, &options));
    assert(fake.saw_second_title);

    assert(!gx_library_menu_render(&menu, 0.0f, 720.0f,
                                   &ops, &fake, &options));

    puts("PASS: GENESIS PRO menu renderer contract tests");
    return 0;
}
