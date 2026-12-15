import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
GENERATOR = ROOT / "tools" / "generate_ui_assets.py"


class UiAssetGenerationTests(unittest.TestCase):
    def test_generates_complete_rgba_asset_set(self):
        with tempfile.TemporaryDirectory() as tmp:
            output = Path(tmp) / "ui"
            result = subprocess.run(
                [sys.executable, str(GENERATOR), "--output", str(output)],
                check=True, capture_output=True, text=True)
            self.assertIn("Generated 36 transparent PNG assets", result.stdout)

            manifest = json.loads((output / "manifest.json").read_text("utf-8"))
            self.assertEqual(len(manifest), 36)
            self.assertTrue((output / "README.md").is_file())

            paths = {item["path"] for item in manifest}
            self.assertIn("panels/glass_panel_9slice.png", paths)
            self.assertIn("panels/selection_active_row.png", paths)
            self.assertIn("controls/button_A.png", paths)
            self.assertIn("controls/key_l3.png", paths)
            self.assertIn("icons/controller.png", paths)
            self.assertIn("indicators/status_ready.png", paths)

            for item in manifest:
                image_path = output / item["path"]
                self.assertTrue(image_path.is_file())
                with Image.open(image_path) as image:
                    self.assertEqual(image.mode, "RGBA", item["path"])
                    self.assertEqual(list(image.size), item["size"])
                    image.verify()


if __name__ == "__main__":
    unittest.main()
