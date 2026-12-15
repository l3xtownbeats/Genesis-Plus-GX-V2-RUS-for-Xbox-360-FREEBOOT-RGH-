#!/usr/bin/env python3
"""Expose XSDK ImGui's existing sampler states as portable draw callbacks."""
from __future__ import annotations

import argparse
from pathlib import Path

SOURCE_MARKER = "static bool ImGui_ImplXsdk_Wait(uint32_t fence)"
HEADER_MARKER = "IMGUI_IMPL_API void     ImGui_ImplXsdk_RenderDrawData(ImDrawData* draw_data);"

CALLBACKS = (
    "ImGui_ImplXsdk_SetSamplerNearestCallback",
    "ImGui_ImplXsdk_SetSamplerLinearCallback",
)

SOURCE_BLOCK = """
void ImGui_ImplXsdk_SetSamplerNearestCallback(const ImDrawList*, const ImDrawCmd*)
{
    ImGui_ImplXsdk_Data* bd = ImGui_ImplXsdk_GetBackendData();
    if (bd != nullptr) {
        bd->Sampler = &bd->SamplerNearest;
        bd->BoundTexture = nullptr;
    }
}

void ImGui_ImplXsdk_SetSamplerLinearCallback(const ImDrawList*, const ImDrawCmd*)
{
    ImGui_ImplXsdk_Data* bd = ImGui_ImplXsdk_GetBackendData();
    if (bd != nullptr) {
        bd->Sampler = &bd->SamplerLinear;
        bd->BoundTexture = nullptr;
    }
}

"""

HEADER_BLOCK = "\n".join(
    f"IMGUI_IMPL_API void {name}(const ImDrawList* draw_list, const ImDrawCmd* command);"
    for name in CALLBACKS
)


def patch(root: Path) -> bool:
    source_path = root / "backends" / "imgui_impl_xsdk.cpp"
    header_path = root / "backends" / "imgui_impl_xsdk.h"
    if not source_path.is_file() or not header_path.is_file():
        raise FileNotFoundError("imgui-xenon XSDK backend files were not found")

    source = source_path.read_text(encoding="utf-8")
    header = header_path.read_text(encoding="utf-8")
    changed = False

    missing_source = [name for name in CALLBACKS if name not in source]
    if missing_source:
        if SOURCE_MARKER not in source:
            raise RuntimeError("could not locate XSDK backend sampler implementation point")
        if len(missing_source) != len(CALLBACKS):
            raise RuntimeError("partial XSDK sampler callback patch detected")
        source = source.replace(SOURCE_MARKER, SOURCE_BLOCK + SOURCE_MARKER, 1)
        changed = True

    missing_header = [name for name in CALLBACKS if name not in header]
    if missing_header:
        if len(missing_header) != len(CALLBACKS) or HEADER_MARKER not in header:
            raise RuntimeError("partial or incompatible XSDK sampler header patch detected")
        header = header.replace(HEADER_MARKER, HEADER_MARKER + "\n" + HEADER_BLOCK, 1)
        changed = True

    if changed:
        source_path.write_text(source, encoding="utf-8", newline="\n")
        header_path.write_text(header, encoding="utf-8", newline="\n")
    return changed


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("imgui_xenon_root", type=Path)
    args = parser.parse_args()
    print("XSDK sampler callbacks patched" if patch(args.imgui_xenon_root)
          else "XSDK sampler callbacks already patched")


if __name__ == "__main__":
    main()
