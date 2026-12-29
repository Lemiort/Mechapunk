# REQ-319
"""Draws the tall halls behind panoramic glass (assets/textures/halls.png).

A row per hall (HallGlass.hpp's HallPicture order: City Hall, mall, cinema,
theater), a column for the hall's middle bay and one for the bays beside it
(mirrored right of the middle), each cell four faces wide and two high as in
the room atlas: back wall, left wall, right wall, a layer near the glass; floor,
ceiling, a layer half way in, a spare face. The layers are transparent where
nothing stands. Side walls run from the window (left) to the back, the floor
and ceiling from the window (bottom) to the back.

    python scripts/make_hall_atlas.py
"""

import math
import pathlib
import random

from PIL import Image, ImageDraw, ImageFont

OUT = pathlib.Path(__file__).resolve().parent.parent / "assets" / "textures" / "halls.png"
F = 256      # texels of a face (kHallFaceTexels)
SS = 4       # drawn this much larger, then averaged
CLEAR = (0, 0, 0, 0)

GOLD = (214, 168, 78)
DARK = (34, 36, 44)
RED = (150, 24, 30)
WARM = (255, 226, 170)


def shade(color, k):
    return tuple(max(0, min(255, int(c * k))) for c in color[:3])


class Face:
    """A face in metres: x from its left, y up from its foot."""

    def __init__(self, width, height, color=CLEAR):
        self.w, self.h = width, height
        self.image = Image.new("RGBA", (F * SS, F * SS), color if len(color) == 4 else color + (255,))
        self.draw = ImageDraw.Draw(self.image)

    def at(self, x, y):
        return (x / self.w * F * SS, (1 - y / self.h) * F * SS)

    def box(self, x0, y0, x1, y1, color):
        a, b = self.at(x0, y1), self.at(x1, y0)
        if b[0] > a[0] and b[1] > a[1]:
            self.draw.rectangle((a, b), fill=color[:3] + (255,))

    def poly(self, points, color):
        self.draw.polygon([self.at(*p) for p in points], fill=color[:3] + (255,))

    def disc(self, x, y, rx, ry, color):
        self.draw.ellipse((self.at(x - rx, y + ry), self.at(x + rx, y - ry)), fill=color[:3] + (255,))

    def line(self, points, width, color):
        """Lines of a width in metres."""
        for (x0, y0), (x1, y1) in zip(points, points[1:]):
            length = max(((x1 - x0) ** 2 + (y1 - y0) ** 2) ** 0.5, 1e-6)
            nx, ny = -(y1 - y0) / length * width / 2, (x1 - x0) / length * width / 2
            self.poly([(x0 + nx, y0 + ny), (x1 + nx, y1 + ny), (x1 - nx, y1 - ny), (x0 - nx, y0 - ny)], color)

    def text(self, x, y, height, words, color):
        """Words about x, standing on y, right way round at the face's shape."""
        font = ImageFont.load_default(200)
        x0, y0, x1, y1 = font.getbbox(words)
        mask = Image.new("L", (x1 - x0, y1 - y0), 0)
        ImageDraw.Draw(mask).text((-x0, -y0), words, font=font, fill=255)
        wide = height * mask.width / mask.height
        size = (int(wide / self.w * F * SS), int(height / self.h * F * SS))
        px, py = self.at(x - wide / 2, y + height)
        self.image.paste(color[:3] + (255,), (int(px), int(py)), mask.resize(size))

    def rail(self, x0, x1, y, color, posts=0.35, height=1.0):
        self.box(x0, y + height - 0.1, x1, y + height, color)
        x = x0
        while x < x1:
            self.box(x, y, x + 0.05, y + height, shade(color, 0.75))
            x += posts

    def fade(self, bottom, top):
        """Darker or lighter up the face, from one factor to the other."""
        ramp = Image.new("RGBA", (1, F * SS))
        for row in range(F * SS):
            t = 1 - row / (F * SS)
            ramp.putpixel((0, row), (0, 0, 0, int(255 * (1 - (bottom + (top - bottom) * t)))))
        shadow = ramp.resize(self.image.size)
        alpha = self.image.getchannel("A")
        self.image = Image.alpha_composite(self.image, shadow)
        self.image.putalpha(alpha)
        self.draw = ImageDraw.Draw(self.image)

    def done(self):
        return self.image.resize((F, F), Image.LANCZOS)


