# Xbox 360 XEX target

This target uses xsdk directly on the Xenos GPU and the Dear ImGui Xbox 360 backend.
It is separate from the existing RetroArch V2 package.

Build dependencies:
- xsdk, built with its PowerPC toolchain in Linux / WSL 2;
- imgui-xenon, branch xenon;
- the user's approved DXT1 background at assets/background/menu_background.dds beside the XEX.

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

Runtime scans game:/roms recursively. Supported file extensions are .md, .gen, .smd, .sms, .gg, .sg and generic .bin (shown with unknown system until inspected). ZIP, CUE, Mega CD and 32X are not enabled. Optional cover art is loaded from game:/covers/<CRC32>.dds (uppercase eight-digit CRC32, DXT1/BC1); missing covers leave a labelled placeholder. The ROM scanner never invents title, region or revision metadata.

The menu is a real XEX frontend layer, with an animated cyan selection frame, gold pointer, per-system tags, metadata card, glass panels and controller hints. The clean space background is an external DXT1 DDS asset. Cyrillic font coverage still needs a licensed font asset to be supplied and verified. This target does not yet link Genesis Plus GX. Launch requests therefore report that the core is unavailable; save states, SRAM, video/audio settings application and the game overlay are placeholders awaiting core integration.
