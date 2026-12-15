#ifndef GX_PREMIUM_GLASS_THEME_H
#define GX_PREMIUM_GLASS_THEME_H

/*
 * GENESIS PRO / Genesis Plus GX — Premium Glass 3D UI theme tokens.
 * Renderer-agnostic constants only: no GPU calls or platform dependencies.
 * The renderer must apply alpha blending and glow; do not draw these values
 * as opaque flat rectangles.
 */

#define GX_GLASS_COLOR_BACKGROUND       0x080B2B
#define GX_GLASS_COLOR_SURFACE          0x11143F
#define GX_GLASS_COLOR_SURFACE_HIGHLIGHT 0x252A68
#define GX_GLASS_COLOR_BORDER           0x6E78C8
#define GX_GLASS_COLOR_GLYPH            0xC4D2FF
#define GX_GLASS_COLOR_GLOW_BLUE        0x566DFF
#define GX_GLASS_COLOR_GLOW_VIOLET      0x9B72FF

#define GX_GLASS_ALPHA_SURFACE          0.78f
#define GX_GLASS_ALPHA_BORDER           0.62f
#define GX_GLASS_ALPHA_GLYPH            1.00f
#define GX_GLASS_ALPHA_GLOW             0.34f

#define GX_GLASS_BUTTON_SIZE            96
#define GX_GLASS_BUTTON_RADIUS          16
#define GX_GLASS_BUTTON_BORDER_WIDTH    1
#define GX_GLASS_ICON_SIZE              42
#define GX_GLASS_GRID_GAP               24
#define GX_GLASS_PANEL_RADIUS           22
#define GX_GLASS_PANEL_PADDING          24

#define GX_GLASS_GLOW_BLUR_RADIUS       14
#define GX_GLASS_GLOW_SPREAD            5
#define GX_GLASS_FOCUS_SCALE_PERCENT    104
#define GX_GLASS_PRESS_SCALE_PERCENT    96

typedef enum gx_glass_interaction_state {
    GX_GLASS_STATE_IDLE = 0,
    GX_GLASS_STATE_FOCUSED,
    GX_GLASS_STATE_PRESSED,
    GX_GLASS_STATE_DISABLED
} gx_glass_interaction_state;

#endif /* GX_PREMIUM_GLASS_THEME_H */
