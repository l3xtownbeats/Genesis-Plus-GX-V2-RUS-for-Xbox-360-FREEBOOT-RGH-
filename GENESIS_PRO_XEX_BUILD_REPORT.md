# GENESIS PRO XEX build — current status

The first XEX workflow attempt failed immediately because the checked-out xsdk toolchain build script did not have its executable bit set. The workflow was corrected to invoke the script through bash.

The build workflow was then strengthened to:
- clone xsdk with recursive submodules;
- install glslang-tools for GLSL-to-SPIR-V conversion;
- run xost during CMake shader generation;
- serialize subsequent XEX builds to avoid concurrent PowerPC toolchain compilation.

**Current result: PENDING.** The PowerPC XSDK toolchain / XEX build workflows are active or queued. No successful genesis_pro.xex artifact has yet been confirmed. Do not deploy any XEX until a successful artifact is present and tested.

The previous Permission denied result is historical and has been corrected in the workflow.
