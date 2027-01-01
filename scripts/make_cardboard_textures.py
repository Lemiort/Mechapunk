"""Draws the cardboard texture set (assets/textures/pbr/cardboard_*): no scan of plain
cardboard is free to use, so it is made here, the same on every run.

Half a meter of corrugated board, its flutes upright: a faint ridge every 7.8 mm, paper
fibres of a few millimetres and the blotches that handling leaves. The pattern only adds
grain under the game's own colour, so the picture is a pale brown around its mean.

Run: uv run --no-project --with pillow --with numpy python scripts/make_cardboard_textures.py
REQ-360"""
import pathlib

import numpy as np
from PIL import Image

PBR = pathlib.Path(__file__).resolve().parent.parent / "assets" / "textures" / "pbr"
SEED = 360
SIZE = 1024
FLUTES = 64      # across the tile
FIBRES = 26000


def noise(rng, across, down):
    """Seamless noise in [-1, 1]: waves of whole periods, random in phase, no finer than given."""
    spectrum = np.fft.fft2(rng.standard_normal((SIZE, SIZE)))
    v = np.fft.fftfreq(SIZE)[:, None] * SIZE
    u = np.fft.fftfreq(SIZE)[None, :] * SIZE
    field = np.fft.ifft2(spectrum * np.exp(-((u / across) ** 2 + (v / down) ** 2))).real
    return np.clip(field / (2.5 * field.std()), -1.0, 1.0)


def fibres(rng):
    """Short strokes, light and dark, lying any way but mostly along the flutes."""
    field = np.zeros((SIZE, SIZE))
    x, y = rng.random(FIBRES) * SIZE, rng.random(FIBRES) * SIZE
    angle = rng.normal(np.pi / 2, 0.6, FIBRES)
    length = rng.integers(4, 15, FIBRES)
    tone = rng.choice([-1.0, 0.7], FIBRES) * rng.random(FIBRES)
    for step in range(15):
        on = length > step
        column = (x + np.cos(angle) * step).astype(int)[on] % SIZE
        row = (y + np.sin(angle) * step).astype(int)[on] % SIZE
        np.add.at(field, (row, column), tone[on])
    return np.clip(field, -1.5, 1.5)


def save(name, channels):
    image = np.clip(np.stack(channels, axis=-1) * 255.0 + 0.5, 0, 255).astype(np.uint8)
    Image.fromarray(image).save(PBR / f"cardboard_{name}.jpg", quality=90)


def main():
    rng = np.random.default_rng(SEED)
    flute = np.cos(np.arange(SIZE) / SIZE * FLUTES * 2.0 * np.pi)[None, :]
    # No flute is pressed quite as deep as its neighbour.
    ridge = flute * (0.75 + 0.25 * noise(rng, 24, 5))
    blotch = 0.6 * noise(rng, 5, 5) + 0.4 * noise(rng, 18, 14)
    pulp = noise(rng, 220, 160)
    strand = fibres(rng)

    light = 1.0 + 0.035 * ridge + 0.09 * blotch + 0.035 * pulp + 0.07 * strand
    save("diff", [0.70 * light, 0.56 * light ** 1.08, 0.40 * light ** 1.2])

    height = 0.55 * ridge + 0.10 * pulp + 0.08 * strand
    slope_x = (np.roll(height, -1, 1) - np.roll(height, 1, 1)) * 0.35
    slope_y = (np.roll(height, 1, 0) - np.roll(height, -1, 0)) * 0.35
    length = np.sqrt(slope_x ** 2 + slope_y ** 2 + 1.0)
    save("nor_gl", [0.5 - 0.5 * slope_x / length, 0.5 - 0.5 * slope_y / length, 0.5 + 0.5 / length])

    rough = 0.85 - 0.05 * blotch + 0.03 * pulp
    save("arm", [np.clip(0.97 + 0.03 * ridge, 0.0, 1.0), rough, np.zeros_like(rough)])


if __name__ == "__main__":
    main()
