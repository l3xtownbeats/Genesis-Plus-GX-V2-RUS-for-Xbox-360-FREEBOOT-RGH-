import struct
import sys
import tempfile
import unittest
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from generate_genesis_pro_background import generate, render_background  # noqa: E402


class GenesisProBackgroundTests(unittest.TestCase):
    def test_background_is_16_9_and_has_real_scene_variation(self):
        image = render_background(320, 180)
        self.assertEqual(image.size, (320, 180))
        samples = {
            image.getpixel((x, y))
            for x in range(0, 320, 8)
            for y in range(0, 180, 8)
        }
        self.assertGreater(len(samples), 80)
        self.assertNotEqual(image.getpixel((0, 0)), image.getpixel((160, 90)))

    def test_generator_writes_png_and_valid_dxt1_dds(self):
        with tempfile.TemporaryDirectory() as temporary:
            png_path, dds_path = generate(Path(temporary), 64, 36)
            self.assertTrue(png_path.is_file())
            self.assertTrue(dds_path.is_file())
            with Image.open(png_path) as preview:
                self.assertEqual(preview.size, (64, 36))

            data = dds_path.read_bytes()
            self.assertEqual(data[:4], b"DDS ")
            self.assertEqual(struct.unpack_from("<I", data, 4)[0], 124)
            self.assertEqual(struct.unpack_from("<I", data, 12)[0], 36)
            self.assertEqual(struct.unpack_from("<I", data, 16)[0], 64)
            self.assertEqual(data[84:88], b"DXT1")
            expected_size = 128 + (64 // 4) * (36 // 4) * 8
            self.assertEqual(len(data), expected_size)


if __name__ == "__main__":
    unittest.main()
