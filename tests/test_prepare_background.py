import struct
import sys
import tempfile
import unittest
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from prepare_background import encode_bc1_block, prepare_background  # noqa: E402


class PrepareBackgroundTests(unittest.TestCase):
    def test_bc1_block_has_exactly_eight_bytes(self):
        pixels = [(i * 11, i * 7, 255 - i * 9) for i in range(16)]
        self.assertEqual(len(encode_bc1_block(pixels)), 8)

    def test_prepare_background_writes_valid_dxt1_dds(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            source = root / "source.png"
            target = root / "assets" / "menu_background.dds"
            preview = root / "preview.png"
            Image.new("RGB", (17, 11), (20, 80, 160)).save(source)

            width, height, file_size = prepare_background(
                source, target, 16, 8, preview
            )
            data = target.read_bytes()

            self.assertEqual((width, height), (16, 8))
            self.assertEqual(data[:4], b"DDS ")
            self.assertEqual(struct.unpack_from("<I", data, 4)[0], 124)
            self.assertEqual(struct.unpack_from("<I", data, 12)[0], 8)
            self.assertEqual(struct.unpack_from("<I", data, 16)[0], 16)
            self.assertEqual(data[84:88], b"DXT1")
            self.assertEqual(len(data), 128 + ((16 + 3) // 4) * ((8 + 3) // 4) * 8)
            self.assertEqual(file_size, len(data))
            with Image.open(preview) as preview_image:
                self.assertEqual(preview_image.size, (16, 8))

    def test_rejects_invalid_dimensions(self):
        with tempfile.TemporaryDirectory() as temp:
            source = Path(temp) / "source.png"
            target = Path(temp) / "target.dds"
            Image.new("RGB", (4, 4)).save(source)
            with self.assertRaises(ValueError):
                prepare_background(source, target, 0, 720)


if __name__ == "__main__":
    unittest.main()
