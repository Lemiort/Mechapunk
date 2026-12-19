"""Draws the sign posters of the city's ads (assets/textures/ads/*.png).

Placeholder artwork drawn in code for the PieceKind::Sign pieces - the
rooftop billboards, the panels on the beacon beams, the blade signs and the
storefront and factory bands (app/SignAds.cpp, task AG): brands of the
Ozon671 universe - Brepsi the soda from Тихий Дэн (its standard and its merch
flavour), the Колхоз vodka and the Тихий Дэн audiobook itself. Each artwork
comes in four shapes matching the pieces' faces - blade (tall and narrow),
panel (about 4:5), board (about 2.5:1) and band (a strip) - so a poster fills
its sign whatever the sign's proportions. Real artwork replaces these files
later in the same layout.

    python scripts/make_ad_textures.py
"""

import math
import pathlib
import random

from PIL import Image, ImageDraw, ImageFont

ROOT = pathlib.Path(__file__).resolve().parent.parent
OUT = ROOT / "assets" / "textures" / "ads"
BORDER = 12
FRAME = (16, 19, 24)  # the frame's colour round every poster

# The four shapes, in the order SignAds.hpp names them (blade, panel, board,
# band), each its canvas in pixels.
CLASSES = (("blade", 512, 1024), ("panel", 640, 800), ("board", 1000, 400),
           ("band", 2048, 256))


def clamp(c):
    return max(0, min(255, int(c)))


def shade(color, k):
    return tuple(clamp(c * k) for c in color[:3])


def font(size):
    """Roboto from the game's own fonts (it carries Cyrillic); a Windows
    bold face as a fallback; the default bitmap font last of all."""
    for path in (ROOT / "assets" / "fonts" / "Roboto-Medium.ttf",
                 pathlib.Path("C:/Windows/Fonts/arialbd.ttf")):
        if path.exists():
            return ImageFont.truetype(str(path), size)
    return ImageFont.load_default(size)


def text(draw, pos, s, fnt, fill, anchor="mm", shadow=None):
    x, y = pos
    if shadow is not None:
        draw.text((x + 3, y + 3), s, font=fnt, fill=shadow, anchor=anchor)
    draw.text((x, y), s, font=fnt, fill=fill, anchor=anchor)


def grain(img, draw, rng, w, h, count=900, k=0.92):
    """A little dust so the flats do not read as plain vector art."""
    for _ in range(count):
        x = rng.randint(4, w - 5)
        y = rng.randint(4, h - 5)
        draw.point((x, y), fill=shade((200, 200, 200), rng.uniform(0.2, k)))


def wave(draw, box, color, thickness, amp=16, cycles=2.0, phase=0.0):
    """A band along a sine curve across the box, from left to right."""
    x0, y, x1, _ = box
    n = 96
    points = []
    for i in range(n + 1):
        t = i / n
        points.append((x0 + t * (x1 - x0),
                       y + math.sin(2 * math.pi * cycles * t + phase) * amp))
    draw.line(points, fill=color, width=thickness, joint="curve")