def side_wall(depth, height, color, levels, trim):
    """A long wall from the glass to the back, darker as it goes."""
    face = Face(depth, height, color)
    for x in range(0, int(depth), 3):
        face.box(x + 0.2, 0, x + 0.8, height, shade(color, 1.15))
        face.box(x + 0.8, 0, x + 0.95, height, shade(color, 0.7))
        face.box(x + 1.7, height * 0.18, x + 2.1, height * 0.24, WARM)
    for y in levels:
        face.box(0, y - 0.25, depth, y, trim)
    ramp = Image.new("RGBA", (F * SS, 1))
    for column in range(F * SS):
        ramp.putpixel((column, 0), (0, 0, 0, int(110 * column / (F * SS))))
    face.image = Image.alpha_composite(face.image, ramp.resize(face.image.size))
    return face.done()


def floor(width, depth, light, dark, tile, carpet=None):
    face = Face(width, depth, light)
    for i in range(int(width / tile) + 1):
        for j in range(int(depth / tile) + 1):
            if (i + j) % 2:
                face.box(i * tile, j * tile, (i + 1) * tile, (j + 1) * tile, dark)
    if carpet:
        x0, x1, color = carpet
        face.box(x0 - 0.15, 0, x1 + 0.15, depth, GOLD)
        face.box(x0, 0, x1, depth, color)
    return face.done()


def ceiling(width, depth, color, lamp, step):
    face = Face(width, depth, color)
    columns, rows = max(1, round(width / step)), max(1, round(depth / step))
    for i in range(columns):
        for j in range(rows):
            x, y = i * width / columns, j * depth / rows
            dx, dy = width / columns, depth / rows
            face.box(x + 0.1 * dx, y + 0.1 * dy, x + 0.9 * dx, y + 0.9 * dy, shade(color, 0.75))
            face.box(x + 0.32 * dx, y + 0.32 * dy, x + 0.68 * dx, y + 0.68 * dy, lamp)
    return face.done()


# --------------------------------------------------------------- City Hall

