# Premium Glass 3D UI — integration baseline

This directory records the accepted visual direction for the Xbox 360 menu:
deep navy translucent surfaces, rounded corners, violet/blue edge bloom and
pale periwinkle glyphs.

## Included in this commit
- `src/menu/premium_glass_theme.h`: portable color, alpha, geometry and
  interaction-state tokens for the native menu renderer.
- The separately prepared 36-PNG source pack is distributed as
  `GENESIS_PRO_Premium_Glass_3D_UI_Assets.zip` in the ChatGPT conversation.

## Renderer integration contract
1. Load each PNG as a texture and preserve its alpha channel.
2. Composite surface, border and glow using alpha blending.
3. Render glyphs with linear filtering only when scaling; preserve crisp icon
   edges at native size.
4. Draw focus, pressed and disabled states from the theme tokens. Do not use
   mouse hover as the only focus indicator.
5. Route focus changes through the existing menu selection model and Xbox 360
   controller input path.
6. Verify texture format, alpha convention, GPU memory use and frame time on
   the target Xbox 360 build.

## Current implementation boundary
This commit adds the theme token header and integration contract. It does not
claim that the existing renderer already loads the PNG pack or displays the
new skin. The renderer entry point and build wiring must be inspected and
updated in a subsequent implementation commit, then compiled and tested.
