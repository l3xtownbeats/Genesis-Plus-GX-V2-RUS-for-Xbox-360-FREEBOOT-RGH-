#!/usr/bin/env python3
"""Regression tests for read-only XSDK GPU diagnostics."""
from __future__ import annotations

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from patch_xsdk_gpu_diagnostics import MARKER, patch_text  # noqa: E402

FIXTURE = """#include <stdint.h>
static bool direct;
NTSTATUS xsdk_gpu_open(void)
{
    const uint32_t engines = VdInitializeEngines(ENGINES_FLAGS, (void *)engines_shut_down, NULL, NULL, NULL);
    if (!engines) {
        return STATUS_UNSUCCESSFUL;
    }
    VdInitializeRingBuffer(MmGetPhysicalAddress((const void *)ring), RING_SIZE_LOG2);
    VdEnableRingBufferRPtrWriteBack(writeback_physical + RPTR_OFFSET, RPTR_BLOCK_SIZE_LOG2);
    VdSetSystemCommandBufferGpuIdentifierAddress(&writeback[SYSTEM_FENCE_OFFSET / 4]);

    // Without libxenon's set-up, only every third resolve writes (docs/HARDWARE.md).
    direct = true;
    xsdk_gpu_set_up();
    const NTSTATUS status = xsdk_gpu_wait(xsdk_gpu_fence(), SET_UP_TIMEOUT_MS);
    direct = false;
    return status;
}
"""


class XsdkGpuDiagnosticsTests(unittest.TestCase):
    def test_instruments_ring_and_fence_without_changing_wait_policy(self) -> None:
        patched = patch_text(FIXTURE)
        self.assertIn(MARKER, patched)
        for stage in ("engines", "ring-init", "rptr-writeback", "system-fence-address",
                      "setup-before", "setup-written", "setup-fence", "setup-wait"):
            self.assertIn(f'genesis_pro_gpu_diagnostic("{stage}"', patched)
        self.assertIn("xsdk_gpu_wait(setup_fence, SET_UP_TIMEOUT_MS)", patched)
        self.assertIn("const uint32_t setup_fence = xsdk_gpu_fence();", patched)
        self.assertIn("gpu_registers[0x01C4]", patched)
        self.assertIn("gpu_registers[0x01C5]", patched)
        self.assertIn("writeback[FENCE_OFFSET / 4]", patched)

    def test_is_idempotent(self) -> None:
        patched = patch_text(FIXTURE)
        self.assertEqual(patch_text(patched), patched)

    def test_rejects_unexpected_xsdk_source_layout(self) -> None:
        with self.assertRaises(RuntimeError):
            patch_text(FIXTURE.replace("VdInitializeRingBuffer(", "/* upstream changed */ VdInitializeRingBuffer("))


if __name__ == "__main__":
    unittest.main(verbosity=2)
