# GENESIS PRO background assets

The runtime loads an independent 1280x720 background texture:

- `menu_background.dds` — opaque DXT1/BC1 texture consumed by the Xenos background loader.
- `menu_background_1280x720.png` — matching preview/source image.

Generate both files from the repository artwork generator:

```powershell
python tools/generate_genesis_pro_background.py --output-dir assets/background
```

The generated artwork contains a deep-space star field, a four-arm spiral galaxy in the central negative space, a blue Earth with atmospheric rim, and a 16-bit console/controller silhouette. It deliberately contains no menu panels, game title, metadata or controller hints: those are drawn dynamically by ImGui over the background.

The full-menu Library image remains the composition/style reference only; never use it as the texture because that would bake duplicate UI into the background. The Xbox 360 build verifies that the DDS and PNG are copied beside the XEX. Host tests check the PNG output and the DDS header/size. Real Xenos rendering, color quality, memory use and frame-time still require physical console acceptance.
