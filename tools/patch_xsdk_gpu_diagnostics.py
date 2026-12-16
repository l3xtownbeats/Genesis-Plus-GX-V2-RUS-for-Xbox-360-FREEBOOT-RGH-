#!/usr/bin/env python3
"""Add read-only Xenos ring/fence diagnostics to the pinned XSDK for Xenia runs."""
from __future__ import annotations

import argparse
from pathlib import Path
import sys

MARKER = "GENESIS_PRO_XENIA_GPU_DIAGNOSTICS"
INSERT_POINT = "NTSTATUS xsdk_gpu_open(void)\n{"
ENGINES = "const uint32_t engines = VdInitializeEngines(ENGINES_FLAGS, (void *)engines_shut_down, NULL, NULL, NULL);"
RING_INIT = "VdInitializeRingBuffer(MmGetPhysicalAddress((const void *)ring), RING_SIZE_LOG2);"
RPTR_INIT = "VdEnableRingBufferRPtrWriteBack(writeback_physical + RPTR_OFFSET, RPTR_BLOCK_SIZE_LOG2);"
SYSTEM_FENCE = "VdSetSystemCommandBufferGpuIdentifierAddress(&writeback[SYSTEM_FENCE_OFFSET / 4]);"
SETUP_COMMENT = "// Without libxenon's set-up, only every third resolve writes (docs/HARDWARE.md)."
SETUP_CALL = "\txsdk_gpu_set_up();"
FENCE_WAIT = "\tconst NTSTATUS status = xsdk_gpu_wait(xsdk_gpu_fence(), SET_UP_TIMEOUT_MS);"

HELPER = """/* GENESIS_PRO_XENIA_GPU_DIAGNOSTICS: read-only ring/fence snapshots. */
static void genesis_pro_gpu_diagnostic(const char *stage, uint32_t target_fence, NTSTATUS status)
{
\txsdk_log_write(
\t\t"gpu:diag %s status=%08X ring=%08X widx=%u cp=%08X/%08X/%08X/%08X wb=%08X/%08X target=%08X debug=%08X busy=%08X",
\t\tstage, (unsigned)status,
\t\t(unsigned)MmGetPhysicalAddress((const void *)ring), (unsigned)write_index,
\t\t(unsigned)gpu_registers[0x01C0], (unsigned)gpu_registers[0x01C1],
\t\t(unsigned)gpu_registers[0x01C4], (unsigned)gpu_registers[0x01C5],
\t\t(unsigned)writeback[RPTR_OFFSET / 4], (unsigned)writeback[FENCE_OFFSET / 4],
\t\t(unsigned)target_fence, (unsigned)gpu_registers[0x07D8],
\t\t(unsigned)gpu_registers[0x1740]);
}

"""

def patch_text(source: str) -> str:
    """Instrument GPU-open milestones without changing command submission or waits."""
    if MARKER in source:
        if "genesis_pro_gpu_diagnostic(\"setup-fence\"" not in source:
            raise RuntimeError("GPU diagnostic marker exists but XSDK source is inconsistent")
        return source

    anchors = {
        INSERT_POINT: 1,
        ENGINES: 1,
        RING_INIT: 1,
        RPTR_INIT: 1,
        SYSTEM_FENCE: 1,
        SETUP_COMMENT: 1,
        SETUP_CALL: 1,
        FENCE_WAIT: 1,
    }
    for anchor, expected in anchors.items():
        actual = source.count(anchor)
        if actual != expected:
            raise RuntimeError(f"expected {expected} occurrence(s) of GPU setup anchor, got {actual}: {anchor!r}")

    updated = source.replace(INSERT_POINT, HELPER + INSERT_POINT, 1)
    updated = updated.replace(ENGINES, ENGINES + '\n\tgenesis_pro_gpu_diagnostic("engines", 0, STATUS_SUCCESS);', 1)
    updated = updated.replace(RING_INIT, RING_INIT + '\n\tgenesis_pro_gpu_diagnostic("ring-init", 0, STATUS_SUCCESS);', 1)
    updated = updated.replace(RPTR_INIT, RPTR_INIT + '\n\tgenesis_pro_gpu_diagnostic("rptr-writeback", 0, STATUS_SUCCESS);', 1)
    updated = updated.replace(SYSTEM_FENCE, SYSTEM_FENCE + '\n\tgenesis_pro_gpu_diagnostic("system-fence-address", 0, STATUS_SUCCESS);', 1)
    updated = updated.replace(SETUP_COMMENT, 'genesis_pro_gpu_diagnostic("setup-before", 0, STATUS_SUCCESS);\n\t' + SETUP_COMMENT, 1)
    updated = updated.replace(SETUP_CALL, SETUP_CALL + '\n\tgenesis_pro_gpu_diagnostic("setup-written", 0, STATUS_SUCCESS);', 1)
    updated = updated.replace(
        FENCE_WAIT,
        '\tconst uint32_t setup_fence = xsdk_gpu_fence();\n'
        '\tgenesis_pro_gpu_diagnostic("setup-fence", setup_fence, STATUS_SUCCESS);\n'
        '\tconst NTSTATUS status = xsdk_gpu_wait(setup_fence, SET_UP_TIMEOUT_MS);\n'
        '\tgenesis_pro_gpu_diagnostic("setup-wait", setup_fence, status);',
        1,
    )
    return updated


def patch_file(xsdk_root: Path) -> bool:
    source_path = xsdk_root / "src" / "gpu.c"
    if not source_path.is_file():
        raise FileNotFoundError(f"XSDK source file not found: {source_path}")
    original = source_path.read_text(encoding="utf-8")
    updated = patch_text(original)
    if updated == original:
        return False
    temporary = source_path.with_suffix(".c.xenia-gpu-diag.tmp")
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
        print(f"XSDK GPU diagnostic patch failed: {error}", file=sys.stderr)
        return 1
    print("XSDK GPU diagnostics applied." if changed else "XSDK GPU diagnostics already present.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
