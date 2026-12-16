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


## 16 December 2026 — XEX build with background assets

GitHub Actions run 49681258375 (#40): **SUCCESS**.

- XSDK runtime and shader compiler: PASS.
- Static Genesis Plus GX Xenon core: PASS.
- UI asset generation: PASS.
- Cosmic/Earth/console/controller background generation: PASS.
- XEX link and package: PASS.
- Runtime asset verification (DDS + PNG beside XEX): PASS.
- Artifact upload: PASS.

Artifact integrity: ZIP SHA-256 `edb3b7b8942840588dc191dede33dda49dfa9ee05d472a6d34dec1f0ec2273fc`; 848 entries; ZIP testzip PASS.
XEX size: 7,860,224 bytes. XEX SHA-256: `89f8cfae7c9b14a92f4236d7b99ccb7a5935be1aba1a8b2c5162a643beba1265`.
DDS: 1280x720 DXT1/BC1, 460,928 bytes; FourCC and payload size PASS.

Latest artwork refinement adds a four-arm spiral galaxy. On head `48ab2de2d4f0a21d75f91769d6ffeca487f4ffd2`, host run 49681824005 (#41) and menu run 49681824036 (#26) are **SUCCESS**. XEX run 49681823997 (#42) is the corresponding package verification run and must finish successfully before it supersedes run #40.

Hardware Xbox 360 FREEBOOT/RGH acceptance is still required. CI success does not claim that the Xenos renderer has been visually accepted.
