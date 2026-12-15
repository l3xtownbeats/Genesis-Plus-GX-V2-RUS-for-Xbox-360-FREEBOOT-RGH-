#!/usr/bin/env python3
"""Prepare a 16:9 Xbox 360 Xenos background as a DXT1/BC1 DDS texture.

Usage:
  python tools/prepare_background.py input.png output.dds --width 1280 --height 720

This small opaque BC1 encoder is intended for menu backgrounds. It emits
four-colour BC1 blocks (no 1-bit alpha) in a legacy DDS container. The result
must still be checked on real Xenos hardware before release.
"""
from __future__ import annotations

import argparse
import struct
from pathlib import Path
from typing import Sequence

from PIL import Image, ImageOps

DDS_MAGIC = 0x20534444
DDS_HEADER_SIZE = 124
DDSD_CAPS = 0x1
DDSD_HEIGHT = 0x2
DDSD_WIDTH = 0x4
DDSD_PIXELFORMAT = 0x1000
DDSD_LINEARSIZE = 0x80000
DDPF_FOURCC = 0x4
DDSCAPS_TEXTURE = 0x1000
FOURCC_DXT1 = 0x31545844

RGB = tuple[int, int, int]


def rgb_to_565(color: RGB) -> int:
    r, g, b = color
    return ((r * 31 + 127) // 255 << 11) | ((g * 63 + 127) // 255 << 5) | ((b * 31 + 127) // 255)


def rgb_from_565(value: int) -> RGB:
    r5 = (value >> 11) & 31
    g6 = (value >> 5) & 63
    b5 = value & 31
    return ((r5 << 3) | (r5 >> 2), (g6 << 2) | (g6 >> 4), (b5 << 3) | (b5 >> 2))


def squared_distance(a: RGB, b: RGB) -> int:
    dr, dg, db = a[0] - b[0], a[1] - b[1], a[2] - b[2]
    return dr * dr + dg * dg + db * db


def encode_bc1_block(pixels: Sequence[RGB]) -> bytes:
    if len(pixels) != 16:
        raise ValueError("a BC1 block must contain exactly 16 RGB pixels")

    # Principal-axis approximation: choose the channel with the widest range.
    mean = tuple(sum(p[c] for p in pixels) / 16.0 for c in range(3))
    variances = tuple(sum((p[c] - mean[c]) ** 2 for p in pixels) for c in range(3))
    channel = max(range(3), key=lambda c: variances[c])
    ordered = sorted(pixels, key=lambda p: (p[channel], p[0] + p[1] + p[2]))
    c0 = rgb_to_565(ordered[-1])
    c1 = rgb_to_565(ordered[0])

    # Opaque BC1 mode requires endpoint0 > endpoint1.
    if c0 < c1:
        c0, c1 = c1, c0
    elif c0 == c1:
        if c0 < 0xFFFF:
            c0 += 1
        else:
            c1 -= 1

    p0, p1 = rgb_from_565(c0), rgb_from_565(c1)
    palette = (
        p0,
        p1,
        ((2 * p0[0] + p1[0]) // 3, (2 * p0[1] + p1[1]) // 3, (2 * p0[2] + p1[2]) // 3),
        ((p0[0] + 2 * p1[0]) // 3, (p0[1] + 2 * p1[1]) // 3, (p0[2] + 2 * p1[2]) // 3),
    )

    indices = 0
    for i, pixel in enumerate(pixels):
        best = min(range(4), key=lambda j: squared_distance(pixel, palette[j]))
        indices |= best << (2 * i)
    return struct.pack("<HHI", c0, c1, indices)


def encode_dxt1(image: Image.Image) -> bytes:
    rgb = image.convert("RGB")
    width, height = rgb.size
    pixels = rgb.load()
    blocks = bytearray()

    for by in range(0, height, 4):
        for bx in range(0, width, 4):
            block = []
            for dy in range(4):
                y = min(by + dy, height - 1)
                for dx in range(4):
                    x = min(bx + dx, width - 1)
                    p = pixels[x, y]
                    block.append((int(p[0]), int(p[1]), int(p[2])))
            blocks.extend(encode_bc1_block(block))
    return bytes(blocks)


def make_dds_header(width: int, height: int, payload_bytes: int) -> bytes:
    flags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH | DDSD_PIXELFORMAT | DDSD_LINEARSIZE
    header = struct.pack(
        "<8I",
        DDS_MAGIC, DDS_HEADER_SIZE, flags, height, width,
        payload_bytes, 0, 0,
    )
    header += struct.pack("<11I", *([0] * 11))
    header += struct.pack("<8I", 32, DDPF_FOURCC, FOURCC_DXT1, 0, 0, 0, 0, 0)
    header += struct.pack("<5I", DDSCAPS_TEXTURE, 0, 0, 0, 0)
    if len(header) != 128:
        raise AssertionError(f"DDS header is {len(header)} bytes, expected 128")
    return header


def prepare_background(source: Path, target: Path, width: int, height: int,
                       preview_path: Path | None = None) -> tuple[int, int, int]:
    if width <= 0 or height <= 0:
        raise ValueError("target dimensions must be positive")
    if width > 4096 or height > 4096:
        raise ValueError("target dimensions exceed the GENESIS PRO safety limit")

    with Image.open(source) as raw:
        image = ImageOps.fit(
            raw.convert("RGB"), (width, height),
            method=Image.Resampling.LANCZOS, centering=(0.5, 0.5),
        )

    payload = encode_dxt1(image)
    expected = ((width + 3) // 4) * ((height + 3) // 4) * 8
    if len(payload) != expected:
        raise AssertionError(f"BC1 payload is {len(payload)} bytes, expected {expected}")

    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_bytes(make_dds_header(width, height, len(payload)) + payload)
    if preview_path is not None:
        preview_path.parent.mkdir(parents=True, exist_ok=True)
        image.save(preview_path, format="PNG", optimize=True)
    return width, height, len(payload) + 128


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--width", type=int, default=1280)
    parser.add_argument("--height", type=int, default=720)
    parser.add_argument("--preview", type=Path, default=None,
                        help="optional resized PNG preview")
    args = parser.parse_args()

    width, height, size = prepare_background(
        args.input, args.output, args.width, args.height, args.preview
    )
    print(f"PASS: {args.output} ({width}x{height}, DXT1/BC1, {size} bytes)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
