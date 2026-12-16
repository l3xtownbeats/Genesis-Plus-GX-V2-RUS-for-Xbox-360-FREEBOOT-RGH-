# GENESIS PRO host CI — current result

**Status: PASS**

Latest successful host verification: GitHub Actions run 49582964800.

Passed:
- library menu model C tests;
- renderer draw-contract C tests;
- ROM scanner and CRC32 cover-path tests;
- Python background converter tests (DXT1 header, FourCC, block payload size, preview dimensions and invalid-dimension handling).

Compiler flags for C: -std=c99 -Wall -Wextra -Werror -pedantic.

The earlier failed assertion report was resolved by correcting the test to assert that the newly selected item appears while the previous item remains visible in the list.

This is host-side verification only; it does not prove Xenos shader execution, XEX packaging or console compatibility.


## 16 December 2026 — generated GENESIS PRO background

Latest host verification: GitHub Actions run 49680959587 — **SUCCESS**.

Additional checks:
- generated 16:9 cosmic/Earth/console/controller artwork;
- preview PNG output;
- opaque DDS DXT1/BC1 header and payload size;
- background generator tests.

The associated XEX workflow run 49680959585 is in progress on the same PR head. Its result is not inferred from host test success. The workflow now generates the DDS before CMake packaging and asserts that both PNG and DDS are copied beside `genesis_pro.xex`.

Menu model run 49680959586 — **SUCCESS**.

Physical Xbox 360 acceptance remains open.
