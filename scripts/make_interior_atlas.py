"""Draws the room atlas for interior-mapped windows (assets/textures/interiors.png).

Placeholder rooms drawn in code: a row per room type (InteriorWindows.hpp's
WindowRoom order: home, dorm, office, shop, leisure, empty), a column per
variant (kRoomVariants), each cell four faces wide and two high - back wall,
left wall, right wall, corner glazing; floor, ceiling, furniture (RGBA,
transparent where nothing stands), a spare face. The corner glazing is the next
wall's panorama glass seen from inside where a hall meets an outside corner:
alpha 255 for what stands indoors (mullions, slab edges, blinds), 0 for the
street seen through it (the shader lights that by the day, not the room). The side walls run from the window (left of the face) to the
back; the floor and ceiling from the window (bottom of the face) to the back.
The back wall is shaded only at its top and bottom, so a hall behind panorama
glass can repeat it bay after bay. Every variant rolls its own wall finish,
wall details and furniture from its room type's pools. Shots baked from the
game replace this file later in the same layout.

    python scripts/make_interior_atlas.py
"""

import pathlib
import random

from PIL import Image, ImageDraw

ROOT = pathlib.Path(__file__).resolve().parent.parent
OUT = ROOT / "assets" / "textures" / "interiors.png"
F = 128          # texels of a face (kFaceTexels)
VARIANTS = 8     # kRoomVariants
ROOMS = ["home", "dorm", "office", "shop", "leisure", "empty"]


def clamp(c):
    return max(0, min(255, int(c)))


def shade(color, k):
    return tuple(clamp(c * k) for c in color[:3])


def jitter(color, rng, amount=18):
    return tuple(clamp(c + rng.randint(-amount, amount)) for c in color[:3])


def rgba(color, a=255):
    return tuple(color[:3]) + (a,)


def bright(rng):
    return (rng.randint(40, 240), rng.randint(40, 240), rng.randint(40, 240))


# ---------------------------------------------------------------- the walls

WALLS = {
    "home": [(196, 170, 132), (170, 190, 160), (200, 160, 150), (150, 170, 195), (215, 205, 180), (120, 95, 80)],
    "dorm": [(160, 170, 175), (175, 165, 140), (140, 160, 150), (185, 185, 185)],
    "office": [(205, 208, 210), (180, 185, 190), (200, 195, 180), (120, 130, 140)],
    "shop": [(225, 220, 205), (235, 235, 235), (200, 215, 225), (60, 60, 65)],
    "leisure": [(60, 40, 70), (40, 30, 30), (30, 45, 60), (80, 30, 40), (25, 25, 30)],
    "empty": [(120, 118, 112), (105, 105, 100), (130, 125, 115)],
}
FINISHES = {
    "home": ["plain", "stripes", "wainscot", "plain", "dots", "brick"],
    "dorm": ["plain", "tiles", "plain"],
    "office": ["plain", "panels", "plain"],
    "shop": ["plain", "tiles", "panels"],
    "leisure": ["plain", "brick", "panels"],
    "empty": ["concrete", "brick", "concrete"],
}


