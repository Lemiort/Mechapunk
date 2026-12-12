"""Draws the room atlas for interior-mapped windows (assets/textures/interiors.png).

Placeholder rooms drawn in code: a row per room type (InteriorWindows.hpp's
WindowRoom order: home, dorm, office, shop, leisure, empty), a column per
variant, each cell three faces wide and two high - back wall, left wall, right
wall; floor, ceiling, furniture (RGBA, transparent where nothing stands). The
side walls run from the window (left of the face) to the back; the floor and
ceiling from the window (bottom of the face) to the back. Shots baked from the
game replace this file later in the same layout.

    python scripts/make_interior_atlas.py
"""

import pathlib
import random

from PIL import Image, ImageDraw

ROOT = pathlib.Path(__file__).resolve().parent.parent
OUT = ROOT / "assets" / "textures" / "interiors.png"
F = 128          # texels of a face (kFaceTexels)
VARIANTS = 4     # kRoomVariants
ROOMS = ["home", "dorm", "office", "shop", "leisure", "empty"]


def shade(color, k):
    return tuple(max(0, min(255, int(c * k))) for c in color)


def jitter(color, rng, amount=18):
    return tuple(max(0, min(255, c + rng.randint(-amount, amount))) for c in color)


def wall(draw, box, color, rng):
    """A wall darkening toward its edges (the room's corners are in shadow)."""
    x0, y0, x1, y1 = box
    for i in range(6):
        k = 0.78 + 0.04 * i
        draw.rectangle((x0 + i * 3, y0 + i * 3, x1 - i * 3, y1 - i * 3), fill=shade(color, k))


def side_wall(draw, box, color, rng, door):
    """A side wall, lighter at the window (left) than at the back (right)."""
    x0, y0, x1, y1 = box
    for x in range(x0, x1 + 1):
        k = 0.95 - 0.35 * (x - x0) / (x1 - x0)
        draw.line((x, y0, x, y1), fill=shade(color, k))
    if door:
        dx = x0 + int(F * rng.uniform(0.45, 0.7))
        draw.rectangle((dx, y0 + int(F * 0.28), dx + int(F * 0.22), y1), fill=shade(color, 0.45))


def floor_face(draw, box, kind, color, rng):
    x0, y0, x1, y1 = box
    draw.rectangle(box, fill=color)
    if kind == "planks":
        for i in range(0, F, 12):
            draw.line((x0 + i, y0, x0 + i, y1), fill=shade(color, 0.8))
    elif kind == "tiles":
        for i in range(0, F, 21):
            draw.line((x0 + i, y0, x0 + i, y1), fill=shade(color, 0.85))
            draw.line((x0, y0 + i, x1, y0 + i), fill=shade(color, 0.85))
    elif kind == "carpet":
        for _ in range(300):
            px, py = rng.randint(x0, x1), rng.randint(y0, y1)
            draw.point((px, py), fill=shade(color, rng.uniform(0.85, 1.15)))
    # Darker toward the back (the top of the face): shade what is drawn.
    region = draw._image.crop((x0, y0, x1 + 1, y1 + 1))
    pixels = region.load()
    for py in range(F):
        k = 0.7 + 0.3 * py / (F - 1)
        for px in range(F):
            r, g, b, a = pixels[px, py]
            pixels[px, py] = (int(r * k), int(g * k), int(b * k), a)
    draw._image.paste(region, (x0, y0))


def ceiling_face(draw, box, color, lamp):
    x0, y0, x1, y1 = box
    draw.rectangle(box, fill=color)
    cx = (x0 + x1) // 2
    if lamp == "panel":
        draw.rectangle((cx - 30, y0 + 40, cx + 30, y0 + 70), fill=(250, 248, 235))
    elif lamp == "bulb":
        draw.ellipse((cx - 8, y0 + 56, cx + 8, y0 + 72), fill=(255, 230, 170))
    elif lamp == "neon":
        draw.rectangle((x0 + 10, y0 + 60, x1 - 10, y0 + 64), fill=(255, 60, 200))


def box(draw, x0, y0, x1, y1, color, top=None):
    """A piece of furniture: its front, and its top a little lighter."""
    draw.rectangle((x0, y0, x1, y1), fill=color + (255,))
    draw.rectangle((x0, y0, x1, y0 + 3), fill=shade(top or color, 1.25) + (255,))


