#ifndef GX_LIBRARY_MENU_RENDER_H
#define GX_LIBRARY_MENU_RENDER_H

#include "library_menu.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct gx_menu_color {
    float r, g, b, a;
} gx_menu_color;

typedef enum gx_menu_text_role {
    GX_MENU_TEXT_BRAND = 0,
    GX_MENU_TEXT_HEADER,
    GX_MENU_TEXT_BODY,
    GX_MENU_TEXT_MUTED,
    GX_MENU_TEXT_ACCENT,
    GX_MENU_TEXT_SELECTED,
    GX_MENU_TEXT_GOOD,
    GX_MENU_TEXT_WARNING
} gx_menu_text_role;

typedef enum gx_menu_text_align {
    GX_MENU_ALIGN_LEFT = 0,
    GX_MENU_ALIGN_CENTER,
    GX_MENU_ALIGN_RIGHT
} gx_menu_text_align;

/*
 * Minimal renderer contract. The Xbox 360 implementation maps these three
 * callbacks to Xenos/XDK drawing and imgui-xenon. Host tests use a fake
 * renderer. No Vulkan, GLFW, SPIR-V or desktop API leaks into this module.
 * Text must be clipped to its rectangle by the backend.
 */
typedef struct gx_menu_draw_ops {
    void (*draw_rect)(void *context, const gx_menu_rect *rect,
                      gx_menu_color fill, gx_menu_color border,
                      float radius, float border_width, float glow);
    void (*draw_text)(void *context, const gx_menu_rect *rect,
                      const char *text, gx_menu_text_role role,
                      gx_menu_text_align align, float scale);
    void (*draw_image)(void *context, const gx_menu_rect *rect,
                       const char *asset_path, bool contain);
} gx_menu_draw_ops;

typedef struct gx_menu_render_options {
    const char *background_asset;
    const char *brand_asset;
    const char *sega_logo_asset;
    const char *xbox_logo_asset;
    const char *video_filter;
    const char *scaling_mode;
    const char *audio_mode;
    const char *region;
    float animation_time_seconds;
    float safe_inset_x;
    float safe_inset_y;
} gx_menu_render_options;

/*
 * Draws the approved GENESIS PRO menu composition into viewport dimensions.
 * The full approved screenshot is a reference image, never a background
 * texture. background_asset must point to a clean scene without UI baked in.
 * Missing optional images are represented by text/shape placeholders.
 */
bool gx_library_menu_render(const gx_library_menu *menu,
                            float viewport_width,
                            float viewport_height,
                            const gx_menu_draw_ops *ops,
                            void *renderer_context,
                            const gx_menu_render_options *options);

#ifdef __cplusplus
}
#endif

#endif
