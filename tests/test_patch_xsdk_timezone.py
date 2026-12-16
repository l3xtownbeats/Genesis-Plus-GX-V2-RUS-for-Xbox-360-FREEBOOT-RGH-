#!/usr/bin/env python3
"""Regression tests for the XSDK/Xenia timezone compatibility patch."""
from __future__ import annotations

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from patch_xsdk_timezone import (  # noqa: E402
    DIRECT_CALL,
    DYNAMIC_CALL,
    MARKER,
    patch_text,
)

FIXTURE = """#include <stdint.h>
#include "xsdk/kernel.h"
#include "xsdk/log.h"

void xsdk_system_set_time_zone(void)
{
\tstatic TIME_ZONE_INFORMATION zone;
\tconst uint32_t id = GetTimeZoneInformation(&zone);
\tconst TIME_ZONE_INFORMATION *const info = &zone;
\tif (id == TIME_ZONE_ID_INVALID) {
\t\txsdk_log_write("time zone: GetTimeZoneInformation failed; UTC kept");
\t\treturn;
\t}
}
"""


class XsdkTimezonePatchTests(unittest.TestCase):
    def test_replaces_direct_import_with_runtime_xam_lookup(self) -> None:
        patched = patch_text(FIXTURE)
        self.assertIn(MARKER, patched)
        self.assertIn(DYNAMIC_CALL, patched)
        self.assertNotIn(DIRECT_CALL, patched)
        self.assertIn('XexGetModuleHandle("xam.xex", &xam)', patched)
        self.assertIn("XAM_GET_TIME_ZONE_INFORMATION = 0x43F", patched)
        self.assertIn(
            "XexGetProcedureAddress(xam, XAM_GET_TIME_ZONE_INFORMATION, &address)",
            patched,
        )
        self.assertIn("return TIME_ZONE_ID_INVALID;", patched)
        self.assertIn("unavailable or failed; UTC kept", patched)

    def test_is_idempotent(self) -> None:
        patched = patch_text(FIXTURE)
        self.assertEqual(patch_text(patched), patched)

    def test_rejects_unexpected_xsdk_source_layout(self) -> None:
        with self.assertRaises(RuntimeError):
            patch_text(FIXTURE.replace(DIRECT_CALL, "/* changed upstream */"))


if __name__ == "__main__":
    unittest.main(verbosity=2)
