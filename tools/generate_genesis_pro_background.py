#!/usr/bin/env python3
"""Generate the GENESIS PRO clean cosmic/Earth/console background and Xenos DDS.

The artwork contains no UI panels or menu text. ImGui draws the live library,
metadata, selection, quick settings and controller hints over this texture.
"""
from __future__ import annotations

import argparse
import math
import random
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter

from prepare_background import prepare_background

WIDTH = 1280
HEIGHT = 720


def _xy(points: list[tuple[float, float]], scale: float) -> list[tuple[int, int]]:
    return [(round(x * scale), round(y * scale)) for x, y in points]


def _planet(scale: float) -> Image.Image:
    diameter = round(570 * scale)
    planet = Image.new("RGBA", (diameter, diameter), (0, 0, 0, 0))
    draw = ImageDraw.Draw(planet, "RGBA")

    # Deep blue ocean gradient.
    pixels = []
    for y in range(diameter):
        t = y / max(1, diameter - 1)
        pixels.extend([
            (round(7 + 7 * t), round(45 + 32 * t), round(91 + 46 * t), 255)
        ] * diameter)
    ocean = Image.new("RGBA", (diameter, diameter))
    ocean.putdata(pixels)
    planet.alpha_composite(ocean)

    # Continents are stylized rather than map-accurate: a restrained Earth
    # silhouette, intentionally soft so it remains a background texture.
    continents = [
        [(0.12,0.27),(0.18,0.19),(0.27,0.17),(0.33,0.22),(0.39,0.24),
         (0.42,0.31),(0.37,0.36),(0.33,0.42),(0.28,0.43),(0.25,0.51),
         (0.19,0.46),(0.17,0.38),(0.12,0.35)],
        [(0.36,0.51),(0.43,0.52),(0.47,0.59),(0.45,0.68),(0.41,0.77),
         (0.37,0.71),(0.35,0.62),(0.32,0.57)],
        [(0.49,0.25),(0.56,0.20),(0.65,0.21),(0.71,0.26),(0.69,0.33),
         (0.62,0.36),(0.57,0.33),(0.53,0.39),(0.48,0.34)],
        [(0.54,0.37),(0.62,0.35),(0.67,0.42),(0.65,0.52),(0.61,0.64),
         (0.57,0.69),(0.53,0.57),(0.50,0.48)],
        [(0.68,0.22),(0.77,0.17),(0.86,0.20),(0.92,0.27),(0.89,0.35),
         (0.82,0.37),(0.76,0.32),(0.70,0.31)],
        [(0.78,0.54),(0.85,0.52),(0.89,0.58),(0.85,0.64),(0.79,0.62)],
    ]
    for index, shape in enumerate(continents):
        points = _xy([(x * diameter, y * diameter) for x, y in shape], 1.0)
        base = (48, 116 + (index % 2) * 16, 86, 230)
        draw.polygon(points, fill=base)
        draw.line(points + [points[0]], fill=(122, 176, 125, 125), width=max(1, round(2*scale)))

    # Polar ice and cloud systems.
    draw.ellipse((diameter*.33, diameter*.05, diameter*.69, diameter*.14),
                 fill=(195, 220, 229, 140))
    for j in range(7):
        y = diameter * (0.24 + j * 0.075)
        x0 = diameter * (0.06 + (j % 3) * 0.045)
        x1 = diameter * (0.91 - (j % 2) * 0.055)
        draw.arc((x0, y-diameter*.09, x1, y+diameter*.10),
                 start=190 + j*7, end=350 + j*4,
                 fill=(218, 237, 247, 62), width=max(2, round(4*scale)))

    # A soft day/night terminator, left-side daylight and right-side night.
    shade = Image.new("RGBA", (diameter, diameter), (0, 0, 0, 0))
    sd = ImageDraw.Draw(shade, "RGBA")
    sd.rectangle((diameter*.53, 0, diameter, diameter), fill=(1, 5, 23, 105))
    sd.ellipse((diameter*.34, -diameter*.12, diameter*.86, diameter*1.12),
               fill=(0, 5, 24, 55))
    shade = shade.filter(ImageFilter.GaussianBlur(max(2, round(diameter*.035))))
    planet.alpha_composite(shade)

    # Circular mask and a faint cyan atmospheric rim.
    mask = Image.new("L", (diameter, diameter), 0)
    ImageDraw.Draw(mask).ellipse((2, 2, diameter-3, diameter-3), fill=255)
    planet.putalpha(ImageChops_multiply(planet.getchannel("A"), mask))
    rim = Image.new("RGBA", (diameter, diameter), (0, 0, 0, 0))
    rd = ImageDraw.Draw(rim, "RGBA")
    rd.ellipse((3, 3, diameter-4, diameter-4),
               outline=(102, 202, 255, 190), width=max(2, round(3*scale)))
    rim = rim.filter(ImageFilter.GaussianBlur(max(1, round(2*scale))))
    planet.alpha_composite(rim)
    return planet


