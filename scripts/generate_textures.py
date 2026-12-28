"""Generates all original RIFT RUSH PNG textures (run: python scripts/generate_textures.py).

Everything is procedurally painted with Pillow; no third-party art is used.
"""
from __future__ import annotations

import math
import random
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "assets" / "textures"
OUT.mkdir(parents=True, exist_ok=True)


def save(img: Image.Image, name: str) -> None:
    img.save(OUT / name, optimize=True)
    print(f"  wrote {name} ({img.size[0]}x{img.size[1]})")


def rgba(hex_color: str, alpha: int = 255) -> tuple[int, int, int, int]:
    h = hex_color.lstrip("#")
    return (int(h[0:2], 16), int(h[2:4], 16), int(h[4:6], 16), alpha)


def radial_texture(size: int, power: float, color=(255, 255, 255)) -> Image.Image:
    img = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    px = img.load()
    c = (size - 1) / 2.0
    for y in range(size):
        for x in range(size):
            d = math.hypot(x - c, y - c) / c
            a = max(0.0, 1.0 - d)
            px[x, y] = (*color, int(255 * (a ** power)))
    return img


def make_glow() -> None:
    save(radial_texture(256, 2.2), "glow.png")
    ring = Image.new("RGBA", (512, 512), (0, 0, 0, 0))
    px = ring.load()
    for y in range(512):
        for x in range(512):
            d = math.hypot(x - 255.5, y - 255.5) / 255.5
            a = max(0.0, 1.0 - abs(d - 0.86) / 0.12)
            px[x, y] = (255, 255, 255, int(255 * (a ** 1.4)))
    save(ring, "ring.png")

    # Four-point sparkle
    spark = Image.new("RGBA", (128, 128), (0, 0, 0, 0))
    d = ImageDraw.Draw(spark)
    d.polygon([(64, 2), (71, 57), (126, 64), (71, 71), (64, 126), (57, 71), (2, 64), (57, 57)], fill=(255, 255, 255, 255))
    spark = spark.filter(ImageFilter.GaussianBlur(0.8))
    save(spark, "spark.png")

    # Horizontal energy streak
    streak = Image.new("RGBA", (256, 16), (0, 0, 0, 0))
    px = streak.load()
    for y in range(16):
        for x in range(256):
            t = x / 255.0
            edge_y = 1.0 - abs(y - 7.5) / 8.0
            a = math.sin(math.pi * t) ** 1.6 * edge_y ** 2.2
            px[x, y] = (255, 255, 255, int(255 * a))
    save(streak, "streak.png")

    # Dust motes / circular particle
    mote = Image.new("RGBA", (32, 32), (0, 0, 0, 0))
    d = ImageDraw.Draw(mote)
    d.ellipse((6, 6, 25, 25), fill=(255, 255, 255, 230))
    mote = mote.filter(ImageFilter.GaussianBlur(2.0))
    save(mote, "mote.png")


def make_overlays() -> None:
    # Vignette
    size = 512
    vig = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    px = vig.load()
    for y in range(size):
        for x in range(size):
            nx = (x - size / 2) / (size / 2)
            ny = (y - size / 2) / (size / 2)
            d = min(1.0, math.sqrt(nx * nx * 0.85 + ny * ny * 0.95) / 1.22)
            a = int(225 * (d ** 2.4))
            px[x, y] = (2, 2, 10, a)
    save(vig, "vignette.png")

    # Scanlines (tiled)
    scan = Image.new("RGBA", (4, 4), (0, 0, 0, 0))
    d = ImageDraw.Draw(scan)
    d.line((0, 0, 3, 0), fill=(0, 0, 0, 42), width=1)
    d.line((0, 2, 3, 2), fill=(0, 0, 0, 16), width=1)
    save(scan, "scanlines.png")

    # Subtle film grain
    random.seed(77)
    grain = Image.new("RGBA", (256, 256), (0, 0, 0, 0))
    px = grain.load()
    for y in range(256):
        for x in range(256):
            v = 255 if random.random() > 0.5 else 0
            px[x, y] = (v, v, v, random.randint(0, 15))
    save(grain, "grain.png")