def city_hall(middle):
    w, h, depth = 8.0, 13.5, 14.0
    stone, floors = (186, 178, 164), (3.4, 6.8, 10.2)
    back = Face(w, h, stone)
    if middle:
        for x in (0.0, 7.2):
            back.box(x, 0, x + 0.8, h, shade(stone, 1.12))
            back.box(x + (0.8 if x == 0 else -0.1), 0, x + (0.9 if x == 0 else 0.0), h, shade(stone, 0.7))
        back.box(1.1, 2.4, 6.9, 12.6, shade(DARK, 1.5))
        back.box(1.25, 2.4, 6.75, 12.45, (62, 68, 86))
        for x in (1.5, 5.6):
            back.box(x, 4.4, x + 0.9, 12.0, RED)
            back.box(x, 4.4, x + 0.9, 4.6, GOLD)
            back.disc(x + 0.45, 6.6, 0.28, 0.28, GOLD)
        # The emblem: a robot's head in a gear.
        # Low enough to be seen through the three floors of glass.
        y = 6.6
        for tooth in range(12):
            a = tooth * math.pi / 6
            back.line([(4 + math.cos(a), y + math.sin(a)), (4 + 1.4 * math.cos(a), y + 1.4 * math.sin(a))], 0.3, GOLD)
        back.disc(4, y, 1.15, 1.15, GOLD)
        back.disc(4, y, 0.88, 0.88, (40, 44, 58))
        back.box(3.52, y - 0.4, 4.48, y + 0.45, GOLD)
        back.box(3.66, y, 3.9, y + 0.22, DARK)
        back.box(4.1, y, 4.34, y + 0.22, DARK)
        back.box(3.72, y - 0.26, 4.28, y - 0.17, DARK)
        back.box(3.96, y + 0.45, 4.04, y + 0.7, GOLD)
    else:
        for y in (0.0,) + floors:
            back.box(0, y, w, y + 3.0, shade(stone, 0.5))
            for x in (0.7, 3.2, 5.7):
                back.box(x, y, x + 1.5, y + 2.3, (96, 62, 40))
                back.box(x + 0.15, y + 0.1, x + 1.35, y + 2.15, (244, 206, 140))
                back.box(x + 0.7, y + 0.1, x + 0.8, y + 2.15, (96, 62, 40))
            back.box(0, y + 3.0, w, y + 3.4, stone)
            if y:
                back.rail(0, w, y, GOLD)
        for x in (0.0, 2.45, 4.95, 7.6):
            back.box(x, 0, x + 0.4, h, shade(stone, 1.15))
            back.box(x + 0.4, 0, x + 0.5, h, shade(stone, 0.6))
    back.fade(1.0, 0.8)

    mid = Face(w, h)
    if middle:
        # One wide flight to a landing, and from it two to the sides.
        steps, landing = 12, 2.3
        for step in range(steps):
            y, t = landing * step / steps, step / steps
            half = 2.9 - 0.7 * t
            mid.box(4 - half, y, 4 + half, y + landing / steps, shade(stone, 0.72 if step % 2 else 1.1))
            mid.box(4 - half * 0.55, y, 4 + half * 0.55, y + landing / steps, shade(RED, 0.8 if step % 2 else 1.25))
        for sign in (-1, 1):
            for step in range(9):
                x, y = 4 + sign * (1.9 + step * 0.24), landing + step * 0.13
                mid.box(min(x, x + sign * 0.26), y - 0.45, max(x, x + sign * 0.26), y + 0.13, shade(stone, 0.8 if step % 2 else 1.1))
            mid.line([(4 + sign * 3.0, 0.9), (4 + sign * 2.15, landing + 0.9)], 0.13, GOLD)
            mid.line([(4 + sign * 2.15, landing + 0.9), (4 + sign * 4.0, landing + 2.0)], 0.13, GOLD)
            for post in range(5):
                x = 3.0 - post * 0.21
                mid.box(4 + sign * x - 0.03, landing * post / 5, 4 + sign * x + 0.03, 0.95 + landing * post / 5, GOLD)
            mid.box(4 + sign * 3.05 - 0.16, 0, 4 + sign * 3.05 + 0.16, 1.25, shade(stone, 0.9))
            mid.disc(4 + sign * 3.05, 1.5, 0.26, 0.26, WARM)
    else:
        mid.box(1.2, 0, 7.0, 1.15, (70, 48, 36))
        mid.box(1.1, 1.1, 7.1, 1.22, GOLD)
        for x in (2.0, 4.0, 6.0):
            mid.box(x - 0.03, 1.22, x + 0.03, 1.6, GOLD)
            mid.disc(x, 1.68, 0.2, 0.14, WARM)
            mid.box(x + 0.4, 1.22, x + 0.95, 1.65, (90, 180, 220))

    near = Face(w, h)
    if middle:
        near.box(3.97, 10.6, 4.03, h, DARK)
        for ring, y in ((1.25, 10.4), (0.85, 9.9), (0.45, 9.4)):
            near.box(4 - ring, y, 4 + ring, y + 0.1, GOLD)
            for lamp in range(7):
                x = 4 - ring + 2 * ring * lamp / 6
                near.box(x - 0.05, y + 0.1, x + 0.05, y + 0.42, WARM)
    else:
        near.box(0.0, 0, 0.75, h, shade(stone, 1.05))
        near.box(0.75, 0, 0.9, h, shade(stone, 0.6))
        near.box(0.0, 0, 1.0, 0.6, shade(stone, 0.75))
    wall = side_wall(depth, h, stone, floors, GOLD)
    return (back.done(), wall, wall, near.done(),
            floor(w, depth, (196, 188, 174), (110, 100, 96), 1.0, (2.4, 5.6, RED) if middle else None),
            ceiling(w, depth, (150, 142, 130), WARM, 2.7), mid.done())


# -------------------------------------------------------------------- mall

SHOPS = [("NOVA", (255, 70, 170)), ("VOLT", (80, 220, 255)), ("OPTIX", (255, 200, 60)), ("GEAR", (120, 255, 120)),
         ("SYNTH", (190, 120, 255)), ("KIBO", (255, 120, 60)), ("LUX", (240, 240, 255)), ("ZEN", (90, 255, 210))]