def ImageChops_multiply(first: Image.Image, second: Image.Image) -> Image.Image:
    from PIL import ImageChops
    return ImageChops.multiply(first, second)


def render_background(width: int = WIDTH, height: int = HEIGHT) -> Image.Image:
    if width <= 0 or height <= 0 or width > 4096 or height > 4096:
        raise ValueError("background dimensions must be in 1..4096")
    if width * 9 != height * 16:
        raise ValueError("GENESIS PRO background must use a 16:9 aspect ratio")
    scale = width / WIDTH
    rng = random.Random(36016)

    # Space base: near-black navy with restrained blue and violet nebulae.
    base = Image.new("RGB", (width, height))
    rows = []
    for y in range(height):
        t = y / max(1, height - 1)
        rows.extend([(round(2 + 5*t), round(7 + 13*t), round(25 + 25*t))] * width)
    base.putdata(rows)
    nebula = Image.new("RGBA", (width, height), (0, 0, 0, 0))
    nd = ImageDraw.Draw(nebula, "RGBA")
    for x, y, rx, ry, color in [
        (720, 210, 470, 240, (23, 56, 144, 48)),
        (1080, 390, 390, 250, (40, 35, 122, 44)),
        (460, 110, 340, 210, (12, 88, 158, 36)),
        (950, 690, 500, 140, (11, 85, 145, 35)),
    ]:
        nd.ellipse((round((x-rx)*scale),round((y-ry)*scale),
                    round((x+rx)*scale),round((y+ry)*scale)), fill=color)
    nebula = nebula.filter(ImageFilter.GaussianBlur(max(1, round(70*scale))))
    base = Image.alpha_composite(base.convert("RGBA"), nebula)

    # Fine star field, with very limited bloom.
    stars = Image.new("RGBA", (width, height), (0, 0, 0, 0))
    sd = ImageDraw.Draw(stars, "RGBA")
    for _ in range(330):
        x, y = rng.randrange(width), rng.randrange(height)
        radius = rng.choices([1, 2, 3], [74, 22, 4])[0] * scale
        alpha = rng.randrange(90, 205)
        tint = rng.choice([(166,211,255),(203,227,255),(113,183,255),(223,232,255)])
        sd.ellipse((x-radius,y-radius,x+radius,y+radius),
                   fill=(*tint, alpha))
    for _ in range(16):
        x, y = rng.randrange(width), rng.randrange(height//2)
        sd.line((x, y, x+round(rng.randrange(5,18)*scale),
                 y-round(rng.randrange(1,4)*scale)),
                fill=(95,165,255,90), width=max(1,round(scale)))
    base = Image.alpha_composite(base, stars)

    # A bright spiral galaxy sits in the negative space between the UI panels.
    # Layered bloom, curved arms and dust knots keep it visible at 720p without
    # overwhelming the blue glass UI or the Earth horizon.
    galaxy = Image.new("RGBA", (width, height), (0, 0, 0, 0))
    gd = ImageDraw.Draw(galaxy, "RGBA")
    cx, cy = 790 * scale, 222 * scale
    glow = Image.new("RGBA", (width, height), (0, 0, 0, 0))
    gld = ImageDraw.Draw(glow, "RGBA")
    gld.ellipse((cx-260*scale, cy-145*scale, cx+260*scale, cy+145*scale),
                fill=(66, 92, 205, 64))
    gld.ellipse((cx-150*scale, cy-95*scale, cx+150*scale, cy+95*scale),
                fill=(123, 94, 206, 80))
    glow = glow.filter(ImageFilter.GaussianBlur(max(2, round(38*scale))))
    galaxy = Image.alpha_composite(galaxy, glow)
    gd = ImageDraw.Draw(galaxy, "RGBA")
    arm_colors = [
        (77, 146, 255), (147, 103, 226),
        (77, 188, 245), (222, 128, 198)
    ]
    for arm in range(4):
        points = []
        knots = []
        for step in range(420):
            t = 0.12 + step / 419 * 5.35
            radius = (8 + 43 * t) * scale
            angle = t * 1.43 + arm * (math.pi / 2.0) + 0.35
            x = cx + math.cos(angle) * radius * 1.46
            y = cy + math.sin(angle) * radius * 0.70
            points.append((round(x), round(y)))
            if step % 12 == 0:
                knots.append((x, y, t))
        color = arm_colors[arm]
        gd.line(points, fill=(*color, 46), width=max(2, round(25*scale)))
        gd.line(points, fill=(*color, 86), width=max(1, round(9*scale)))
        for x, y, t in knots:
            alpha = max(20, min(125, int(118 - t * 13)))
            radius = rng.uniform(1.0, 4.2) * scale
            gd.ellipse((x-radius*2.2, y-radius*1.3,
                        x+radius*2.2, y+radius*1.3),
                       fill=(*color, alpha))
    # Warm-white galactic core with a subtle amber centre.
    for radius, color, alpha in [
        (82, (112, 132, 255), 20), (53, (184, 155, 242), 34),
        (29, (255, 194, 139), 72), (13, (255, 231, 190), 150),
        (5, (255, 250, 225), 230)
    ]:
        gd.ellipse((cx-radius*scale, cy-radius*.58*scale,
                    cx+radius*scale, cy+radius*.58*scale),
                   fill=(*color, alpha))
    galaxy = galaxy.filter(ImageFilter.GaussianBlur(max(1, round(1.1*scale))))
    base = Image.alpha_composite(base, galaxy)

    # Earth: the atmospheric halo is placed separately from the opaque sphere.
    earth_d = round(570 * scale)
    earth_x, earth_y = round(30*scale), round(138*scale)
    halo = Image.new("RGBA", (width, height), (0, 0, 0, 0))
    hd = ImageDraw.Draw(halo, "RGBA")
    hd.ellipse((earth_x-round(22*scale), earth_y-round(22*scale),
                earth_x+earth_d+round(22*scale), earth_y+earth_d+round(22*scale)),
               fill=(28, 132, 226, 85))
    halo = halo.filter(ImageFilter.GaussianBlur(max(1, round(28*scale))))
    base = Image.alpha_composite(base, halo)
    base.alpha_composite(_planet(scale), (earth_x, earth_y))

    # Distant orbital arc and fine lens glints.
    arc = Image.new("RGBA", (width, height), (0, 0, 0, 0))
    ad = ImageDraw.Draw(arc, "RGBA")
    ad.arc((round(-120*scale),round(105*scale),round(780*scale),round(940*scale)),
           start=205, end=335, fill=(95,195,255,80), width=max(1,round(2*scale)))
    ad.ellipse((round(760*scale),round(128*scale),round(770*scale),round(138*scale)),
               fill=(157,220,255,175))
    arc = arc.filter(ImageFilter.GaussianBlur(max(1,round(1.5*scale))))
    base = Image.alpha_composite(base, arc)

    # 16-bit console: dark graphite chassis, beveled top and front edges.
    hardware = Image.new("RGBA", (width, height), (0, 0, 0, 0))
    d = ImageDraw.Draw(hardware, "RGBA")
    p = lambda pts: _xy(pts, scale)
    d.polygon(p([(620,535),(1015,493),(1194,570),(774,636)]),
              fill=(3,8,19,225))
    d.polygon(p([(774,636),(1194,570),(1194,624),(774,692)]),
              fill=(2,5,14,245))
    d.line(p([(774,636),(1194,570),(1194,624)]),
           fill=(92,154,204,120), width=max(1,round(2*scale)))
    d.polygon(p([(635,533),(1014,505),(1172,574),(780,621)]),
              fill=(18,27,42,255), outline=(79,129,170,180))
    d.polygon(p([(655,540),(1007,514),(1140,573),(785,608)]),
              fill=(8,17,31,255), outline=(37,90,132,180))
    d.line(p([(680,548),(1003,524),(1116,573)]),
           fill=(74,147,193,95), width=max(1,round(2*scale)))
    d.ellipse((round(885*scale),round(518*scale),round(1055*scale),round(590*scale)),
              outline=(83,132,169,150), width=max(2,round(3*scale)))
    d.ellipse((round(918*scale),round(527*scale),round(1022*scale),round(578*scale)),
              outline=(40,79,111,190), width=max(2,round(3*scale)))
    d.rounded_rectangle((round(700*scale),round(558*scale),
                         round(820*scale),round(579*scale)),
                        radius=round(7*scale), fill=(2,7,17,255),
                        outline=(62,112,148,160), width=max(1,round(2*scale)))
    # Cartridge vents and front-panel highlights.
    for i in range(8):
        x = (840 + i*18) * scale
        d.line((x, 608*scale, x+7*scale, 613*scale),
               fill=(54,101,137,135), width=max(1,round(2*scale)))
    for i in range(4):
        x = (825 + i*16) * scale
        d.line((x, 665*scale, x+8*scale, 665*scale),
               fill=(41,75,105,155), width=max(1,round(2*scale)))

    # Six-button controller in the foreground, kept dark so the live UI wins.
    d.ellipse((round(922*scale),round(615*scale),round(1205*scale),round(724*scale)),
              fill=(2,6,16,245), outline=(94,151,192,185), width=max(2,round(3*scale)))
    d.polygon(p([(945,635),(1002,620),(1040,632),(1080,622),(1147,640),
                 (1177,682),(1160,711),(1110,712),(1072,686),(1030,687),
                 (995,713),(954,704),(925,675)]),
              fill=(15,24,39,255), outline=(65,113,151,210))
    d.ellipse((round(947*scale),round(646*scale),round(1004*scale),round(695*scale)),
              fill=(7,14,27,255), outline=(78,132,172,190), width=max(2,round(2*scale)))
    # D-pad.
    d.rounded_rectangle((round(964*scale),round(650*scale),
                         round(978*scale),round(690*scale)),
                        radius=round(3*scale), fill=(54,72,94,255))
    d.rounded_rectangle((round(951*scale),round(663*scale),
                         round(991*scale),round(677*scale)),
                        radius=round(3*scale), fill=(54,72,94,255))
    # Action buttons with restrained Sega-era color accents.
    for x, y, color in [
        (1090,650,(73,145,208,255)), (1121,662,(205,74,72,255)),
        (1084,681,(205,167,70,255)), (1150,686,(95,169,126,255)),
    ]:
        rr = round(10*scale)
        d.ellipse((round(x*scale)-rr,round(y*scale)-rr,
                   round(x*scale)+rr,round(y*scale)+rr),
                  fill=color, outline=(209,228,245,190), width=max(1,round(scale)))
    # Shoulder/center buttons and tiny status light.
    d.ellipse((round(1020*scale),round(655*scale),round(1044*scale),round(669*scale)),
              fill=(30,48,69,255), outline=(100,150,185,170))
    d.ellipse((round(1050*scale),round(655*scale),round(1074*scale),round(669*scale)),
              fill=(30,48,69,255), outline=(100,150,185,170))
    d.ellipse((round(1165*scale),round(637*scale),round(1174*scale),round(646*scale)),
              fill=(56,195,255,230))

    # Subtle cyan edge lighting ties the hardware into the space scene.
    edge = hardware.filter(ImageFilter.GaussianBlur(max(1, round(7*scale))))
    edge_tint = Image.new("RGBA", edge.size, (25,145,220,0))
    edge_tint.putalpha(edge.getchannel("A").point(lambda value: int(value * 0.18)))
    base = Image.alpha_composite(base, edge_tint)
    base = Image.alpha_composite(base, hardware)

    # Very light finishing vignette; the dark middle stays legible behind glass.
    vignette = Image.new("RGBA", (width, height), (0, 0, 0, 0))
    vd = ImageDraw.Draw(vignette, "RGBA")
    vd.rectangle((0,0,width,height), fill=(0,0,0,0))
    for inset in range(0, round(70*scale), max(1,round(5*scale))):
        alpha = round(2 + 17 * (1 - inset / max(1,70*scale)))
        vd.rectangle((inset,inset,width-inset,height-inset),
                     outline=(0,3,14,alpha), width=max(1,round(7*scale)))
    base = Image.alpha_composite(base, vignette)
    return base.convert("RGB")


def generate(output_dir: Path, width: int = WIDTH, height: int = HEIGHT) -> tuple[Path, Path]:
    output_dir.mkdir(parents=True, exist_ok=True)
    png_path = output_dir / "menu_background_1280x720.png"
    dds_path = output_dir / "menu_background.dds"
    image = render_background(width, height)
    image.save(png_path, format="PNG", optimize=True)
    prepare_background(png_path, dds_path, width, height)
    return png_path, dds_path


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output-dir", type=Path,
                        default=Path("assets/background"))
    parser.add_argument("--width", type=int, default=WIDTH)
    parser.add_argument("--height", type=int, default=HEIGHT)
    args = parser.parse_args()
    png_path, dds_path = generate(args.output_dir, args.width, args.height)
    print(f"PASS: clean GENESIS PRO background PNG: {png_path}")
    print(f"PASS: Xenos DXT1/BC1 background DDS: {dds_path} ({args.width}x{args.height})")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