def furniture(img, origin, room, rng):
    """The furniture layer: (u, v) as the back wall, transparent elsewhere."""
    layer = Image.new("RGBA", (F, F), (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)
    y = lambda v: F - 1 - int(v * F)   # v up
    base = y(0.0)
    if room == "home":
        sofa = jitter((120, 60, 50), rng, 30)
        x = rng.randint(4, 40)
        box(d, x, y(0.22), x + 60, base, sofa)
        box(d, x - 2, y(0.3), x + 62, y(0.22), shade(sofa, 0.8))
        lx = x + 70 if x < 30 else 6
        d.rectangle((lx + 6, y(0.42), lx + 8, base), fill=(40, 40, 40, 255))
        d.polygon([(lx, y(0.42)), (lx + 14, y(0.42)), (lx + 10, y(0.52)), (lx + 4, y(0.52))], fill=(250, 220, 150, 255))
        if rng.random() < 0.6:
            box(d, 92, y(0.38), 124, base, jitter((90, 70, 50), rng))
    elif room == "dorm":
        frame = (70, 75, 85)
        x = rng.randint(2, 50)
        for v in (0.14, 0.5):
            box(d, x, y(v + 0.08), x + 70, y(v), (180, 185, 195))
            d.rectangle((x, y(v), x + 70, y(v) + 4), fill=frame + (255,))
        d.rectangle((x, y(0.64), x + 3, base), fill=frame + (255,))
        d.rectangle((x + 67, y(0.64), x + 70, base), fill=frame + (255,))
        if rng.random() < 0.7:
            box(d, 100, y(0.3), 124, base, (60, 60, 70))
    elif room == "office":
        for x in range(4, F - 30, rng.choice([42, 60])):
            box(d, x, y(0.24), x + 34, y(0.21), (200, 200, 205))
            d.rectangle((x + 3, y(0.21), x + 5, base), fill=(90, 90, 95, 255))
            d.rectangle((x + 29, y(0.21), x + 31, base), fill=(90, 90, 95, 255))
            d.rectangle((x + 9, y(0.38), x + 25, y(0.25)), fill=(20, 20, 25, 255))
            d.rectangle((x + 11, y(0.36), x + 23, y(0.27)), fill=jitter((80, 170, 230), rng, 30) + (255,))
    elif room == "shop":
        counter = jitter((150, 40, 40), rng, 40)
        x = rng.randint(10, 50)
        box(d, x, y(0.28), x + 64, base, counter)
        d.rectangle((x + 20, y(0.36), x + 34, y(0.28)), fill=(30, 30, 30, 255))
    elif room == "leisure":
        for i in range(rng.randint(2, 3)):
            x = 6 + i * 40
            body = jitter((40, 30, 60), rng, 20)
            box(d, x, y(0.55), x + 26, base, body)
            d.rectangle((x + 4, y(0.5), x + 22, y(0.36)), fill=jitter((60, 230, 220), rng, 60) + (255,))
    # empty: nothing stands there.
    img.paste(layer, origin)


ROOM_LOOK = {
    # wall colour, floor kind and colour, ceiling colour and lamp
    "home": ((196, 170, 132), "planks", (120, 82, 52), (210, 200, 185), "bulb"),
    "dorm": ((160, 170, 175), "tiles", (110, 112, 115), (190, 192, 195), "panel"),
    "office": ((205, 208, 210), "carpet", (70, 80, 95), (225, 225, 225), "panel"),
    "shop": ((225, 220, 205), "tiles", (175, 170, 160), (235, 235, 230), "panel"),
    "leisure": ((60, 40, 70), "carpet", (50, 25, 45), (35, 30, 40), "neon"),
    "empty": ((120, 118, 112), "concrete", (95, 93, 90), (110, 108, 104), "none"),
}


def back_details(draw, box_, room, color, rng):
    x0, y0, x1, y1 = box_
    if room == "home":
        px = x0 + rng.randint(15, 70)
        draw.rectangle((px, y0 + 30, px + 34, y0 + 56), fill=(60, 45, 35))
        draw.rectangle((px + 3, y0 + 33, px + 31, y0 + 53), fill=jitter((120, 150, 170), rng, 50))
    elif room == "office":
        draw.rectangle((x0 + 20, y0 + 26, x0 + 90, y0 + 60), fill=(240, 240, 240))
        draw.rectangle((x0 + 18, y0 + 24, x0 + 92, y0 + 26), fill=(120, 120, 120))
    elif room == "shop":
        for row in range(3):
            yy = y0 + 30 + row * 22
            draw.rectangle((x0 + 6, yy + 16, x1 - 6, yy + 18), fill=(100, 90, 80))
            for xx in range(x0 + 8, x1 - 10, 9):
                draw.rectangle((xx, yy + 4, xx + 6, yy + 16), fill=jitter((rng.randint(60, 230), rng.randint(60, 230), rng.randint(60, 230)), rng, 10))
    elif room == "leisure":
        draw.rectangle((x0 + 10, y0 + 40, x1 - 10, y0 + 44), fill=jitter((255, 40, 180), rng, 40))
        draw.rectangle((x0 + 40, y0 + 20, x0 + 80, y0 + 36), fill=jitter((40, 220, 255), rng, 40))
    elif room == "empty":
        for _ in range(4):
            sx = rng.randint(x0, x1 - 20)
            sy = rng.randint(y0, y1 - 20)
            draw.rectangle((sx, sy, sx + rng.randint(6, 20), sy + rng.randint(4, 14)), fill=shade(color, 0.85))


def main():
    img = Image.new("RGBA", (VARIANTS * 3 * F, len(ROOMS) * 2 * F), (0, 0, 0, 255))
    draw = ImageDraw.Draw(img)
    for row, room in enumerate(ROOMS):
        wall_c, floor_kind, floor_c, ceil_c, lamp = ROOM_LOOK[room]
        for variant in range(VARIANTS):
            rng = random.Random(row * 101 + variant * 7 + 1)
            ox, oy = variant * 3 * F, row * 2 * F
            face = lambda c, r: (ox + c * F, oy + r * F, ox + c * F + F - 1, oy + r * F + F - 1)
            color = jitter(wall_c, rng, 22)
            wall(draw, face(0, 0), color, rng)
            back_details(draw, face(0, 0), room, color, rng)
            side_wall(draw, face(1, 0), color, rng, door=rng.random() < 0.5)
            side_wall(draw, face(2, 0), color, rng, door=rng.random() < 0.5)
            floor_face(draw, face(0, 1), floor_kind, jitter(floor_c, rng, 15), rng)
            ceiling_face(draw, face(1, 1), jitter(ceil_c, rng, 10), lamp)
            draw.rectangle(face(2, 1), fill=(0, 0, 0, 0))
            furniture(img, (ox + 2 * F, oy + F), room, rng)
    OUT.parent.mkdir(parents=True, exist_ok=True)
    img.save(OUT)
    print(f"wrote {OUT} ({img.width}x{img.height})")


if __name__ == "__main__":
    main()
