#!/usr/bin/env python3
"""Generate transparent GENESIS PRO Xbox 360 menu PNG assets."""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter, ImageFont

SCALE = 3
CYAN = (62, 195, 255, 255)
CYAN_DIM = (48, 137, 205, 210)
WHITE = (236, 245, 255, 255)
GOLD = (255, 184, 34, 255)


def font(size: int):
    for path in (
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
        "/usr/share/fonts/truetype/liberation2/LiberationSans-Bold.ttf",
    ):
        try:
            return ImageFont.truetype(path, size * SCALE)
        except OSError:
            pass
    return ImageFont.load_default()


def canvas(width: int, height: int):
    image = Image.new("RGBA", (width * SCALE, height * SCALE), (0, 0, 0, 0))
    return image, ImageDraw.Draw(image)


def box(rect):
    return tuple(v * SCALE for v in rect)


def save_image(image: Image.Image, path: Path) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    image.resize((image.width // SCALE, image.height // SCALE),
                 Image.Resampling.LANCZOS).save(path, format="PNG", optimize=True)


def make_panel(width: int, height: int, radius: int, compact: bool = False):
    image, draw = canvas(width, height)
    rect = box((2, 2, width - 3, height - 3))
    mask = Image.new("L", image.size, 0)
    ImageDraw.Draw(mask).rounded_rectangle(rect, radius=radius * SCALE,
                                           outline=175, width=2 * SCALE)
    blur = mask.filter(ImageFilter.GaussianBlur(8 * SCALE))
    glow = Image.new("RGBA", image.size, (20, 166, 255, 0))
    glow.putalpha(blur.point(lambda p: int(p * (0.30 if compact else 0.48))))
    image = Image.alpha_composite(image, glow)
    draw = ImageDraw.Draw(image)
    draw.rounded_rectangle(rect, radius=radius * SCALE,
                           fill=(4, 15, 43, 175 if compact else 198),
                           outline=(57, 174, 242, 245), width=2 * SCALE)
    draw.line(box((18, 5, width - 18, 5)),
              fill=(145, 225, 255, 190), width=2 * SCALE)
    draw.rounded_rectangle(box((5, 5, width - 5, 26)),
                           radius=radius * SCALE // 2,
                           fill=(66, 156, 227, 24))
    return image


def make_selection_row():
    image, _ = canvas(1600, 180)
    rect = box((8, 12, 1592, 168))
    mask = Image.new("L", image.size, 0)
    ImageDraw.Draw(mask).rounded_rectangle(rect, radius=20 * SCALE,
                                           outline=210, width=5 * SCALE)
    blur = mask.filter(ImageFilter.GaussianBlur(12 * SCALE))
    glow = Image.new("RGBA", image.size, (0, 182, 255, 0))
    glow.putalpha(blur.point(lambda p: int(p * 0.8)))
    image = Image.alpha_composite(image, glow)
    draw = ImageDraw.Draw(image)
    draw.rounded_rectangle(rect, radius=20 * SCALE, fill=(3, 22, 58, 175),
                           outline=(64, 218, 255, 255), width=5 * SCALE)
    draw.polygon([box((38, 48)), box((38, 132)), box((112, 90))], fill=GOLD)
    return image


def make_tab(active: bool):
    image, draw = canvas(520, 148)
    rect = box((5, 8, 515, 140))
    if active:
        mask = Image.new("L", image.size, 0)
        ImageDraw.Draw(mask).rounded_rectangle(rect, radius=27 * SCALE,
                                                outline=220, width=5 * SCALE)
        blur = mask.filter(ImageFilter.GaussianBlur(13 * SCALE))
        glow = Image.new("RGBA", image.size, (0, 155, 255, 0))
        glow.putalpha(blur.point(lambda p: int(p * 0.9)))
        image = Image.alpha_composite(image, glow)
        draw = ImageDraw.Draw(image)
        draw.rounded_rectangle(rect, radius=27 * SCALE,
                               fill=(0, 116, 225, 240),
                               outline=(65, 205, 255, 255), width=5 * SCALE)
        draw.rounded_rectangle(box((15, 15, 505, 132)), radius=20 * SCALE,
                               outline=(180, 235, 255, 125), width=2 * SCALE)
    else:
        draw.rounded_rectangle(rect, radius=27 * SCALE,
                               fill=(5, 18, 48, 110),
                               outline=(67, 155, 221, 185), width=3 * SCALE)
    return image


def make_cover_frame():
    image, _ = canvas(1200, 650)
    rect = box((6, 6, 1194, 644))
    mask = Image.new("L", image.size, 0)
    ImageDraw.Draw(mask).rounded_rectangle(rect, radius=18 * SCALE,
                                           outline=200, width=5 * SCALE)
    blur = mask.filter(ImageFilter.GaussianBlur(9 * SCALE))
    glow = Image.new("RGBA", image.size, (0, 155, 255, 0))
    glow.putalpha(blur.point(lambda p: int(p * 0.5)))
    image = Image.alpha_composite(image, glow)
    draw = ImageDraw.Draw(image)
    draw.rounded_rectangle(rect, radius=18 * SCALE,
                           outline=(51, 175, 255, 240), width=4 * SCALE)
    draw.line(box((20, 10, 1180, 10)),
              fill=(155, 230, 255, 150), width=3 * SCALE)
    return image


def make_button(letter: str, color):
    image, _ = canvas(256, 256)
    rect = box((27, 27, 229, 229))
    mask = Image.new("L", image.size, 0)
    ImageDraw.Draw(mask).ellipse(rect, outline=220, width=7 * SCALE)
    blur = mask.filter(ImageFilter.GaussianBlur(14 * SCALE))
    glow = Image.new("RGBA", image.size, (*color, 0))
    glow.putalpha(blur.point(lambda p: int(p * 0.55)))
    image = Image.alpha_composite(image, glow)
    draw = ImageDraw.Draw(image)
    draw.ellipse(rect, fill=(*color, 255),
                 outline=(222, 242, 255, 255), width=5 * SCALE)
    draw.ellipse(box((40, 40, 216, 216)), outline=(255, 255, 255, 155),
                 width=2 * SCALE)
    draw.arc(box((50, 45, 206, 180)), 195, 345,
             fill=(255, 255, 255, 140), width=4 * SCALE)
    draw.text((128 * SCALE, 126 * SCALE), letter, font=font(112),
              fill=WHITE, anchor="mm", stroke_width=2 * SCALE,
              stroke_fill=(20, 45, 72, 220))
    return image


def make_key(label: str, width: int = 240):
    image, draw = canvas(width, 148)
    rect = box((5, 5, width - 5, 143))
    draw.rounded_rectangle(rect, radius=24 * SCALE, fill=(3, 14, 40, 240),
                           outline=(106, 195, 246, 245), width=4 * SCALE)
    draw.rounded_rectangle(box((15, 12, width - 15, 38)),
                           radius=13 * SCALE, fill=(100, 170, 230, 55))
    draw.text((width * SCALE / 2, 82 * SCALE), label, font=font(46),
              fill=WHITE, anchor="mm")
    return image


def make_icon(kind: str):
    image, draw = canvas(192, 192)
    color = CYAN
    width = 7 * SCALE

    def line(points, stroke=color, stroke_width=width):
        draw.line([(x * SCALE, y * SCALE) for x, y in points],
                  fill=stroke, width=stroke_width, joint="curve")

    def ellipse(rect, stroke=color, stroke_width=width, fill=None):
        draw.ellipse(box(rect), outline=stroke, width=stroke_width, fill=fill)

    if kind == "search":
        ellipse((38, 34, 132, 128)); line([(116, 116), (160, 160)])
    elif kind == "favorite":
        line([(96, 24), (116, 70), (166, 76), (128, 110), (140, 162),
              (96, 134), (52, 162), (64, 110), (26, 76), (76, 70),
              (96, 24)], stroke_width=8 * SCALE)
    elif kind == "folder":
        line([(23, 62), (74, 62), (88, 43), (133, 43), (147, 62),
              (169, 62), (160, 151), (28, 151), (23, 62)], stroke_width=8 * SCALE)
    elif kind == "settings":
        ellipse((58, 58, 134, 134))
        import math
        for angle in range(0, 360, 45):
            a = math.radians(angle)
            x1, y1 = 96 + 46 * math.cos(a), 96 + 46 * math.sin(a)
            x2, y2 = 96 + 69 * math.cos(a), 96 + 69 * math.sin(a)
            line([(int(x1), int(y1)), (int(x2), int(y2))], stroke_width=9 * SCALE)
    elif kind == "disc":
        ellipse((24, 24, 168, 168)); ellipse((70, 70, 122, 122))
        line([(96, 96), (145, 45)], stroke_width=4 * SCALE)
    elif kind == "info":
        ellipse((25, 25, 167, 167))
        draw.ellipse(box((88, 49, 104, 65)), fill=color)
        line([(96, 83), (96, 140)])
    elif kind == "play":
        line([(56, 29), (150, 96), (56, 163), (56, 29)], stroke_width=8 * SCALE)
    elif kind == "save":
        line([(38, 30), (140, 30), (162, 52), (162, 160),
              (30, 160), (30, 30), (38, 30)], stroke_width=7 * SCALE)
        draw.rectangle(box((55, 30, 132, 76)), outline=color, width=6 * SCALE)
        draw.rectangle(box((58, 103, 134, 150)), outline=color, width=6 * SCALE)
    elif kind == "back":
        line([(138, 42), (80, 96), (138, 150)], stroke_width=9 * SCALE)
        line([(82, 96), (166, 96)], stroke_width=9 * SCALE)
    elif kind == "region":
        ellipse((26, 26, 166, 166))
        ellipse((65, 26, 127, 166), stroke_width=5 * SCALE)
        line([(30, 76), (162, 76)], stroke_width=5 * SCALE)
        line([(30, 116), (162, 116)], stroke_width=5 * SCALE)
    elif kind == "filter":
        line([(28, 36), (164, 36), (118, 91), (118, 151),
              (82, 165), (82, 91), (28, 36)], stroke_width=8 * SCALE)
    elif kind == "controller":
        draw.rounded_rectangle(box((22, 56, 170, 142)), radius=40 * SCALE,
                               outline=color, width=8 * SCALE)
        line([(58, 87), (58, 119)], stroke_width=7 * SCALE)
        line([(42, 103), (74, 103)], stroke_width=7 * SCALE)
        ellipse((124, 84, 139, 99), fill=color, stroke_width=0)
        ellipse((145, 107, 160, 122), fill=color, stroke_width=0)
    return image


def make_status(color):
    image, _ = canvas(128, 128)
    mask = Image.new("L", image.size, 0)
    ImageDraw.Draw(mask).ellipse(box((34, 34, 94, 94)), fill=230)
    blur = mask.filter(ImageFilter.GaussianBlur(13 * SCALE))
    glow = Image.new("RGBA", image.size, (*color, 0))
    glow.putalpha(blur.point(lambda p: int(p * 0.85)))
    image = Image.alpha_composite(image, glow)
    draw = ImageDraw.Draw(image)
    draw.ellipse(box((39, 39, 89, 89)), fill=(*color, 255),
                 outline=(230, 247, 255, 215), width=2 * SCALE)
    return image


def generate_assets(output: Path):
    output.mkdir(parents=True, exist_ok=True)
    images = {
        "panels/glass_panel_dark.png": make_panel(1000, 700, 36),
        "panels/glass_panel_compact.png": make_panel(800, 420, 30, True),
        "panels/glass_panel_9slice.png": make_panel(1200, 800, 42),
        "panels/cover_frame.png": make_cover_frame(),
        "panels/hints_bar.png": make_panel(2400, 210, 80, True),
        "panels/selection_active_row.png": make_selection_row(),
        "panels/tab_active.png": make_tab(True),
        "panels/tab_idle.png": make_tab(False),
        "controls/button_A.png": make_button("A", (27, 174, 82)),
        "controls/button_B.png": make_button("B", (203, 53, 65)),
        "controls/button_X.png": make_button("X", (47, 113, 220)),
        "controls/button_Y.png": make_button("Y", (230, 173, 35)),
        "controls/key_ls.png": make_key("LS"),
        "controls/key_rs.png": make_key("RS"),
        "controls/key_lb.png": make_key("LB"),
        "controls/key_rb.png": make_key("RB"),
        "controls/key_l3.png": make_key("L3"),
        "controls/key_r3.png": make_key("R3"),
        "controls/key_start.png": make_key("START", 360),
        "controls/key_back.png": make_key("BACK", 360),
    }
    for name in ("back", "controller", "disc", "favorite", "filter", "folder",
                 "info", "play", "region", "save", "search", "settings"):
        images[f"icons/{name}.png"] = make_icon(name)
    for name, color in {
        "ready": (32, 232, 139), "warning": (255, 184, 35),
        "unknown": (139, 165, 195), "error": (235, 65, 76),
    }.items():
        images[f"indicators/status_{name}.png"] = make_status(color)

    manifest = []
    for relative, image in sorted(images.items()):
        target = output / relative
        save_image(image, target)
        data = target.read_bytes()
        with Image.open(target) as check:
            check.verify()
        with Image.open(target) as check:
            size, mode = list(check.size), check.mode
        manifest.append({
            "path": relative, "size": size, "mode": mode,
            "bytes": len(data), "sha256": hashlib.sha256(data).hexdigest(),
        })

    (output / "manifest.json").write_text(
        json.dumps(manifest, ensure_ascii=False, indent=2) + "\n",
        encoding="utf-8")
    (output / "README.md").write_text(
        "# GENESIS PRO UI assets\n\n"
        "Generated by tools/generate_ui_assets.py.\n\n"
        "- PNG/RGBA with transparent backgrounds.\n"
        "- Rendered at 3x and downsampled using Lanczos.\n"
        "- Use nine-slice scaling for glass panels; do not stretch borders.\n"
        "- Keep UI labels, ROM names and metadata as dynamic text.\n"
        "- Presentation assets do not imply an emulator feature is active.\n",
        encoding="utf-8")
    return manifest


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--output", type=Path, default=Path("assets/ui"))
    args = parser.parse_args()
    manifest = generate_assets(args.output)
    print(f"Generated {len(manifest)} transparent PNG assets in {args.output}")


if __name__ == "__main__":
    main()