def finish(draw, box, kind, color, rng):
    """A wall's surface: paint, stripes, dots, wainscot, tiles, brick, panels."""
    x0, y0, x1, y1 = box
    draw.rectangle(box, fill=color)
    if kind == "stripes":
        step = rng.choice([8, 12, 16])
        for x in range(x0, x1, step):
            draw.rectangle((x, y0, x + step // 3, y1), fill=shade(color, 0.88))
    elif kind == "dots":
        for y in range(y0 + 4, y1, 12):
            for x in range(x0 + 4 + (y // 12 % 2) * 6, x1, 12):
                draw.point((x, y), fill=shade(color, 0.75))
    elif kind == "wainscot":
        top = y0 + int(F * 0.62)
        draw.rectangle((x0, top, x1, y1), fill=shade(jitter(color, rng, 40), 0.7))
        draw.line((x0, top, x1, top), fill=shade(color, 0.5), width=2)
    elif kind == "tiles":
        top = y0 + int(F * 0.45)
        tile = jitter((210, 215, 215), rng, 25)
        draw.rectangle((x0, top, x1, y1), fill=tile)
        for x in range(x0, x1, 10):
            draw.line((x, top, x, y1), fill=shade(tile, 0.85))
        for y in range(top, y1, 10):
            draw.line((x0, y, x1, y), fill=shade(tile, 0.85))
    elif kind == "brick":
        brick = jitter((140, 70, 50), rng, 25)
        for row, y in enumerate(range(y0, y1, 8)):
            off = 0 if row % 2 == 0 else 8
            for x in range(x0 - off, x1, 16):
                draw.rectangle((max(x0, x), y, min(x1, x + 14), y + 6), fill=jitter(brick, rng, 12))
    elif kind == "panels":
        for x in range(x0, x1, 32):
            draw.line((x, y0, x, y1), fill=shade(color, 0.8))
        draw.line((x0, y0 + F // 2, x1, y0 + F // 2), fill=shade(color, 0.85))
    elif kind == "concrete":
        for _ in range(500):
            draw.point((rng.randint(x0, x1), rng.randint(y0, y1)), fill=shade(color, rng.uniform(0.85, 1.1)))
        for _ in range(3):
            sx, sy = rng.randint(x0, x1 - 20), rng.randint(y0, y1 - 20)
            draw.rectangle((sx, sy, sx + rng.randint(6, 24), sy + rng.randint(4, 16)), fill=shade(color, 0.82))


def shade_rows(image, box, k_of_row):
    """Multiplies each row of the box by k_of_row(row from 0 to 1, top to bottom)."""
    x0, y0, x1, y1 = box
    region = image.crop((x0, y0, x1 + 1, y1 + 1))
    px = region.load()
    for y in range(region.height):
        k = k_of_row(y / (region.height - 1))
        for x in range(region.width):
            r, g, b, a = px[x, y]
            px[x, y] = (clamp(r * k), clamp(g * k), clamp(b * k), a)
    image.paste(region, (x0, y0))


def shade_columns(image, box, k_of_column):
    x0, y0, x1, y1 = box
    region = image.crop((x0, y0, x1 + 1, y1 + 1))
    px = region.load()
    for x in range(region.width):
        k = k_of_column(x / (region.width - 1))
        for y in range(region.height):
            r, g, b, a = px[x, y]
            px[x, y] = (clamp(r * k), clamp(g * k), clamp(b * k), a)
    image.paste(region, (x0, y0))


# ----------------------------------------------------- things on the walls

def picture(draw, x, y, w, h, rng):
    draw.rectangle((x, y, x + w, y + h), fill=jitter((50, 40, 30), rng, 20))
    draw.rectangle((x + 2, y + 2, x + w - 2, y + h - 2), fill=bright(rng))
    if rng.random() < 0.5:
        draw.polygon([(x + 3, y + h - 3), (x + w // 2, y + 5), (x + w - 3, y + h - 3)], fill=bright(rng))


def shelf(draw, x, y, w, rng):
    draw.rectangle((x, y + 10, x + w, y + 12), fill=(90, 70, 50))
    xx = x + 2
    while xx < x + w - 4:
        bw = rng.randint(2, 5)
        draw.rectangle((xx, y + rng.randint(1, 4), xx + bw, y + 10), fill=bright(rng))
        xx += bw + 1


def back_details(draw, box, room, rng):
    x0, y0, x1, y1 = box
    pick = rng.random()
    if room == "home":
        for _ in range(rng.randint(1, 3)):
            choice = rng.random()
            px = x0 + rng.randint(6, F - 40)
            if choice < 0.45:
                picture(draw, px, y0 + rng.randint(22, 40), rng.randint(14, 34), rng.randint(12, 24), rng)
            elif choice < 0.75:
                shelf(draw, px, y0 + rng.randint(28, 50), rng.randint(24, 40), rng)
            else:
                # A kitchen run: cupboards over a counter.
                draw.rectangle((x0 + 4, y0 + 30, x0 + 60, y0 + 50), fill=jitter((200, 200, 190), rng, 30))
                draw.rectangle((x0 + 4, y0 + 80, x0 + 60, y1), fill=jitter((180, 175, 165), rng, 30))
                draw.rectangle((x0 + 4, y0 + 78, x0 + 60, y0 + 81), fill=(60, 60, 60))
    elif room == "dorm":
        for _ in range(rng.randint(1, 4)):
            px = x0 + rng.randint(4, F - 24)
            draw.rectangle((px, y0 + rng.randint(25, 55), px + rng.randint(10, 18), y0 + rng.randint(60, 70)),
                           fill=bright(rng))  # posters
    elif room == "office":
        if pick < 0.4:
            draw.rectangle((x0 + 20, y0 + 26, x0 + 90, y0 + 60), fill=(240, 240, 240))
            for i in range(4):
                draw.line((x0 + 26, y0 + 32 + i * 7, x0 + 26 + rng.randint(20, 55), y0 + 32 + i * 7),
                          fill=bright(rng))
        elif pick < 0.7:
            for x in range(x0 + 4, x1 - 20, 24):
                draw.rectangle((x, y0 + 44, x + 20, y1), fill=jitter((120, 125, 130), rng, 15))
                draw.line((x + 2, y0 + 70, x + 18, y0 + 70), fill=(80, 80, 85))
        else:
            draw.ellipse((x0 + 54, y0 + 20, x0 + 74, y0 + 40), fill=(240, 240, 240), outline=(40, 40, 40))
    elif room == "shop":
        rows = rng.randint(2, 4)
        for row in range(rows):
            yy = y0 + 24 + row * 22
            draw.rectangle((x0 + 4, yy + 16, x1 - 4, yy + 18), fill=(100, 90, 80))
            for xx in range(x0 + 6, x1 - 10, rng.choice([6, 9, 12])):
                draw.rectangle((xx, yy + rng.randint(2, 8), xx + 5, yy + 16), fill=bright(rng))
    elif room == "leisure":
        for _ in range(rng.randint(1, 3)):
            neon = rng.choice([(255, 40, 180), (40, 220, 255), (255, 220, 40), (120, 255, 80)])
            nx = x0 + rng.randint(6, F - 50)
            ny = y0 + rng.randint(18, 50)
            if rng.random() < 0.5:
                draw.rectangle((nx, ny, nx + rng.randint(20, 60), ny + 3), fill=neon)
            else:
                draw.ellipse((nx, ny, nx + 22, ny + 22), outline=neon, width=3)
    elif room == "empty":
        if pick < 0.5:
            draw.rectangle((x0 + rng.randint(10, 80), y0 + 40, x0 + rng.randint(90, 120), y0 + 44), fill=(80, 75, 70))


# ------------------------------------------------------------- the furniture

def box3(d, x0, y0, x1, y1, color):
    """A piece of furniture: its front, and its top a little lighter."""
    d.rectangle((x0, y0, x1, y1), fill=rgba(color))
    d.rectangle((x0, y0, x1, y0 + 2), fill=rgba(shade(color, 1.25)))


def furniture(img, origin, room, rng):
    """The furniture layer: (u, v) as the back wall, transparent elsewhere."""
    layer = Image.new("RGBA", (F, F), (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)
    y = lambda v: F - 1 - int(v * F)   # v up
    base = y(0.0)
    choice = rng.randrange(4)
    if room == "home":
        if choice == 0:  # sofa and lamp
            sofa = jitter((120, 60, 50), rng, 50)
            x = rng.randint(4, 50)
            box3(d, x, y(0.2), x + 56, base, sofa)
            box3(d, x - 3, y(0.3), x + 59, y(0.2), shade(sofa, 0.8))
            lx = rng.choice([max(0, x - 18), min(F - 16, x + 64)])
            d.rectangle((lx + 6, y(0.44), lx + 8, base), fill=(40, 40, 40, 255))
            d.polygon([(lx, y(0.44)), (lx + 14, y(0.44)), (lx + 10, y(0.54)), (lx + 4, y(0.54))],
                      fill=(250, 220, 150, 255))
        elif choice == 1:  # a bed
            x = rng.randint(4, 40)
            box3(d, x, y(0.18), x + 70, base, jitter((230, 225, 215), rng, 20))
            d.rectangle((x, y(0.34), x + 6, base), fill=rgba(jitter((90, 60, 40), rng, 20)))
            d.rectangle((x + 8, y(0.22), x + 70, y(0.18)), fill=rgba(jitter((120, 140, 200), rng, 60)))
        elif choice == 2:  # table and chairs
            x = rng.randint(20, 60)
            box3(d, x, y(0.3), x + 44, y(0.27), jitter((110, 80, 55), rng, 20))
            for leg in (x + 3, x + 40):
                d.rectangle((leg, y(0.27), leg + 2, base), fill=(70, 50, 35, 255))
            for cx in (x - 14, x + 50):
                d.rectangle((cx, y(0.42), cx + 3, base), fill=(60, 45, 35, 255))
                d.rectangle((cx, y(0.2), cx + 12, y(0.18)), fill=(60, 45, 35, 255))
        else:  # a desk with a screen, and a plant
            x = rng.randint(10, 60)
            box3(d, x, y(0.26), x + 40, y(0.23), (150, 150, 155))
            d.rectangle((x + 2, y(0.23), x + 4, base), fill=(80, 80, 85, 255))
            d.rectangle((x + 36, y(0.23), x + 38, base), fill=(80, 80, 85, 255))
            d.rectangle((x + 12, y(0.42), x + 30, y(0.27)), fill=(20, 20, 25, 255))
            d.rectangle((x + 14, y(0.4), x + 28, y(0.29)), fill=rgba(jitter((90, 170, 230), rng, 40)))
        if rng.random() < 0.5:  # a plant
            px = rng.choice([2, F - 20])
            d.rectangle((px + 4, y(0.12), px + 14, base), fill=(150, 80, 50, 255))
            d.ellipse((px - 2, y(0.36), px + 20, y(0.1)), fill=rgba(jitter((50, 120, 50), rng, 25)))
    elif room == "dorm":
        frame = jitter((70, 75, 85), rng, 20)
        beds = 1 if choice < 2 else 2
        for i in range(beds):
            x = rng.randint(2, 20) + i * 62
            for v in (0.14, 0.5):
                box3(d, x, y(v + 0.08), x + 56, y(v), jitter((180, 185, 195), rng, 30))
                d.rectangle((x, y(v), x + 56, y(v) + 4), fill=rgba(frame))
            d.rectangle((x, y(0.64), x + 3, base), fill=rgba(frame))
            d.rectangle((x + 53, y(0.64), x + 56, base), fill=rgba(frame))
        if beds == 1:
            for lx in range(80, 124, 14):
                box3(d, lx, y(0.6), lx + 12, base, jitter((80, 90, 110), rng, 15))
    elif room == "office":
        if choice < 2:  # rows of desks with screens
            step = rng.choice([40, 48, 60])
            for x in range(4, F - 30, step):
                box3(d, x, y(0.24), x + 34, y(0.21), (200, 200, 205))
                d.rectangle((x + 3, y(0.21), x + 5, base), fill=(90, 90, 95, 255))
                d.rectangle((x + 29, y(0.21), x + 31, base), fill=(90, 90, 95, 255))
                d.rectangle((x + 9, y(0.38), x + 25, y(0.25)), fill=(20, 20, 25, 255))
                d.rectangle((x + 11, y(0.36), x + 23, y(0.27)), fill=rgba(jitter((80, 170, 230), rng, 40)))
                if rng.random() < 0.6:
                    d.rectangle((x + 12, y(0.3), x + 22, base), fill=(30, 30, 35, 255))  # a chair
        elif choice == 2:  # cubicle partitions
            for x in range(0, F, 42):
                d.rectangle((x, y(0.34), x + 38, base), fill=rgba(jitter((110, 120, 135), rng, 15)))
                d.rectangle((x, y(0.34), x + 38, y(0.32)), fill=(70, 70, 75, 255))
        else:  # a meeting table
            box3(d, 14, y(0.26), 114, y(0.22), jitter((90, 70, 50), rng, 20))
            for cx in range(18, 110, 18):
                d.rectangle((cx, y(0.36), cx + 10, base), fill=(25, 25, 30, 255))
    elif room == "shop":
        if choice < 2:
            counter = jitter((150, 40, 40), rng, 60)
            x = rng.randint(10, 60)
            box3(d, x, y(0.28), x + 56, base, counter)
            d.rectangle((x + 20, y(0.36), x + 34, y(0.28)), fill=(30, 30, 30, 255))
        elif choice == 2:  # shelf islands
            for x in range(6, F - 30, 46):
                d.rectangle((x, y(0.4), x + 34, base), fill=(110, 100, 90, 255))
                for row in (0.08, 0.2, 0.32):
                    for xx in range(x + 2, x + 32, 5):
                        d.rectangle((xx, y(row + 0.07), xx + 3, y(row)), fill=rgba(bright(rng)))
        else:  # mannequins
            for x in range(14, F - 14, 34):
                cloth = bright(rng)
                d.ellipse((x - 4, y(0.68), x + 4, y(0.6)), fill=(220, 210, 200, 255))
                d.rectangle((x - 7, y(0.6), x + 7, y(0.3)), fill=rgba(cloth))
                d.rectangle((x - 1, y(0.3), x + 1, base), fill=(60, 60, 60, 255))
    elif room == "leisure":
        if choice < 2:  # arcade cabinets
            for i in range(rng.randint(2, 4)):
                x = 4 + i * 31
                body = jitter((40, 30, 60), rng, 25)
                box3(d, x, y(0.55), x + 24, base, body)
                d.rectangle((x + 3, y(0.5), x + 21, y(0.36)), fill=rgba(jitter((60, 230, 220), rng, 80)))
        elif choice == 2:  # a bar counter and stools
            box3(d, 0, y(0.3), F - 1, base, jitter((90, 50, 30), rng, 20))
            for x in range(8, F - 8, 22):
                d.rectangle((x, y(0.24), x + 10, y(0.22)), fill=(180, 30, 40, 255))
            for x in range(6, F - 6, 6):
                d.rectangle((x, y(0.55), x + 3, y(0.42)), fill=rgba(bright(rng)))  # bottles
        else:  # cafe tables
            for x in range(6, F - 20, 40):
                d.ellipse((x, y(0.28), x + 26, y(0.24)), fill=rgba(jitter((200, 200, 200), rng, 20)))
                d.rectangle((x + 12, y(0.25), x + 14, base), fill=(50, 50, 50, 255))
    else:  # empty: boxes, a ladder, or nothing
        if choice < 2:
            for _ in range(rng.randint(1, 4)):
                x = rng.randint(0, F - 30)
                h = rng.uniform(0.1, 0.25)
                box3(d, x, y(h), x + rng.randint(14, 30), base, jitter((170, 130, 80), rng, 20))
        elif choice == 2:
            x = rng.randint(20, 90)
            d.line((x, base, x + 12, y(0.7)), fill=(160, 160, 150, 255), width=2)
            d.line((x + 18, base, x + 12, y(0.7)), fill=(160, 160, 150, 255), width=2)
    img.paste(layer, origin)


# ------------------------------------------------------ floors and ceilings

FLOORS = {
    "home": [("planks", (120, 82, 52)), ("carpet", (140, 60, 50)), ("planks", (170, 130, 90)), ("tiles", (180, 170, 150))],
    "dorm": [("tiles", (110, 112, 115)), ("planks", (110, 80, 60))],
    "office": [("carpet", (70, 80, 95)), ("carpet", (90, 90, 85)), ("tiles", (150, 150, 150))],
    "shop": [("tiles", (175, 170, 160)), ("tiles", (60, 60, 60)), ("planks", (150, 110, 70))],
    "leisure": [("carpet", (50, 25, 45)), ("tiles", (30, 30, 35)), ("planks", (70, 40, 30))],
    "empty": [("concrete", (95, 93, 90))],
}
LAMPS = {
    "home": ["bulb", "bulb", "panel"], "dorm": ["panel", "bulb"], "office": ["panel", "tubes"],
    "shop": ["panel", "tubes"], "leisure": ["neon", "bulb", "neon"], "empty": ["none", "bulb"],
}


def floor_face(draw, image, box, kind, color, rng):
    x0, y0, x1, y1 = box
    draw.rectangle(box, fill=color)
    if kind == "planks":
        for i in range(0, F, rng.choice([8, 12, 16])):
            draw.line((x0 + i, y0, x0 + i, y1), fill=shade(color, 0.8))
    elif kind == "tiles":
        step = rng.choice([16, 21, 32])
        for i in range(0, F, step):
            draw.line((x0 + i, y0, x0 + i, y1), fill=shade(color, 0.85))
            draw.line((x0, y0 + i, x1, y0 + i), fill=shade(color, 0.85))
    else:
        for _ in range(400):
            draw.point((rng.randint(x0, x1), rng.randint(y0, y1)), fill=shade(color, rng.uniform(0.85, 1.15)))
    if rng.random() < 0.3 and kind != "concrete":  # a rug
        draw.rectangle((x0 + 30, y0 + 40, x1 - 30, y1 - 30), fill=jitter(bright(rng), rng, 0))
    # Darker toward the back (the top of the face).
    shade_rows(image, box, lambda t: 0.7 + 0.3 * t)


def ceiling_face(draw, box, color, lamp):
    x0, y0, x1, y1 = box
    draw.rectangle(box, fill=color)
    cx = (x0 + x1) // 2
    if lamp == "panel":
        draw.rectangle((cx - 30, y0 + 40, cx + 30, y0 + 70), fill=(250, 248, 235))
    elif lamp == "tubes":
        for yy in (y0 + 30, y0 + 70, y0 + 105):
            draw.rectangle((x0 + 10, yy, x1 - 10, yy + 4), fill=(245, 250, 255))
    elif lamp == "bulb":
        draw.ellipse((cx - 8, y0 + 56, cx + 8, y0 + 72), fill=(255, 230, 170))
    elif lamp == "neon":
        draw.rectangle((x0 + 10, y0 + 60, x1 - 10, y0 + 64), fill=(255, 60, 200))


# ---------------------------------------------------------- corner glazing

BLINDS = {"home": 0.3, "dorm": 0.3, "office": 0.6, "shop": 0.15, "leisure": 0.2, "empty": 0.0}


def glazing(image, box, room, rng):
    """The next wall's glass from inside: the street through it, mullions, the
    slab under it and the ceiling's edge over it, blinds let down in some."""
    x0, y0, x1, y1 = box
    layer = Image.new("RGBA", (F, F), (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)
    # The street, alpha 0: dusk sky over the far side's towers and their windows.
    for y in range(F):
        t = y / (F - 1)
        sky = (int(70 - 35 * t), int(85 - 40 * t), int(115 - 55 * t), 0)
        d.line((0, y, F - 1, y), fill=sky)
    x = 0
    while x < F:
        w = rng.randint(14, 34)
        top = rng.randint(4, int(F * 0.45))
        tower = jitter((38, 40, 48), rng, 10)
        d.rectangle((x, top, x + w - 2, F - 1), fill=tower + (0,))
        for wy in range(top + 4, F - 4, 6):
            for wx in range(x + 2, x + w - 4, 5):
                if rng.random() < 0.3:
                    lit = rng.choice([(230, 200, 140), (200, 220, 240), (240, 180, 110)])
                    d.rectangle((wx, wy, wx + 2, wy + 2), fill=lit + (0,))
        x += w
    # Indoors, alpha 255: the slab and a low upstand, the ceiling's edge, and
    # mullions every 3 m or so (a hall is about 6.4 m deep: two bays a face).
    steel = jitter((45, 48, 52), rng, 8)
    d.rectangle((0, F - 14, F - 1, F - 1), fill=shade(steel, 1.3) + (255,))
    d.rectangle((0, 0, F - 1, 8), fill=shade(steel, 1.6) + (255,))
    for mx in (0, F // 2, F - 3):
        d.rectangle((mx, 0, mx + 2, F - 1), fill=steel + (255,))
    if rng.random() < BLINDS[room]:
        color = jitter(rng.choice([(205, 205, 200), (190, 180, 160), (110, 112, 118)]), rng, 10)
        down = rng.randint(int(F * 0.2), int(F * 0.85))
        for y in range(9, down, 4):
            d.rectangle((0, y, F - 1, y + 2), fill=color + (255,))
    image.paste(layer, (x0, y0))


# --------------------------------------------------------------- the atlas

def side_wall(draw, image, box, kind, color, rng):
    """A side wall, lighter at the window (left) than at the back (right)."""
    x0, y0, x1, y1 = box
    finish(draw, box, kind, color, rng)
    roll = rng.random()
    if roll < 0.45:
        dx = x0 + int(F * rng.uniform(0.45, 0.7))
        draw.rectangle((dx, y0 + int(F * 0.28), dx + int(F * 0.22), y1), fill=shade(color, 0.45))
    elif roll < 0.7:
        picture(draw, x0 + rng.randint(20, 80), y0 + rng.randint(25, 45), rng.randint(14, 30), rng.randint(12, 22), rng)
    shade_columns(image, box, lambda t: 0.95 - 0.35 * t)


def main():
    img = Image.new("RGBA", (VARIANTS * 4 * F, len(ROOMS) * 2 * F), (0, 0, 0, 255))
    draw = ImageDraw.Draw(img)
    for row, room in enumerate(ROOMS):
        for variant in range(VARIANTS):
            rng = random.Random(row * 1009 + variant * 31 + 5)
            ox, oy = variant * 4 * F, row * 2 * F

            def face(c, r):
                return (ox + c * F, oy + r * F, ox + c * F + F - 1, oy + r * F + F - 1)

            color = jitter(rng.choice(WALLS[room]), rng, 18)
            kind = rng.choice(FINISHES[room])
            finish(draw, face(0, 0), kind, color, rng)
            back_details(draw, face(0, 0), room, rng)
            # Shadowed under the ceiling and over the floor only, so it tiles.
            shade_rows(img, face(0, 0), lambda t: 0.82 + 0.13 * min(1.0, min(t, 1.0 - t) * 8.0))
            side_wall(draw, img, face(1, 0), kind, color, rng)
            side_wall(draw, img, face(2, 0), kind, color, rng)
            floor_kind, floor_color = rng.choice(FLOORS[room])
            floor_face(draw, img, face(0, 1), floor_kind, jitter(floor_color, rng, 15), rng)
            ceiling = jitter((215, 212, 205) if room not in ("leisure", "empty") else (60, 55, 60), rng, 15)
            ceiling_face(draw, face(1, 1), ceiling, rng.choice(LAMPS[room]))
            draw.rectangle(face(2, 1), fill=(0, 0, 0, 0))
            furniture(img, (ox + 2 * F, oy + F), room, rng)
            # Its own stream, so the rooms drawn before it stay as they were.
            glazing(img, face(3, 0), room, random.Random(row * 1009 + variant * 31 + 77))
            draw.rectangle(face(3, 1), fill=(0, 0, 0, 0))
    OUT.parent.mkdir(parents=True, exist_ok=True)
    img.save(OUT)
    print(f"wrote {OUT} ({img.width}x{img.height})")


if __name__ == "__main__":
    main()
