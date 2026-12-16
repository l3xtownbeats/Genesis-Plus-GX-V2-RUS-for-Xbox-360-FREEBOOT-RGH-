import tempfile
import unittest
from pathlib import Path

from tools.patch_imgui_xsdk_sampler import patch


class ImGuiXsdkSamplerPatchTests(unittest.TestCase):
    def make_tree(self, root: Path) -> None:
        backend = root / "backends"
        backend.mkdir()
        (backend / "imgui_impl_xsdk.cpp").write_text(
            "static ImGui_ImplXsdk_Data* ImGui_ImplXsdk_GetBackendData() { return nullptr; }\n"
            "static bool ImGui_ImplXsdk_Wait(uint32_t fence) { return true; }\n",
            encoding="utf-8",
        )
        (backend / "imgui_impl_xsdk.h").write_text(
            "IMGUI_IMPL_API void     ImGui_ImplXsdk_RenderDrawData(ImDrawData* draw_data);\n",
            encoding="utf-8",
        )

    def test_patch_exposes_two_callbacks_and_is_idempotent(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            self.make_tree(root)
            self.assertTrue(patch(root))
            self.assertFalse(patch(root))
            source = (root / "backends" / "imgui_impl_xsdk.cpp").read_text(encoding="utf-8")
            header = (root / "backends" / "imgui_impl_xsdk.h").read_text(encoding="utf-8")
            self.assertIn("bd->Sampler = &bd->SamplerNearest", source)
            self.assertIn("bd->Sampler = &bd->SamplerLinear", source)
            self.assertIn("ImGui_ImplXsdk_SetSamplerNearestCallback", header)
            self.assertIn("ImGui_ImplXsdk_SetSamplerLinearCallback", header)

    def test_missing_backend_point_is_rejected(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            self.make_tree(root)
            source_path = root / "backends" / "imgui_impl_xsdk.cpp"
            source_path.write_text("void other_callback(void) {}\n", encoding="utf-8")
            with self.assertRaises(RuntimeError):
                patch(root)


if __name__ == "__main__":
    unittest.main()