def mall(middle):
    w, h, depth = 15.0, 18.0, 12.0
    pale = (206, 206, 202)
    rng = random.Random(11 if middle else 12)
    back = Face(w, h, shade(pale, 0.8))
    for level in range(4):
        y = level * 4.5
        for shop in range(3):
            x = shop * 5.0
            name, neon = SHOPS[(level * 3 + shop + (0 if middle else 5)) % len(SHOPS)]
            back.box(x + 0.25, y, x + 4.75, y + 3.9, DARK)
            back.box(x + 0.4, y, x + 4.6, y + 2.8, shade(neon, 0.45))
            back.box(x + 0.4, y + 2.2, x + 4.6, y + 2.8, shade(WARM, 0.95))
            for thing in range(9):
                tx = x + 0.55 + thing * 0.45
                tint = tuple(rng.randint(60, 250) for _ in range(3))
                back.box(tx, y + 0.3, tx + 0.32, y + rng.uniform(0.8, 1.9), tint)
            back.box(x + 2.1, y, x + 2.9, y + 2.4, (24, 24, 30))
            if middle:
                back.text(x + 2.5, y + 3.05, 0.65, name, neon)
            else:
                back.box(x + 1.0, y + 3.2, x + 4.0, y + 3.35, neon)
                back.disc(x + 2.5, y + 3.45, 0.35, 0.35, neon)
        back.box(0, y + 4.0, w, y + 4.5, pale)
    back.fade(1.0, 0.9)

    mid = Face(w, h)
    for level in (1, 2, 3):
        # A balcony's edge with its glass rail, open in the middle for escalators.
        y = level * 4.5
        for x0, x1 in (((0, 3.2), (11.8, 15)) if middle else ((0, 15),)):
            mid.box(x0, y - 0.45, x1, y, pale)
            mid.box(x0, y - 0.55, x1, y - 0.45, (255, 90, 180))
            mid.rail(x0, x1, y, (120, 170, 190), posts=0.9)
            for robot in range(int((x1 - x0) / 2.6)):
                x = x0 + 1.0 + robot * 2.6 + rng.uniform(-0.4, 0.4)
                tint = tuple(rng.randint(50, 190) for _ in range(3))
                mid.box(x, y + 1.0, x + 0.42, y + 1.45, tint)
                mid.box(x + 0.09, y + 1.48, x + 0.33, y + 1.78, (170, 176, 186))
    if middle:
        for level in range(3):
            y = level * 4.5
            a, b = (3.0, 12.0) if level % 2 == 0 else (12.0, 3.0)
            mid.line([(a, y + 0.1), (b, y + 4.4)], 0.75, (58, 62, 72))
            mid.line([(a, y + 0.95), (b, y + 5.25)], 0.12, (24, 26, 32))
            mid.line([(a, y + 0.5), (b, y + 4.8)], 0.1, (110, 230, 255))
    else:
        for x in (3.5, 10.5):
            mid.box(x, 0, x + 1.5, 0.7, pale)
            mid.disc(x + 0.75, 1.5, 1.0, 1.0, (56, 128, 62))

    near = Face(w, h)
    for x, y in ((2.2, 13.2), (5.0, 15.0), (7.5, 12.2), (10.2, 14.6), (12.8, 13.0)) if middle else ((4.0, 14.0), (9.0, 12.8), (13.0, 15.0)):
        near.box(x - 0.03, y, x + 0.03, h, DARK)
        near.disc(x, y, 0.55, 0.55, (255, 238, 205))
    wall = side_wall(depth, h, pale, (4.5, 9.0, 13.5), (255, 90, 180))
    return (back.done(), wall, wall, near.done(), floor(w, depth, (214, 212, 206), (176, 176, 178), 1.5),
            ceiling(w, depth, (120, 128, 138), (220, 236, 250), 4.0), mid.done())


# ------------------------------------------------------------------ cinema

