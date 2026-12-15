#!/usr/bin/env python3
"""Patch the pinned Genesis Plus GX source for a standalone Xenon static core.

The upstream Makefile omits libretro-common frontend IO when STATIC_LINKING=1.
GENESIS PRO is itself the frontend, so the official helper sources are compiled
into the archive. The Xenon libretro target defines __LIBXENON__; memmap.h is
taught to use its no-mman path for that target instead of including sys/mman.h.
"""
from __future__ import annotations

import argparse
from pathlib import Path

START = "ifneq ($(STATIC_LINKING), 1)\n"
END = "\nendif\n\nSOURCES_C +="
MARKER = "# GENESIS_PRO_STATIC_IO_PATCH: include libretro-common helpers in standalone Xenon archive"
MEMMAP_MARKER = "/* GENESIS_PRO_XENON_NO_MMAN: XSDK has no sys/mman.h */"
MEMMAP_OLD = (
    "#if defined(PSP) || defined(GEKKO) || defined(VITA) || defined(_XBOX) "
    "|| defined(_3DS) || defined(WIIU) || defined(SWITCH)"
)
MEMMAP_NEW = (
    "#if defined(PSP) || defined(GEKKO) || defined(VITA) || defined(_XBOX) "
    "|| defined(_3DS) || defined(WIIU) || defined(SWITCH) || defined(__LIBXENON__)"
)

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


def patch_memmap(text: str) -> str:
    """Select upstream's no-mmap path for XSDK/Xenon."""
    if MEMMAP_MARKER in text:
        if "__LIBXENON__" not in text or "sys/mman.h" not in text:
            raise ValueError("Xenon memmap marker exists but condition is invalid")
        return text

    if text.count(MEMMAP_OLD) != 1:
        raise ValueError("expected exactly one upstream memmap no-mman condition")
    patched = text.replace(MEMMAP_OLD, MEMMAP_NEW, 1)
    patched = patched.replace(MEMMAP_NEW, MEMMAP_NEW + "\n" + MEMMAP_MARKER, 1)
    return patched


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("core_dir", type=Path)
    args = parser.parse_args()

    makefile = args.core_dir / "libretro" / "Makefile.common"
    memmap = args.core_dir / "libretro" / "libretro-common" / "include" / "memmap.h"
    for path in (makefile, memmap):
        if not path.is_file():
            raise SystemExit(f"upstream source file not found: {path}")

    original_make = makefile.read_text(encoding="utf-8")
    patched_make = patch_makefile(original_make)
    if patched_make != original_make:
        makefile.write_text(patched_make, encoding="utf-8", newline="\n")
        print("Patched Makefile.common: standalone static IO enabled")

    original_memmap = memmap.read_text(encoding="utf-8")
    patched_memmap = patch_memmap(original_memmap)
    if patched_memmap != original_memmap:
        memmap.write_text(patched_memmap, encoding="utf-8", newline="\n")
        print("Patched memmap.h: XSDK/Xenon no-mmap path enabled")

    print("Genesis Plus GX Xenon source preparation complete")


if __name__ == "__main__":
    main()
