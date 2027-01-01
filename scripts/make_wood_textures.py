"""Makes the wood texture set (assets/textures/pbr/wood_*) from a Poly Haven scan, CC0.

The scan, teak_veneer, is a flat sheet photographed close: from the game's camera its grain
fades into one brown. So its swings around the mean colour are made larger; the normal and
the occlusion-roughness-metal maps are the scan's own. Always starts from the scan.

Run: uv run --no-project --with pillow --with numpy python scripts/make_wood_textures.py
REQ-360"""
import io
import pathlib
import urllib.request

import numpy as np
from PIL import Image

PBR = pathlib.Path(__file__).resolve().parent.parent / "assets" / "textures" / "pbr"
URL = "https://dl.polyhaven.org/file/ph-assets/Textures/jpg/1k/teak_veneer/teak_veneer_{}_1k.jpg"
GAIN = 2.2


def fetch(name):
    request = urllib.request.Request(URL.format(name), headers={"User-Agent": "asset-fetch/1.0"})
    with urllib.request.urlopen(request, timeout=60) as reply:
        return reply.read()


def main():
    for name in ("nor_gl", "arm"):
        (PBR / f"wood_{name}.jpg").write_bytes(fetch(name))
    scan = np.asarray(Image.open(io.BytesIO(fetch("diff"))).convert("RGB")).astype(float)
    mean = scan.mean(axis=(0, 1))
    wood = np.clip(mean + (scan - mean) * GAIN, 0, 255)
    Image.fromarray((wood + 0.5).clip(0, 255).astype(np.uint8)).save(PBR / "wood_diff.jpg", quality=90)


if __name__ == "__main__":
    main()
