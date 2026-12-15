# Xbox 360 XEX target

This target uses xsdk directly on the Xenos GPU and the Dear ImGui Xbox 360 backend.
It is separate from the existing RetroArch V2 package.

Build dependencies:
- xsdk, built with its PowerPC toolchain in Linux / WSL 2;
- imgui-xenon, branch xenon;
- Python 3 + Pillow for preparing the user's background;
- the user's approved DXT1 background at assets/background/menu_background.dds beside the XEX.

Prepare the supplied clean space panorama with:

    python tools/prepare_background.py input.png assets/background/menu_background.dds \\
      --width 1280 --height 720 --preview assets/background/menu_background_1280x720.png

The DDS writer emits opaque DXT1/BC1 at 1280x720. The 720p background path is loaded by the XEX. The host-side encoder/header tests do not replace a real Xenos texture test.

Build from the repository root in Linux:

    git clone https://github.com/xenosworks/xsdk.git ~/xsdk
    git clone --depth 1 --branch xenon https://github.com/xenosworks/imgui-xenon.git ~/imgui-xenon
    cd ~/xsdk && make -j"$(nproc)"
    cd <repo-root>
    cmake -S xbox360 -B build/genesis-pro-xbox360 -G Ninja \
      -DCMAKE_TOOLCHAIN_FILE="$HOME/xsdk/cmake/xsdk.cmake" \
      -DXSDK_TOOLCHAIN="$HOME/xsdk-gcc" \
      -DGENESIS_PRO_IMGUI_DIR="$HOME/imgui-xenon"
    cmake --build build/genesis-pro-xbox360

Runtime scans game:/roms recursively. Supported file extensions are .md, .gen, .smd, .sms, .gg, .sg and generic .bin (shown with unknown system until inspected). ZIP, CUE, Mega CD and 32X are not enabled. Optional cover art is loaded from game:/covers/<CRC32>.dds (uppercase eight-digit CRC32, DXT1/BC1, e.g. 320x224); missing covers leave a labelled placeholder. Use the same background tool with a 320x224 output to prepare a cover. The ROM scanner never invents title, region or revision metadata.

The menu is a real XEX frontend layer, with an animated cyan selection frame, gold pointer, per-system tags, metadata card, glass panels and controller hints. The clean space background is an external DXT1 DDS asset. Cyrillic font coverage still needs a licensed font asset to be supplied and verified. This target does not yet link Genesis Plus GX. Launch requests therefore report that the core is unavailable; save states, SRAM, video/audio settings application and the game overlay are placeholders awaiting core integration.

## Xenos shader sources

The Xbox target has its own shader build; it does not consume desktop Vulkan SPIR-V files at runtime.

- shaders/fullscreen.vert — full-screen triangle.
- shaders/crt_royale_single.frag — curvature, scanlines, aperture grille and bloom.
- shaders/bilinear_pre.frag — five-tap softening pass.
- shaders/mbezel_pre.frag and shaders/mbezel_final.frag — two-pass Mega Bezel-style prefilter, glow, mask, reflection and vignette.

CMake calls xsdk_add_shaders(). XSDK runs GLSL through glslang to SPIR-V, then xost compiles that SPIR-V to Xenos GPU microcode and emits genesis_pro_shaders.h. The console does not load .spv files directly.

Current limitation: the sources are now part of the XEX shader build. Runtime render-pass binding and menu/game setting application are still pending Genesis Plus GX video-frame integration and Xenos performance checks. Do not mark CRT-Royale or Mega Bezel as active until the corresponding shader passes are bound and tested on a real console.