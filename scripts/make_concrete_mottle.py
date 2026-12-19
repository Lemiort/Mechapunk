"""Composites large-scale mottling onto the concrete PBR scan (assets/textures/pbr/concrete_*).

Poly Haven's concrete_wall_008 is clean board-formed concrete: its only features
are thin formwork seams and tie holes, which average away when the texture is
minified to a facade's on-screen size (lightness stddev ~1/255 at 64 px) and the
wall renders as one flat colour. The shader (Textured.fsh) divides the texture
by its own mean, so low-frequency mottling survives minification: this script
synthesises seamless value-noise mottling - broad stains, mid patches, fine
grain - under a fixed seed, and modulates the diffuse's lightness (a touch
warm where lighter, cool where darker) and the arm map's roughness, so rain
film breaks up in patches instead of sheeting evenly.

Rerunnable: the base is always the pristine scan, checked by md5 and refetched
when the local file is already mottled, so the output is byte-identical every
run. The normal map is left untouched; the scan's seams and grain stay close up.

    python scripts/make_concrete_mottle.py
"""

import hashlib
import io
import pathlib
import random
import urllib.request

from PIL import Image

ROOT = pathlib.Path(__file__).resolve().parent.parent
PBR = ROOT / "assets" / "textures" / "pbr"
SEED = 671
SIZE = 1024
# The pristine 1k scans this composites onto, and their md5s (Poly Haven's
# files API, concrete_wall_008). A local file whose md5 differs has already
# been mottled, so the base is refetched instead.
BASE_URL = ("https://dl.polyhaven.org/file/ph-assets/Textures/jpg/1k/concrete_wall_008/"
            "concrete_wall_008_{}_1k.jpg")
PRISTINE_MD5 = {"diff": "6a0f87fbfea261d797661c47e05b25ad",
                "arm": "bebc69f0c73d251023abb9cb57545165"}
# Octaves of (cells across the tile, weight): a stain every ~0.5 m, patches
# every ~0.2 m, grain every ~7 cm. Weights sum to 1, so the mottle spans
# [-1, 1] before the amplitudes below scale it.
OCTAVES = ((5, 0.55), (13, 0.30), (41, 0.15))
K_LIGHT = 0.11   # lightness swing on the diffuse, +-11% at full mottle
K_HUE = 0.030    # of that swing leans warm when lighter, cool when darker
K_ROUGH = 0.20   # roughness swing on the arm map's green channel


def clamp(v):
    return 0 if v < 0 else (255 if v > 255 else int(v))


def value_noise(cells, rng):
    """Seamless value noise: a (cells+1)^2 grid whose last row and column copy
    the first, so the bicubic upscale lands equal values on opposite edges."""
    grid = [[rng.random() * 255.0 for _ in range(cells + 1)] for _ in range(cells + 1)]
    for x in range(cells + 1):
        grid[cells][x] = grid[0][x]
    for y in range(cells + 1):
        grid[y][cells] = grid[y][0]
    im = Image.new("L", (cells + 1, cells + 1))
    im.putdata([v for row in grid for v in row])
    return list(im.resize((SIZE, SIZE), Image.BICUBIC).tobytes())


def mottle(rng):
    """The octave sum as a list of floats in [-1, 1], row major."""
    total = [0.0] * (SIZE * SIZE)
    for cells, weight in OCTAVES:
        data = value_noise(cells, rng)
        total = [t + weight * (v / 255.0 - 0.5) * 2.0 for t, v in zip(total, data)]
    return total


def pristine(stem):
    """The untouched scan as RGB: the local file when its md5 still matches,
    else a fresh download verified against the md5."""
    local = (PBR / f"concrete_{stem}.jpg").read_bytes()
    if hashlib.md5(local).hexdigest() == PRISTINE_MD5[stem]:
        return Image.open(io.BytesIO(local)).convert("RGB")
    fetched = urllib.request.urlopen(BASE_URL.format(stem)).read()
    if hashlib.md5(fetched).hexdigest() != PRISTINE_MD5[stem]:
        raise SystemExit(f"pristine {stem} download does not match its md5")
    return Image.open(io.BytesIO(fetched)).convert("RGB")


def minified_stddev(im, px):
    """Lightness stddev after shrinking to the size a facade covers on screen."""
    data = list(im.resize((px, px), Image.LANCZOS).convert("L").tobytes())
    mean = sum(data) / len(data)
    return (sum((v - mean) ** 2 for v in data) / len(data)) ** 0.5


def main():
    rng = random.Random(SEED)
    light = mottle(rng)
    rough = mottle(rng)

    before = pristine("diff")
    print(f"concrete_diff lightness stddev: {minified_stddev(before, 64):.1f} at 64px, "
          f"{minified_stddev(before, 256):.1f} at 256px")

    # Lightness mottle with a warm/cool tilt: lighter patches lean a touch warm,
    # darker ones cool, so the stains read as damp without tinting the whole wall.
    raw = before.tobytes()
    pixels = []
    for i, m in enumerate(light):
        k = 1.0 + K_LIGHT * m
        pixels.append((clamp(raw[3 * i] * (k + K_HUE * m)), clamp(raw[3 * i + 1] * k),
                       clamp(raw[3 * i + 2] * (k - K_HUE * m))))
    diff = Image.new("RGB", (SIZE, SIZE))
    diff.putdata(pixels)
    diff.save(PBR / "concrete_diff.jpg", quality=92, subsampling=0)
    print(f"concrete_diff lightness stddev: {minified_stddev(diff, 64):.1f} at 64px, "
          f"{minified_stddev(diff, 256):.1f} at 256px")

    # Roughness mottle on the arm map's green channel: the same patches run
    # rougher and smoother, so a wet city's reflections break up on them.
    arm_raw = pristine("arm").tobytes()
    arm_pixels = []
    for i, m in enumerate(rough):
        arm_pixels.append((arm_raw[3 * i], clamp(arm_raw[3 * i + 1] * (1.0 + K_ROUGH * m)),
                           arm_raw[3 * i + 2]))
    out = Image.new("RGB", (SIZE, SIZE))
    out.putdata(arm_pixels)
    out.save(PBR / "concrete_arm.jpg", quality=92, subsampling=0)
    print("wrote concrete_diff.jpg and concrete_arm.jpg")


if __name__ == "__main__":
    main()