def cinema(middle):
    w, h, depth = 12.0, 7.4, 8.0
    plum = (74, 40, 84)
    pink, cyan = (255, 60, 170), (70, 225, 255)
    rng = random.Random(21)
    back = Face(w, h, plum)
    for x in range(0, 12, 2):
        back.box(x, 0, x + 0.08, h, shade(plum, 0.6))
    if middle:
        back.text(6, 4.95, 0.8, "CINEMA", pink)
        back.box(2.2, 4.72, 9.8, 4.8, cyan)
        for x in (0.8, 9.0):
            back.box(x, 0, x + 2.2, 2.9, DARK)
            back.box(x + 0.12, 0, x + 1.05, 2.75, (120, 34, 40))
            back.box(x + 1.15, 0, x + 2.08, 2.75, (120, 34, 40))
            back.box(x + 0.3, 3.1, x + 1.9, 3.6, WARM)
        for i, x in enumerate((3.6, 5.2, 6.8)):
            back.box(x, 2.9, x + 1.4, 4.3, (18, 20, 28))
            for row in range(4):
                back.box(x + 0.12, 3.95 - row * 0.3, x + rng.uniform(0.7, 1.25), 4.1 - row * 0.3, (cyan, WARM, pink)[i])
    else:
        for i in range(4):
            x = 0.6 + i * 2.8
            back.box(x, 1.0, x + 2.0, 4.0, WARM)
            sky = [(30, 60, 140), (150, 40, 50), (24, 100, 96), (190, 110, 30)][i]
            back.box(x + 0.12, 1.12, x + 1.88, 3.88, sky)
            back.disc(x + 1.0, 2.9, 0.55, 0.55, shade(sky, 1.9))
            back.poly([(x + 0.12, 1.12), (x + 0.7, 2.3), (x + 1.1, 1.7), (x + 1.5, 2.6), (x + 1.88, 1.12)], shade(sky, 0.35))
            back.box(x + 0.35, 1.3, x + 1.65, 1.55, (240, 240, 240))
        back.box(0, 4.7, w, 4.82, pink)
        back.box(0, 5.1, w, 5.18, cyan)
    mid = Face(w, h)
    if middle:
        mid.box(2.6, 0, 9.4, 1.15, (52, 28, 62))
        mid.box(2.6, 0.9, 9.4, 1.0, pink)
        mid.box(2.5, 1.12, 9.5, 1.24, (230, 224, 214))
        mid.box(3.0, 1.24, 4.3, 2.7, (190, 40, 40))
        mid.box(3.12, 1.45, 4.18, 2.45, (255, 226, 130))
        for x in (5.4, 7.2):
            mid.box(x, 1.24, x + 0.7, 1.8, (80, 200, 240))
            mid.box(x + 0.85, 1.24, x + 1.3, 1.85, (120, 126, 140))
            mid.box(x + 0.94, 1.9, x + 1.21, 2.22, (190, 196, 206))
    else:
        for x in (1.0, 3.5, 6.0, 8.5, 11.0):
            mid.box(x - 0.05, 0, x + 0.05, 1.0, GOLD)
            mid.disc(x, 1.04, 0.12, 0.12, GOLD)
            if x < 11:
                mid.line([(x, 0.9), (x + 0.8, 0.62), (x + 1.7, 0.62), (x + 2.5, 0.9)], 0.1, RED)
    near = Face(w, h)
    for x in (0.9, 11.1) if middle else (1.5, 4.5, 7.5, 10.5):
        near.box(x - 0.02, 6.1, x + 0.02, h, DARK)
        near.disc(x, 5.95, 0.32, 0.32, pink if int(x) % 2 else cyan)
    wall = side_wall(depth, h, plum, (4.8,), pink)
    return (back.done(), wall, wall, near.done(),
            floor(w, depth, (70, 26, 44), (52, 20, 36), 1.2, (4.4, 7.6, (150, 28, 46)) if middle else None),
            ceiling(w, depth, (44, 32, 56), WARM, 2.0), mid.done())


# ----------------------------------------------------------------- theater