def make_emblem() -> None:
    """Logo emblem: a fractured diamond portal with a lightning slash."""
    S = 512
    img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    glow = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    gd = ImageDraw.Draw(glow)
    gd.ellipse((70, 70, 442, 442), fill=rgba("#21e6ff", 150))
    glow = glow.filter(ImageFilter.GaussianBlur(42))
    img.alpha_composite(glow)
    d = ImageDraw.Draw(img)

    # Outer hex frame
    outer = [(256, 26), (448, 132), (448, 380), (256, 486), (64, 380), (64, 132)]
    d.polygon(outer, fill=rgba("#0b0f2e", 245), outline=rgba("#dff8ff", 255), width=7)
    inner = [(256, 58), (418, 150), (418, 362), (256, 454), (94, 362), (94, 150)]
    d.line(inner + [inner[0]], fill=rgba("#3b7bff", 230), width=4)

    # Left / right halves of the rift diamond
    left = [(256, 94), (146, 256), (256, 418)]
    right = [(256, 94), (366, 256), (256, 418)]
    # Draw gradient-like bands for each half.
    for i in range(36):
        t = i / 35.0
        y0 = int(94 + t * 324)
        x_l = int(256 - (1 - abs(t - 0.5) * 2) * 0 - t * 110) if t <= 0.5 else int(146 + (t - 0.5) * 220)
        x_r = 512 - x_l
        wave = int(math.sin(t * 12.0) * 5)
        col_l = (int(20 + 10 * t), int(190 + 55 * t), int(255 - 40 * t), 255)
        col_r = (int(255 - 30 * t), int(55 + 80 * t), int(180 + 50 * t), 255)
        d.line((x_l + wave, y0, 250 + i // 18, y0), fill=col_l, width=10)
        d.line((262 - i // 18, y0, x_r + wave, y0), fill=col_r, width=10)

    # Rift crack between halves
    crack = [(256, 88), (236, 156), (270, 212), (242, 270), (272, 326), (250, 378), (256, 424)]
    d.line(crack, fill=rgba("#061024", 255), width=20, joint="curve")
    d.line(crack, fill=rgba("#fff7cf", 255), width=7, joint="curve")

    # Lightning slash
    bolt = [(286, 138), (190, 280), (252, 280), (220, 392), (332, 236), (268, 236), (310, 138)]
    d.polygon(bolt, fill=rgba("#f9ffb0", 255), outline=rgba("#ffffff", 255))
    d.line(bolt + [bolt[0]], fill=rgba("#ffffff", 255), width=3)

    # Corner rivets
    for (x, y) in outer:
        d.ellipse((x - 9, y - 9, x + 9, y + 9), fill=rgba("#0b0f2e", 255), outline=rgba("#8ef6ff", 255), width=3)
    save(img, "emblem.png")


# ---------------------------------------------------------------------------
# Parallax skyline strips.  Each strip is 2048 px wide and tiles horizontally.
# ---------------------------------------------------------------------------
ENVS = [
    {
        "id": 0,
        "normal": dict(far="#24104f", far2="#34186c", near="#120a33", near2="#1b0f4a",
                       win=["#5cf6ff", "#ff6ad5", "#ffe27a"], trim="#2ee6ff", trim2="#ff4fc8", glow="#6a4cff"),
        "shadow": dict(far="#3a0a22", far2="#56102d", near="#1c0714", near2="#2a0a20",
                       win=["#ff5a3c", "#ffb13c", "#ff3c8e"], trim="#ff5a2e", trim2="#ff2f6d", glow="#ff3d5e"),
        "style": "harbor",
    },
    {
        "id": 1,
        "normal": dict(far="#083b40", far2="#0d5558", near="#04222b", near2="#08333a",
                       win=["#7dffb2", "#4de8ff", "#e8ff7a"], trim="#37f5c1", trim2="#6de8ff", glow="#22d6b0"),
        "shadow": dict(far="#3c2a12", far2="#573d16", near="#1e140b", near2="#2f1f0e",
                       win=["#ff9d3c", "#ffd35a", "#b16bff"], trim="#ffb13c", trim2="#ff6b35", glow="#ff8a2e"),
        "style": "garden",
    },
    {
        "id": 2,
        "normal": dict(far="#3a1046", far2="#591b5c", near="#1c0a2a", near2="#2c103b",
                       win=["#ffc15a", "#ff7a59", "#ff5ea8"], trim="#ffb03a", trim2="#ff5e8a", glow="#ff7a4d"),
        "shadow": dict(far="#0d1940", far2="#142766", near="#070f26", near2="#0d1a3c",
                       win=["#55c8ff", "#9d7bff", "#d7f4ff"], trim="#4fb8ff", trim2="#8d7dff", glow="#4d86ff"),
        "style": "foundry",
    },
    {
        "id": 3,
        "normal": dict(far="#20164f", far2="#33217a", near="#100b33", near2="#1a1150",
                       win=["#ffe58a", "#a9c8ff", "#ffd15c"], trim="#ffe08a", trim2="#8fb5ff", glow="#8c7dff"),
        "shadow": dict(far="#0c1f1c", far2="#12332c", near="#06110f", near2="#0b211d",
                       win=["#7dff5c", "#c8ff4d", "#4dffd0"], trim="#6dff5c", trim2="#2affc8", glow="#39ff8a"),
        "style": "core",
    },
]


def blend_hex(a, b, t: float) -> tuple[int, int, int, int]:
    ca = rgba(a) if isinstance(a, str) else a
    cb = rgba(b) if isinstance(b, str) else b
    return (int(ca[0] + (cb[0] - ca[0]) * t), int(ca[1] + (cb[1] - ca[1]) * t),
            int(ca[2] + (cb[2] - ca[2]) * t), 255)


def wrapped_rect(d: ImageDraw.ImageDraw, x: int, y: int, w: int, h: int, fill, W: int = 2048) -> None:
    d.rectangle((x, y, x + w, y + h), fill=fill)
    if x + w > W:
        d.rectangle((x - W, y, x - W + w, y + h), fill=fill)
    if x < 0:
        d.rectangle((x + W, y, x + W + w, y + h), fill=fill)


def draw_far_skyline(pal: dict, style: str, rng: random.Random) -> Image.Image:
    W, H = 2048, 360
    img = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    x = 0
    while x < W:
        w = rng.randint(42, 118)
        h = rng.randint(90, 250)
        if style == "core":
            h = int(h * 1.25)
        elif style == "garden":
            h = int(h * 0.82)
        top = H - h
        col = blend_hex(pal["far"], pal["far2"], rng.random())
        wrapped_rect(d, x, top, w, h, col)
        # Stepped crown / antenna
        kind = rng.random()
        if kind < 0.28:
            cw = max(10, w // 3)
            wrapped_rect(d, x + (w - cw) // 2, top - 22, cw, 22, col)
            wrapped_rect(d, x + w // 2 - 2, top - 46, 4, 26, pal["far2"])
        elif kind < 0.48 and style in ("harbor", "foundry"):
            wrapped_rect(d, x + 6, top - 10, w - 12, 10, blend_hex(pal["far2"], pal["trim"], 0.15))
        elif style == "garden" and kind < 0.6:
            # leaf-like finial
            wrapped_rect(d, x + w // 2 - 3, top - 34, 6, 36, pal["far2"])
            d.ellipse((x + w // 2 - 22, top - 44, x + w // 2 + 22, top - 26), fill=blend_hex(pal["far2"], pal["trim"], 0.25))
        # Windows
        cols = max(2, w // 15)
        rows = max(2, h // 20)
        for cy in range(rows):
            for cx in range(cols):
                if rng.random() < 0.42:
                    wx = x + 7 + cx * ((w - 14) / cols)
                    wy = top + 12 + cy * ((h - 22) / rows)
                    wc = rgba(rng.choice(pal["win"]), rng.randint(110, 220))
                    if 0 <= int(wx) < W:
                        d.rectangle((int(wx), int(wy), int(wx) + 4, int(wy) + 7), fill=wc)
        # Rooftop light
        if rng.random() < 0.5:
            lx = x + rng.randint(6, max(7, w - 6))
            d.ellipse((lx - 3, top + 4, lx + 3, top + 10), fill=rgba(rng.choice(pal["win"]), 240))
        x += w + rng.randint(-8, 16)
    # soft atmospheric haze at base
    haze = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    hd = ImageDraw.Draw(haze)
    hd.rectangle((0, H - 140, W, H), fill=rgba(pal["far"], 0))
    for i in range(90):
        hd.line((0, H - i, W, H - i), fill=rgba(pal["far2"], int(70 * (1 - i / 90))))
    img.alpha_composite(haze.filter(ImageFilter.GaussianBlur(8)))
    return img


def draw_near_skyline(pal: dict, style: str, rng: random.Random) -> Image.Image:
    W, H = 2048, 300
    img = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    x = 0
    while x < W:
        if style == "garden":
            # giant trunk / arch structures
            w = rng.randint(36, 64)
            h = rng.randint(170, 260)
            top = H - h
            col = blend_hex(pal["near"], pal["near2"], rng.random())
            wrapped_rect(d, x, top, w, h, col)
            # canopy blobs
            for _ in range(4):
                rx = x + rng.randint(-28, w + 28)
                ry = top + rng.randint(-14, 22)
                rr = rng.randint(24, 54)
                d.ellipse((rx - rr, ry - rr * 0.55, rx + rr, ry + rr * 0.55), fill=blend_hex(col, pal["trim"], 0.12))
            # glowing veins
            for k in range(3):
                vx = x + rng.randint(6, w - 6)
                d.line((vx, top + 40, vx + rng.randint(-8, 8), H), fill=rgba(pal["trim"], 120), width=2)
            x += w + rng.randint(70, 150)
        else:
            w = rng.randint(74, 156)
            h = rng.randint(96, 210)
            if style == "core":
                h = int(h * 1.15)
            top = H - h
            col = blend_hex(pal["near"], pal["near2"], rng.random())
            wrapped_rect(d, x, top, w, h, col)
            # neon trims
            trim_col = rgba(rng.choice([pal["trim"], pal["trim2"]]), 230)
            if style == "foundry":
                for k in range(2):
                    cx = x + 14 + k * (w - 34)
                    wrapped_rect(d, cx, top - rng.randint(24, 54), 18, 70, col)
                    d.rectangle((cx, top - 30, cx + 18, top - 25), fill=rgba(pal["trim2"], 210))
                d.line((x, top + 4, x + w, top + 4), fill=trim_col, width=3)
            elif style == "core":
                # tall central spire
                sx = x + w // 2
                d.polygon([(sx - 9, top), (sx, top - 58), (sx + 9, top), ], fill=col)
                d.line((sx, top - 58, sx, top - 86), fill=trim_col, width=2)
                d.line((x + 8, top + 8, x + w - 8, top + 8), fill=trim_col, width=3)
                d.line((x + w // 2, top + 18, x + w // 2, H), fill=rgba(pal["trim"], 55), width=2)
            else:
                d.line((x, top + 5, x + w, top + 5), fill=trim_col, width=3)
                d.line((x + 6, top + 5, x + 6, top + 44), fill=trim_col, width=3)
                d.line((x + w - 6, top + 5, x + w - 6, top + 44), fill=trim_col, width=3)
                # billboard / holo panel
                if rng.random() < 0.45 and w > 90:
                    bx, by = x + 18, top + 30
                    d.rectangle((bx, by, bx + w - 36, by + 28), fill=rgba(pal["near"], 255),
                                outline=rgba(pal["win"][0], 180), width=2)
                    for k in range(3):
                        d.line((bx + 8, by + 8 + k * 6, bx + rng.randint(20, w - 46), by + 8 + k * 6),
                               fill=rgba(pal["win"][k % len(pal["win"])], 190), width=2)
            # window bands
            for cy in range(top + 30, H - 16, 18):
                for cx in range(x + 12, x + w - 12, 18):
                    r = rng.random()
                    if r < 0.32:
                        d.rectangle((cx, cy, cx + 8, cy + 8), fill=rgba(rng.choice(pal["win"]), rng.randint(110, 220)))
                    elif r < 0.4:
                        d.rectangle((cx, cy, cx + 8, cy + 8), fill=rgba(pal["glow"], 100))
            # bottom glow
            d.rectangle((x, H - 5, x + w, H), fill=rgba(pal["glow"], 160))
            x += w + rng.randint(26, 90)
    # atmospheric glow near base and blurred neon
    glow = img.filter(ImageFilter.GaussianBlur(9))
    out = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    out.alpha_composite(glow)
    # faded copy of glow only, then crisp art on top
    faded = Image.blend(Image.new("RGBA", (W, H), (0, 0, 0, 0)), glow, 0.35)
    out.alpha_composite(faded)
    out.alpha_composite(img)
    return out


def make_skylines() -> None:
    for env in ENVS:
        for dim in ("normal", "shadow"):
            rng = random.Random(1000 + env["id"] * 97 + (0 if dim == "normal" else 500))
            far = draw_far_skyline(env[dim], env["style"], rng)
            near = draw_near_skyline(env[dim], env["style"], rng)
            suffix = "n" if dim == "normal" else "s"
            save(far, f"sky_far_{env['id']}_{suffix}.png")
            save(near, f"sky_near_{env['id']}_{suffix}.png")


def main() -> None:
    print("Generating RIFT RUSH textures...")
    make_glow()
    make_overlays()
    make_emblem()
    make_skylines()
    print("Done.")


if __name__ == "__main__":
    main()