def can(draw, cx, cy, w, h, body, accent, word):
    """A soda can: silver rims, its body colour between, an accent wave and
    the brand's first letter on a roundel."""
    x0, y0, x1, y1 = cx - w // 2, cy - h // 2, cx + w // 2, cy + h // 2
    draw.rounded_rectangle((x0, y0, x1, y1), radius=14, fill=body)
    # Silver at the top and the bottom, the body showing between them.
    draw.rounded_rectangle((x0, y0, x1, y0 + h // 7), radius=14, fill=(196, 200, 208))
    draw.rectangle((x0, y0 + h // 14, x1, y0 + h // 7), fill=(196, 200, 208))
    draw.rounded_rectangle((x0, y1 - h // 7, x1, y1), radius=14, fill=(170, 174, 182))
    draw.rectangle((x0, y1 - h // 7, x1, y1 - h // 14), fill=(170, 174, 182))
    # A highlight down one side, as on brushed metal.
    draw.rectangle((x0 + w // 6, y0 + h // 7, x0 + w // 4, y1 - h // 7),
                   fill=shade(body, 1.25))
    wave(draw, (x0, cy + h // 12, x1, 0), (245, 247, 250), h // 14, amp=h // 22,
         cycles=1.2)
    draw.ellipse((cx - w // 5, cy - h // 4, cx + w // 5, cy - h // 4 + w // 2.5),
                 fill=(245, 247, 250))
    text(draw, (cx, cy - h // 4 + w // 5), word, font(max(18, w // 3)), accent,
         anchor="mm")


def pineapple(draw, cx, cy, r, rng):
    """A pineapple slice: a yellow disc with its eyes, a green crown."""
    draw.ellipse((cx - r, cy - r, cx + r, cy + r), fill=(255, 210, 63),
                 outline=(214, 168, 30), width=3)
    for i in range(-2, 3):
        draw.line((cx - r + 6, cy + i * r // 3, cx + r - 6, cy + i * r // 3),
                  fill=(232, 186, 45), width=2)
    for leaf in (-1, 0, 1):
        draw.polygon([(cx + leaf * r // 3, cy - r), (cx + leaf * r // 2, cy - r - r // 2),
                      (cx + leaf * r // 3 + r // 4, cy - r)],
                     fill=(96, 176, 72))


def wheat(draw, x, y, h, rng, color=(176, 142, 60)):
    """An ear of wheat: a stem and grains set along it, leaning outward."""
    draw.line((x, y, x + 14, y - h), fill=color, width=4)
    for i in range(7):
        t = 0.25 + 0.75 * i / 6
        gx, gy = x + 14 * t, y - h * t
        for side in (-1, 1):
            draw.ellipse((gx + side * 4 - 5, gy - 10, gx + side * 4 + 5, gy + 6),
                         fill=color)


def sizes(w, h):
    """The type sizes of a poster: the title against both sides, the rest
    against the title."""
    ts = max(18, min(w // 8, h // 4))
    return ts, max(12, ts // 3), max(10, ts // 4)


# ------------------------------------------------------------------- the ads

def brepsi(w, h):
    """Brepsi, the standard: strawberry, lemon and mint (Тихий Дэн)."""
    rng = random.Random(671)
    img = Image.new("RGB", (w, h), (206, 16, 52))
    draw = ImageDraw.Draw(img)
    # Lighter wedges from the middle, as a poster's burst.
    cx, cy, big = w // 2, h // 2, w + h
    for a in range(0, 360, 30):
        rad = math.radians(a)
        draw.polygon([(cx, cy),
                      (cx + big * math.cos(rad - 0.13), cy + big * math.sin(rad - 0.13)),
                      (cx + big * math.cos(rad + 0.13), cy + big * math.sin(rad + 0.13))],
                     fill=(222, 30, 66))
    wave(draw, (0, int(h * 0.64), w, 0), (30, 87, 168), max(2, h // 20),
         amp=max(4, h // 23), cycles=1.6)
    wave(draw, (0, int(h * 0.72), w, 0), (245, 247, 250), max(3, h // 13),
         amp=max(4, h // 23), cycles=1.6, phase=0.5)
    # The can stands to the right on a wide poster, below the words on a
    # tall one; the words stack at the top on a tall poster, left on a wide.
    ts, ss, tg = sizes(w, h)
    cw = max(36, min(w // 7, h // 4))
    tall = h > w
    ccx, ccy = (w // 2, int(h * 0.62)) if tall else (w - cw, int(h * 0.5))
    can(draw, ccx, ccy, cw, cw * 2, (206, 16, 52), (150, 10, 40), "Б")
    if tall:
        text(draw, (w // 2, int(h * 0.09)), "БРЕПСИ", font(ts), (255, 255, 255),
             anchor="mm", shadow=(120, 8, 32))
        text(draw, (w // 2, int(h * 0.09) + ts), "КЛУБНИКА · ЛИМОН · МЯТА",
             font(ss), (255, 214, 220), anchor="mm")
        text(draw, (w // 2, int(h * 0.95)), "СВЕЖЕСТЬ ПО-ОЗОНСКИ", font(tg),
             (255, 190, 200), anchor="mm")
    else:
        text(draw, (int(w * 0.06), int(h * 0.26)), "БРЕПСИ", font(ts),
             (255, 255, 255), anchor="lm", shadow=(120, 8, 32))
        text(draw, (int(w * 0.06), int(h * 0.48)), "КЛУБНИКА · ЛИМОН · МЯТА",
             font(ss), (255, 214, 220), anchor="lm")
        text(draw, (int(w * 0.06), int(h * 0.86)), "СВЕЖЕСТЬ ПО-ОЗОНСКИ",
             font(tg), (255, 190, 200), anchor="lm")
    text(draw, (w - 24, 26), "ОЗОН-671", font(tg), (255, 190, 200), anchor="rm")
    grain(img, draw, rng, w, h)
    return img


def brepsi_merch(w, h):
    """Brepsi's merch flavour: raspberry and pineapple, a limited series."""
    rng = random.Random(672)
    img = Image.new("RGB", (w, h), (46, 10, 58))
    draw = ImageDraw.Draw(img)
    # A pink diagonal over the plum, and pineapple slices scattered on it.
    draw.polygon([(0, h), (0, int(h * 0.63)), (w, int(h * 0.18)), (w, h)],
                 fill=(198, 24, 108))
    pr = max(14, min(w, h) // 11)
    for fx, fy in ((0.14, 0.78), (0.32, 0.90), (0.88, 0.24), (0.74, 0.10)):
        pineapple(draw, int(w * fx), int(h * fy), pr, rng)
    for _ in range(26):  # raspberries: clusters of small dots
        rx, ry = rng.randint(20, w - 21), rng.randint(20, h - 21)
        for dx, dy in ((0, 0), (9, 4), (-8, 6), (2, 12), (12, 14)):
            draw.ellipse((rx + dx - 5, ry + dy - 5, rx + dx + 5, ry + dy + 5),
                         fill=(232, 62, 142))
    ts, ss, tg = sizes(w, h)
    cw = max(36, min(w // 7, h // 4))
    tall = h > w
    ccx, ccy = (w // 2, int(h * 0.70)) if tall else (w - cw, int(h * 0.55))
    can(draw, ccx, ccy, cw, cw * 2, (255, 46, 136), (150, 12, 80), "Б")
    # The flavour on a yellow pill under the wordmark.
    if tall:
        text(draw, (w // 2, int(h * 0.09)), "БРЕПСИ", font(ts), (255, 255, 255),
             anchor="mm", shadow=(90, 6, 60))
        pill = (int(w * 0.08), int(h * 0.15), int(w * 0.92), int(h * 0.22))
    else:
        text(draw, (int(w * 0.06), int(h * 0.22)), "БРЕПСИ", font(ts),
             (255, 255, 255), anchor="lm", shadow=(90, 6, 60))
        pill = (int(w * 0.06), int(h * 0.42), int(w * 0.46), int(h * 0.58))
    draw.rounded_rectangle(pill, radius=12, fill=(255, 210, 63))
    text(draw, ((pill[0] + pill[2]) // 2, (pill[1] + pill[3]) // 2),
         "МАЛИНА · АНАНАС", font(ss), (46, 10, 58), anchor="mm")
    if tall:
        text(draw, (w // 2, int(h * 0.28)), "ЛИМИТИРОВАННАЯ СЕРИЯ", font(tg),
             (255, 190, 226), anchor="mm")
    else:
        text(draw, (int(w * 0.06), int(h * 0.72)), "ЛИМИТИРОВАННАЯ СЕРИЯ",
             font(tg), (255, 190, 226), anchor="lm")
    text(draw, (w - 24, 26), "МЕРЧ", font(tg), (255, 210, 63), anchor="rm")
    grain(img, draw, rng, w, h)
    return img


def kolhoz(w, h):
    """The Колхоз vodka: cream, gold rules and wheat, nothing else."""
    rng = random.Random(673)
    img = Image.new("RGB", (w, h), (240, 234, 214))
    draw = ImageDraw.Draw(img)
    gold = (176, 142, 60)
    inset = max(8, min(w, h) // 32)
    draw.rectangle((inset, inset, w - inset - 1, h - inset - 1), outline=gold,
                   width=4)
    draw.rectangle((inset + 8, inset + 8, w - inset - 9, h - inset - 9),
                   outline=gold, width=2)
    ts, ss, tg = sizes(w, h)
    wh = max(20, h // 4)  # the wheat at the bottom corners
    base = h - inset - 10
    wheat(draw, int(w * 0.08), base, wh, rng)
    wheat(draw, int(w * 0.13), base + 6, wh * 3 // 4, rng)
    wheat(draw, w - int(w * 0.08), base, wh, rng)
    wheat(draw, w - int(w * 0.13), base + 6, wh * 3 // 4, rng)
    text(draw, (w // 2, int(h * 0.32)), "КОЛХОЗ", font(ts), (30, 26, 16),
         anchor="mm", shadow=shade(gold, 0.9))
    text(draw, (w // 2, int(h * 0.55)), "ВОДКА ВЫСШЕЙ ПРОБЫ", font(ss),
         (90, 70, 30), anchor="mm")
    text(draw, (w // 2, int(h * 0.72)), "ЗАО «КОЛХОЗ» ПРЕДСТАВЛЯЕТ", font(tg),
         (120, 100, 60), anchor="mm")
    text(draw, (w // 2, int(h * 0.84)), "•  ЗАВОД №671  •", font(tg), gold,
         anchor="mm")
    grain(img, draw, rng, w, h, count=500)
    return img


def tikhii_den(w, h):
    """The Тихий Дэн audiobook: a night sky, headphones, an invitation."""
    rng = random.Random(674)
    img = Image.new("RGB", (w, h), (18, 18, 48))
    draw = ImageDraw.Draw(img)
    # Bands of night, lighter toward the horizon.
    for i in range(8):
        t = i / 7
        band = tuple(clamp(c * (0.75 + 0.55 * t)) for c in (30, 30, 74))
        draw.rectangle((0, i * h // 8, w, (i + 1) * h // 8), fill=band)
    for _ in range(130):  # stars
        sx, sy = rng.randint(4, w - 5), rng.randint(4, h - 5)
        r = rng.choice((1, 1, 2))
        draw.ellipse((sx - r, sy - r, sx + r, sy + r),
                     fill=rng.choice(((235, 238, 250), (180, 195, 235),
                                      (250, 240, 200))))
    # A crescent moon: a pale disc with the night over part of it.
    mr = max(12, min(w, h) // 9)
    mx, my = w - mr * 2, int(mr * 1.2)
    draw.ellipse((mx, my, mx + mr * 2, my + mr * 2), fill=(240, 230, 180))
    draw.ellipse((mx + mr // 3, my - mr // 3, mx + mr + mr // 3, my + mr + mr // 3),
                 fill=(24, 24, 58))
    # Headphones over the wordmark.
    ts, ss, tg = sizes(w, h)
    cyan = (80, 220, 255)
    rr = max(16, min(ts, h // 4))
    hx, hy = w // 2, int(h * (0.30 if h > w else 0.26))
    draw.arc((hx - rr, hy - rr, hx + rr, hy + rr), start=180, end=360,
             fill=cyan, width=max(3, rr // 5))
    cupw, cuph = max(8, rr // 2), max(14, rr)
    draw.rounded_rectangle((hx - rr - 2, hy + rr // 5, hx - rr - 2 + cupw,
                            hy + rr // 5 + cuph), radius=cupw // 3, fill=cyan)
    draw.rounded_rectangle((hx + rr + 2 - cupw, hy + rr // 5, hx + rr + 2,
                            hy + rr // 5 + cuph), radius=cupw // 3, fill=cyan)
    wy = int(h * (0.58 if h > w else 0.62))
    text(draw, (w // 2, wy), "ТИХИЙ ДЭН", font(ts), (255, 255, 255),
         anchor="mm", shadow=(20, 60, 110))
    text(draw, (w // 2, wy + int(ts * 0.85)), "АУДИОКНИГА · СЛУШАЙ БЕСПЛАТНО",
         font(ss), (170, 190, 255), anchor="mm")
    text(draw, (w // 2, wy + int(ts * 1.35)), "КЮНИ РЕКОМЕНДУЕТ", font(tg),
         (120, 220, 160), anchor="mm")
    grain(img, draw, rng, w, h, count=300, k=1.0)
    return img


ARTWORKS = (("brepsi", brepsi), ("brepsi_merch", brepsi_merch),
            ("kolhoz", kolhoz), ("tikhii_den", tikhii_den))


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    for stem, draw_ad in ARTWORKS:
        for cls, w, h in CLASSES:
            img = draw_ad(w, h)
            # The frame last, so no art reaches it.
            ImageDraw.Draw(img).rectangle((0, 0, w - 1, h - 1), outline=FRAME,
                                          width=BORDER)
            img.save(OUT / f"{stem}_{cls}.png")
            print(f"wrote {stem}_{cls}.png ({w}x{h})")


if __name__ == "__main__":
    main()
