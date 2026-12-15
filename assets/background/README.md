# Background asset

Place the approved clean space panorama here as:

- menu_background.dds — DXT1/BC1, 1280x720, opaque.
- menu_background_1280x720.png — optional preview only.

The full-menu screenshot from the Library is a visual reference and must not be used as a texture because it contains the menu panels and labels already.

Generate the DDS with:

    python tools/prepare_background.py input.png assets/background/menu_background.dds --width 1280 --height 720 --preview assets/background/menu_background_1280x720.png

The build copies this assets directory beside the XEX. If the DDS is absent, the frontend renders its procedural cosmic fallback.
