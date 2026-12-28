"""Exports the sculta models (assets/forma/*.forma) to the game's OBJ files
(assets/models/deco/*.obj; the metro car's models, named metro_*, to
assets/models/metro/, those of the civic centre, named centre_* and
station_*, to assets/models/centre/, the intercity train's, named intercity_*,
to assets/models/intercity/) with flat face normals (smooth ones for SMOOTH below)
and box-projected UVs.

sculta's OBJ export has positions and faces only. The engine builds tangents
from UVs for its normal mapping, and without UVs the tangents are zero and the
geometry pass normalises a zero vector: the mesh renders black. So every face
gets its own normal (flat, boxy shading) and UVs projected along its main
axis, one unit a meter.

    python scripts/export_forma.py            # every model
    python scripts/export_forma.py bed sofa   # some
"""

import pathlib
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
SCULLA = pathlib.Path("D:/Projects/sculta/target/release/sculta.exe")
SOURCES = ROOT / "assets" / "forma"
MODELS = ROOT / "assets" / "models" / "deco"
METRO = ROOT / "assets" / "models" / "metro"
CENTRE = ROOT / "assets" / "models" / "centre"
INTERCITY = ROOT / "assets" / "models" / "intercity"
FOLDERS = {"metro": METRO, "centre": CENTRE, "station": CENTRE, "intercity": INTERCITY}
# Models shaded smooth: their faces share normals across edges sharper than
# SMOOTH_CREASE degrees apart, so the metro car's rounded roof reads as a
# curve, not as stripes; real corners stay sharp.
SMOOTH = {"metro_body", "metro_mask", "metro_door", "metro_gangway", "sofa_soft",
          "intercity_nose", "intercity_nose_band", "intercity_nose_line", "intercity_lamps", "intercity_middle",
          "intercity_middle_band", "station_ribs", "station_glass", "station_roof", "station_front", "station_rear",
          "station_line"}
SMOOTH_CREASE = 40.0


def target_of(name: str) -> pathlib.Path:
    """The OBJ a model exports to: the metro's and the centre's in their own folders."""
    # REQ-155
    # REQ-303
    # REQ-307
    folder = FOLDERS.get(name.split("_")[0], MODELS)
    folder.mkdir(parents=True, exist_ok=True)
    return folder / f"{name}.obj"


def export(source: pathlib.Path, raw: pathlib.Path) -> None:
    for strict in ("--strict", "--no-strict"):
        result = subprocess.run([str(SCULLA), "eval", strict, "--out", str(raw), str(source)],
                                capture_output=True, text=True, check=False)
        if result.returncode == 0:
            return
        if result.returncode != 3:
            break
    raise RuntimeError(f"{source.name}: {result.stdout}{result.stderr}")


def smooth_normals(vertices, faces, face_normals, crease):
    """Per corner normals: the area-weighted mean of the face normals at the
    corner's point that lie within `crease` degrees of its own face's."""
    import math
    limit = math.cos(math.radians(crease))
    at_point = {}
    weights = []
    for number, face in enumerate(faces):
        a, b, c = (vertices[index - 1] for index in face[:3])
        u = [b[axis] - a[axis] for axis in range(3)]
        w = [c[axis] - a[axis] for axis in range(3)]
        cross = [u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0]]
        weights.append(sum(value * value for value in cross) ** 0.5 * 0.5 * max(len(face) - 2, 1))
        for index in face:
            key = tuple(round(value, 5) for value in vertices[index - 1])
            at_point.setdefault(key, []).append(number)
    corners = []
    for number, face in enumerate(faces):
        own = face_normals[number]
        normals = []
        for index in face:
            key = tuple(round(value, 5) for value in vertices[index - 1])
            total = [0.0, 0.0, 0.0]
            for other in at_point[key]:
                theirs = face_normals[other]
                if sum(own[axis] * theirs[axis] for axis in range(3)) >= limit:
                    for axis in range(3):
                        total[axis] += theirs[axis] * weights[other]
            length = sum(value * value for value in total) ** 0.5
            normals.append([value / length for value in total] if length > 0 else own)
        corners.append(normals)
    return corners


def finish(raw: pathlib.Path, target: pathlib.Path) -> None:
    vertices = []
    faces = []
    for line in raw.read_text().splitlines():
        parts = line.split()
        if not parts:
            continue
        if parts[0] == "v":
            vertices.append(tuple(float(value) for value in parts[1:4]))
        elif parts[0] == "f":
            faces.append([int(token.split("/")[0]) for token in parts[1:]])
    lines = [f"# {target.stem}: exported from assets/forma by scripts/export_forma.py"]
    lines += [f"v {x:.6g} {y:.6g} {z:.6g}" for x, y, z in vertices]
    uvs = []
    normals = []
    out_faces = []
    flat = []
    for face in faces:
        a, b, c = (vertices[index - 1] for index in face[:3])
        u = [b[axis] - a[axis] for axis in range(3)]
        w = [c[axis] - a[axis] for axis in range(3)]
        n = [u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0]]
        length = sum(value * value for value in n) ** 0.5 or 1.0
        flat.append([value / length for value in n])
    smooth = smooth_normals(vertices, faces, flat, SMOOTH_CREASE) if target.stem in SMOOTH else None
    for number, face in enumerate(faces):
        n = flat[number]
        main = max(range(3), key=lambda axis: abs(n[axis]))
        first, second = [axis for axis in range(3) if axis != main]
        corners = []
        for corner, index in enumerate(face):
            point = vertices[index - 1]
            uvs.append((point[first], point[second]))
            normals.append(smooth[number][corner] if smooth else n)
            corners.append(f"{index}/{len(uvs)}/{len(normals)}")
        out_faces.append("f " + " ".join(corners))
    lines += [f"vt {s:.6g} {t:.6g}" for s, t in uvs]
    lines += [f"vn {x:.6g} {y:.6g} {z:.6g}" for x, y, z in normals]
    lines += out_faces
    target.write_text("\n".join(lines) + "\n")


def main() -> int:
    names = sys.argv[1:] or sorted(path.stem for path in SOURCES.glob("*.forma"))
    with tempfile.TemporaryDirectory() as scratch:
        for name in names:
            raw = pathlib.Path(scratch) / f"{name}.obj"
            export(SOURCES / f"{name}.forma", raw)
            finish(raw, target_of(name))
            print(f"{name}: ok")
    return 0


if __name__ == "__main__":
    sys.exit(main())
