#!/usr/bin/env python3
"""Make XSDK's timezone query safe when XAM does not export the API.

XAM exports GetTimeZoneInformation at ordinal 0x43F on Xbox 360. Xenia
currently has no implementation for that export. Resolve it dynamically:
real hardware keeps the normal timezone, while a missing Xenia export takes
XSDK's existing UTC fallback instead of causing an unresolved import at CRT
startup, before main().
"""
from __future__ import annotations

import argparse
from pathlib import Path
import sys

MARKER = "GENESIS_PRO_XENIA_TIMEZONE_COMPAT"
INSERT_POINT = "void xsdk_system_set_time_zone(void)\n{"
DIRECT_CALL = "\tconst uint32_t id = GetTimeZoneInformation(&zone);"
DYNAMIC_CALL = "\tconst uint32_t id = xsdk_get_time_zone_information(&zone);"

HELPER = """/* GENESIS_PRO_XENIA_TIMEZONE_COMPAT: resolve XAM ordinal 0x43F at runtime. */
enum { XAM_GET_TIME_ZONE_INFORMATION = 0x43F };
typedef uint32_t (*XsdkGetTimeZoneInformationFn)(TIME_ZONE_INFORMATION *zone);

static uint32_t xsdk_get_time_zone_information(TIME_ZONE_INFORMATION *zone)
{
\tHANDLE xam = 0;
\tvoid *address = NULL;
\tif (XexGetModuleHandle("xam.xex", &xam) != 0 || xam == 0)
\t\treturn TIME_ZONE_ID_INVALID;
\tif (XexGetProcedureAddress(xam, XAM_GET_TIME_ZONE_INFORMATION, &address) != STATUS_SUCCESS ||
\t\taddress == NULL)
\t\treturn TIME_ZONE_ID_INVALID;
\treturn ((XsdkGetTimeZoneInformationFn)address)(zone);
}

"""


def patch_text(source: str) -> str:
    """Replace the direct XAM import with a checked runtime export lookup."""
    if MARKER in source:
        if DYNAMIC_CALL not in source or DIRECT_CALL in source:
            raise RuntimeError("timezone patch marker exists but XSDK source is inconsistent")
        return source

    if source.count(DIRECT_CALL) != 1:
        raise RuntimeError("expected exactly one direct GetTimeZoneInformation call")
    if source.count(INSERT_POINT) != 1:
        raise RuntimeError("could not identify xsdk_system_set_time_zone()")

    patched = source.replace(INSERT_POINT, HELPER + INSERT_POINT, 1)
    patched = patched.replace(DIRECT_CALL, DYNAMIC_CALL, 1)
    old_log = "time zone: GetTimeZoneInformation failed; UTC kept"
    new_log = "time zone: GetTimeZoneInformation unavailable or failed; UTC kept"
    if patched.count(old_log) != 1:
        raise RuntimeError("could not identify the existing UTC fallback diagnostic")
    return patched.replace(old_log, new_log, 1)


def patch_file(xsdk_root: Path) -> bool:
    source_path = xsdk_root / "src" / "system.c"
    if not source_path.is_file():
        raise FileNotFoundError(f"XSDK source file not found: {source_path}")

    original = source_path.read_text(encoding="utf-8")
    updated = patch_text(original)
    if updated == original:
        return False

    temporary = source_path.with_suffix(".c.xenia-timezone.tmp")
    temporary.write_text(updated, encoding="utf-8", newline="\n")
    temporary.replace(source_path)
    return True


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("xsdk_root", type=Path, help="checked-out XSDK repository")
    args = parser.parse_args()
    try:
        changed = patch_file(args.xsdk_root)
    except (OSError, RuntimeError) as error:
        print(f"XSDK timezone patch failed: {error}", file=sys.stderr)
        return 1

    print("XSDK timezone patch applied." if changed else "XSDK timezone patch already present.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
