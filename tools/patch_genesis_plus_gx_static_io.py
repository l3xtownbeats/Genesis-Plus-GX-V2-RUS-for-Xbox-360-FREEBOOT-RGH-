#!/usr/bin/env python3
"""Enable the upstream libretro-common IO layer in the static Xenon archive.

The upstream Makefile deliberately omits these sources for STATIC_LINKING=1,
because normal libretro frontends provide VFS/filestream helpers themselves.
GENESIS PRO is a standalone XEX, so these official sources must be compiled
into the static core archive rather than replacing the symbols with stubs.
"""
from __future__ import annotations

import argparse
from pathlib import Path

START = "ifneq ($(STATIC_LINKING), 1)\n"
END = "\nendif\n\nSOURCES_C +="
MARKER = "# GENESIS_PRO_STATIC_IO_PATCH: include libretro-common helpers in standalone Xenon archive"

REQUIRED = (
    "streams/file_stream.c",
    "streams/file_stream_transforms.c",
    "compat/compat_strl.c",
    "compat/compat_posix_string.c",
    "file/file_path.c",
    "vfs/vfs_implementation.c",
    "lists/string_list.c",
)


def _verify_sources(text: str) -> None:
    missing = [item for item in REQUIRED if item not in text]
    if missing:
        raise ValueError("required libretro-common sources are absent: " + ", ".join(missing))


def patch_makefile(text: str) -> str:
    """Remove only the outer STATIC_LINKING guard, preserving nested guards."""
    if MARKER in text:
        if START in text:
            raise ValueError("static IO patch marker exists but upstream guard remains")
        _verify_sources(text)
        return text

    if text.count(START) != 1:
        raise ValueError("expected exactly one upstream STATIC_LINKING source guard")

    start = text.index(START)
    end = text.find(END, start)
    if end < 0:
        raise ValueError("could not find the outer STATIC_LINKING guard terminator")

    inner = text[start + len(START):end]
    patched = text[:start] + MARKER + "\n" + inner + text[end + len("\nendif"):]
    if START in patched:
        raise ValueError("STATIC_LINKING guard was not fully removed")
    _verify_sources(patched)
    return patched


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("core_dir", type=Path)
    args = parser.parse_args()
    makefile = args.core_dir / "libretro" / "Makefile.common"
    if not makefile.is_file():
        raise SystemExit(f"upstream Makefile.common not found: {makefile}")
    original = makefile.read_text(encoding="utf-8")
    patched = patch_makefile(original)
    if patched != original:
        makefile.write_text(patched, encoding="utf-8", newline="\n")
        print("Patched Genesis Plus GX Makefile.common: standalone static IO enabled")
    else:
        print("Genesis Plus GX static IO patch already applied")


if __name__ == "__main__":
    main()