def theater(middle):
    w, h, depth = 12.0, 7.4, 8.0
    cream = (206, 184, 146)
    back = Face(w, h, cream)
    back.box(0, 3.5, w, 3.8, GOLD)
    if middle:
        # Red drapes parted before the doors to the auditorium.
        back.box(3.0, 0, 9.0, 6.9, GOLD)
        back.box(3.25, 0, 8.75, 6.65, (110, 16, 24))
        for fold in range(22):
            back.box(3.25 + fold * 0.25, 0, 3.37 + fold * 0.25, 6.65, (168, 28, 36))
        back.box(4.8, 3.8, 7.2, 6.2, (255, 214, 140))
        back.box(5.0, 3.8, 5.95, 6.0, (110, 62, 36))
        back.box(6.05, 3.8, 7.0, 6.0, (110, 62, 36))
        for x in (0.9, 10.1):
            back.box(x, 4.0, x + 1.0, 6.4, (120, 70, 40))
            back.box(x, 0.0, x + 1.0, 2.5, (120, 70, 40))
    else:
        for x in (1.0, 4.9, 8.8):
            back.box(x, 0, x + 2.2, 3.0, GOLD)
            back.box(x + 0.12, 0, x + 2.08, 2.88, (118, 20, 28))
            for fold in range(8):
                back.box(x + 0.12 + fold * 0.245, 0, x + 0.24 + fold * 0.245, 2.88, (170, 30, 38))
            back.box(x + 0.3, 4.3, x + 1.9, 6.3, GOLD)
            back.box(x + 0.42, 4.42, x + 1.78, 6.18, (70, 86, 92))
            back.disc(x + 1.1, 5.4, 0.4, 0.5, (196, 170, 140))
        for x in (0.45, 4.05, 7.95, 11.55):
            back.box(x - 0.06, 2.0, x + 0.06, 2.4, GOLD)
            back.disc(x, 2.55, 0.2, 0.2, WARM)
    mid = Face(w, h)
    if middle:
        # Two stairs rise from the middle to the balcony at either side.
        for sign in (-1, 1):
            for step in range(16):
                x0, y = 6 + sign * (1.0 + step * 0.27), step * 0.219
                mid.box(min(x0, x0 + sign * 0.29), max(0, y - 0.5), max(x0, x0 + sign * 0.29), y + 0.22,
                        (170, 30, 38) if step % 2 else (130, 20, 28))
            mid.line([(6 + sign * 1.0, 1.1), (6 + sign * 5.3, 4.6)], 0.14, GOLD)
            for post in range(9):
                x, y = 1.0 + post * 0.54, post * 0.438
                mid.box(6 + sign * x - 0.03, y + 0.1, 6 + sign * x + 0.03, y + 1.1, GOLD)
            mid.box(6 + sign * 5.6 - 0.45, 3.2, 6 + sign * 5.6 + 0.45, 3.5, cream)
            mid.box(6 + sign * 0.95 - 0.15, 0, 6 + sign * 0.95 + 0.15, 1.2, GOLD)
            mid.disc(6 + sign * 0.95, 1.45, 0.25, 0.25, WARM)
    else:
        mid.box(0, 3.15, w, 3.5, cream)
        mid.box(0, 3.1, w, 3.2, GOLD)
        mid.rail(0, w, 3.5, GOLD, posts=0.3)
        for x in (2.9, 6.9, 10.9):
            mid.box(x, 0, x + 0.4, 3.15, shade(cream, 1.1))
            mid.box(x + 0.4, 0, x + 0.5, 3.15, shade(cream, 0.6))
    near = Face(w, h)
    for x, size in ((6.0, 1.25),) if middle else ((3.0, 0.8), (9.0, 0.8)):
        near.box(x - 0.03, 5.9, x + 0.03, h, GOLD)
        for tier, y in ((1.0, 5.75), (0.65, 5.4), (0.3, 5.1)):
            near.box(x - size * tier, y, x + size * tier, y + 0.07, GOLD)
            for lamp in range(8):
                lx = x - size * tier + 2 * size * tier * lamp / 7
                near.box(lx - 0.04, y + 0.07, lx + 0.04, y + 0.3, (255, 240, 200))
                near.disc(lx, y - 0.08, 0.05, 0.09, (235, 240, 255))
    wall = side_wall(depth, h, cream, (3.7,), GOLD)
    return (back.done(), wall, wall, near.done(),
            floor(w, depth, (170, 140, 104), (120, 88, 62), 0.8, (4.2, 7.8, (150, 24, 34)) if middle else None),
            ceiling(w, depth, (176, 152, 112), WARM, 3.0), mid.done())


def main():
    rows = [city_hall, mall, cinema, theater]
    image = Image.new("RGBA", (2 * 4 * F, len(rows) * 2 * F), CLEAR)
    places = [(0, 0), (1, 0), (2, 0), (3, 0), (0, 1), (1, 1), (2, 1)]
    for row, hall in enumerate(rows):
        for column, middle in enumerate((True, False)):
            for (x, y), face in zip(places, hall(middle)):
                image.paste(face, ((column * 4 + x) * F, (row * 2 + y) * F))
    image.save(OUT, optimize=True)
    print(f"wrote {OUT} ({image.width}x{image.height})")


if __name__ == "__main__":
    main()
