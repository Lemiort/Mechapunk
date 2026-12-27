# REQ-277 REQ-280
"""Packs the exported robot parts into the game's files.

Reads <source>/parts.json and <source>/<part>/<part>.gltf and writes into
<out> the .mpart files, one picture set for each part with its half-size copy
and catalogue.json, as specs/004-animated-robots/contracts/robot-assets.md
describes. The source is only read. Plain Python with Pillow:

    python scripts/pack_robot_parts.py <source> <out> [--parts A,B,...]
"""
import argparse
import json
import re
import struct
import sys
from multiprocessing import Pool
from pathlib import Path

from PIL import Image

VERSION = 1
LEVELS = 6
BORDER = 8
PATCH = 32
MAPS = ("BaseColor", "Normal", "ORM", "Emissive")
EMPTY = {"BaseColor": (0, 0, 0), "Normal": (128, 128, 255),
         "ORM": (255, 255, 0), "Emissive": (0, 0, 0)}
STYLES = ("Standard", "Heavy", "Light", "Feminine")
FORMATS = {5121: "B", 5123: "H", 5125: "I", 5126: "f"}
WIDTHS = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}


class Gltf:
    def __init__(self, path):
        self.folder = path.parent
        self.json = json.loads(path.read_text(encoding="utf-8"))
        self.buffers = [(self.folder / b["uri"]).read_bytes()
                        for b in self.json["buffers"]]

    def read(self, index):
        """The accessor's elements as tuples."""
        accessor = self.json["accessors"][index]
        view = self.json["bufferViews"][accessor["bufferView"]]
        kind = FORMATS[accessor["componentType"]]
        width = WIDTHS[accessor["type"]]
        size = struct.calcsize(kind) * width
        stride = view.get("byteStride", size)
        start = view.get("byteOffset", 0) + accessor.get("byteOffset", 0)
        data = self.buffers[view["buffer"]]
        rows = [struct.unpack_from(f"<{width}{kind}", data, start + i * stride)
                for i in range(accessor["count"])]
        if accessor.get("normalized"):
            top = {"B": 255, "H": 65535}[kind]
            rows = [tuple(v / top for v in row) for row in rows]
        return rows

    def image(self, texture):
        """The path of the texture reference's picture, or None."""
        if texture is None:
            return None
        source = self.json["textures"][texture["index"]]["source"]
        return self.folder / self.json["images"][source]["uri"]


def textures_of(gltf, material):
    pbr = material.get("pbrMetallicRoughness", {})
    return {"BaseColor": gltf.image(pbr.get("baseColorTexture")),
            "Normal": gltf.image(material.get("normalTexture")),
            "ORM": gltf.image(pbr.get("metallicRoughnessTexture")),
            "Emissive": gltf.image(material.get("emissiveTexture"))}


def emission(material):
    """Linear colour and strength of what the material gives off."""
    strength = material.get("extensions", {}).get(
        "KHR_materials_emissive_strength", {}).get("emissiveStrength", 1.0)
    return material.get("emissiveFactor", [0, 0, 0]), strength


def srgb(value):
    value = min(max(value, 0.0), 1.0)
    value = (value * 12.92 if value <= 0.0031308
             else 1.055 * value ** (1 / 2.4) - 0.055)
    return round(value * 255)


def patch_colours(material, part_strength):
    """A material without pictures, as one colour in each map."""
    pbr = material.get("pbrMetallicRoughness", {})
    base = pbr.get("baseColorFactor", [1, 1, 1, 1])
    factor, strength = emission(material)
    share = strength / part_strength if part_strength else 0.0
    return {"BaseColor": tuple(srgb(c) for c in base[:3]),
            "Normal": EMPTY["Normal"],
            "ORM": (255, round(255 * pbr.get("roughnessFactor", 1.0)),
                    round(255 * pbr.get("metallicFactor", 1.0))),
            "Emissive": tuple(srgb(c * share) for c in factor)}


def with_border(picture):
    """The picture inside a border of its own edge colours."""
    width, height = picture.size
    cell = Image.new("RGB", (width + 2 * BORDER, height + 2 * BORDER))
    xs = ((0, 1, 0, BORDER), (0, width, BORDER, width),
          (width - 1, width, width + BORDER, BORDER))
    ys = ((0, 1, 0, BORDER), (0, height, BORDER, height),
          (height - 1, height, height + BORDER, BORDER))
    for left, right, x, w in xs:
        for top, bottom, y, h in ys:
            piece = picture.crop((left, top, right, bottom))
            cell.paste(piece.resize((w, h), Image.NEAREST), (x, y))
    return cell


class Atlas:
    """Where each level's picture and each one-colour patch sits."""

    def __init__(self, base, patches):
        self.sizes = [max(base >> level, 1) for level in range(LEVELS)]
        self.origins = [(0, 0)]
        top = 0
        for level in range(1, LEVELS):
            self.origins.append((base + 2 * BORDER, top))
            top += self.sizes[level] + 2 * BORDER
        self.patch_x = base + self.sizes[1] + 4 * BORDER
        self.width = self.patch_x + (PATCH if patches else 0)
        self.height = max(base + 2 * BORDER, top, patches * PATCH)

    def uv(self, level, u, v):
        """A level's glTF coordinates as the game's, origin bottom-left."""
        x, y = self.origins[level]
        size = self.sizes[level]
        return ((x + BORDER + u * size) / self.width,
                1.0 - (y + BORDER + v * size) / self.height)

    def patch_uv(self, patch):
        return ((self.patch_x + PATCH / 2) / self.width,
                1.0 - (patch * PATCH + PATCH / 2) / self.height)


def tangent_signs(positions, normals, uvs, triangles):
    """NEE's BitangentSign (ModelLoader.cpp): the last triangle of a vertex
    decides."""
    signs = [1.0] * len(positions)
    for a, b, c in triangles:
        e1 = [positions[b][i] - positions[a][i] for i in range(3)]
        e2 = [positions[c][i] - positions[a][i] for i in range(3)]
        cross = (e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2],
                 e1[0] * e2[1] - e1[1] * e2[0])
        facing = sum(cross[i] * normals[a][i] for i in range(3))
        u1 = (uvs[b][0] - uvs[a][0], uvs[b][1] - uvs[a][1])
        u2 = (uvs[c][0] - uvs[a][0], uvs[c][1] - uvs[a][1])
        area = u1[0] * u2[1] - u1[1] * u2[0]
        sign = -1.0 if facing * area < 0 else 1.0
        signs[a] = signs[b] = signs[c] = sign
    return signs


def pack_part(job):
    source, out, part, joints = job
    name = part["name"]
    fits = [f["fit"] for f in part["fits"]]
    gltf = Gltf(source / name / f"{name}.gltf")
    materials = gltf.json.get("materials", [])
    meshes = {}
    for node in gltf.json["nodes"]:
        if "mesh" not in node:
            continue
        found = re.fullmatch(rf"{re.escape(name)}__(.+)_LOD(\d)",
                             node["name"])
        if not found:
            raise ValueError(f"{name}: unexpected mesh {node['name']}")
        meshes[found[1], int(found[2])] = (
            gltf.json["meshes"][node["mesh"]]["primitives"])
    skin = [gltf.json["nodes"][n]["name"]
            for n in gltf.json["skins"][0]["joints"]]
    remap = [joints.index(n) for n in skin]

    textured = [m for m in materials if any(textures_of(gltf, m).values())]
    plain = [m for m in materials if m not in textured]
    strength = max((emission(m)[1] for m in materials
                    if any(emission(m)[0])), default=0.0)
    with Image.open(textures_of(gltf, textured[0])["BaseColor"]) as first:
        atlas = Atlas(first.width, len(plain))

    levels = []
    shared, indices = [], []
    geometry = [[] for _ in fits]
    for level in range(LEVELS):
        start = len(indices)
        for number, primitive in enumerate(meshes.get((fits[0], level), [])):
            material = materials[primitive["material"]]
            attributes = primitive["attributes"]
            # The fits share their triangles, but the export splits a few
            # vertices differently in each: a shared vertex is one
            # combination of the fits' vertices at a corner.
            others = [meshes[fit, level][number] for fit in fits]
            corners = [[i for (i,) in gltf.read(o["indices"])]
                       for o in others]
            coords = [gltf.read(o["attributes"]["TEXCOORD_0"])
                      for o in others]
            for fit, mine, uv in zip(fits, corners, coords):
                if len(mine) != len(corners[0]) or any(
                        abs(uv[i][c] - coords[0][j][c]) > 1e-3
                        for i, j in zip(mine, corners[0]) for c in (0, 1)):
                    raise ValueError(f"{name}: fit {fit} LOD{level} has "
                                     "other triangles than the first")
            slots = {}
            triangles = [slots.setdefault(key, len(slots))
                         for key in zip(*corners)]
            keys = list(slots)
            uvs = [coords[0][key[0]] for key in keys]
            base = len(shared)
            if material in plain:
                packed = [atlas.patch_uv(plain.index(material))] * len(uvs)
            else:
                stray = max(max(-c, c - 1) for uv in uvs for c in uv)
                if stray > BORDER / atlas.sizes[level]:
                    print(f"  note: {name} LOD{level} has coordinates "
                          f"{stray:.3f} outside its picture")
                packed = [atlas.uv(level, *(min(max(c, 0), 1) for c in uv))
                          for uv in uvs]
            four = gltf.read(attributes["JOINTS_0"])
            weights = gltf.read(attributes["WEIGHTS_0"])
            for uv, key in zip(packed, keys):
                weight = weights[key[0]]
                total = sum(weight)
                shared.append((uv, [remap[j] for j in four[key[0]]],
                               [w / total for w in weight]))
            indices += [base + i for i in triangles]
            faces = list(zip(triangles[0::3], triangles[1::3],
                             triangles[2::3]))
            flipped = [(u, 1.0 - v) for u, v in uvs]
            for slot, other in enumerate(others):
                at = other["attributes"]
                positions, normals, tangents = (
                    [rows[key[slot]] for key in keys]
                    for rows in (gltf.read(at[a]) for a in
                                 ("POSITION", "NORMAL", "TANGENT")))
                signs = tangent_signs(positions, normals, flipped, faces)
                geometry[slot] += [
                    (*p, *n, *t[:3], s) for p, n, t, s in zip(
                        positions, normals, tangents, signs)]
        levels.append((start, len(indices) - start))

    data = [struct.pack("<4sIIIII", b"MPRT", VERSION, len(shared),
                        len(indices), len(fits), LEVELS)]
    data += [struct.pack("<II", *level) for level in levels]
    data += [struct.pack("<2f4H4f", *uv, *four, *weight)
             for uv, four, weight in shared]
    data.append(struct.pack(f"<{len(indices)}I", *indices))
    for fit in geometry:
        data += [struct.pack("<10f", *vertex) for vertex in fit]
    (out / f"{name}.mpart").write_bytes(b"".join(data))

    by_level = {}
    for material in textured:
        found = re.search(r"_LOD(\d)$", material["name"])
        by_level[int(found[1])] = textures_of(gltf, material)
    colours = [patch_colours(m, strength) for m in plain]
    pictures = []
    for kind in MAPS:
        used = any(maps[kind] for maps in by_level.values())
        if kind == "Emissive":
            used = used or any(any(c[kind]) for c in colours)
        if not used:
            continue
        sheet = Image.new("RGB", (atlas.width, atlas.height), EMPTY[kind])
        for level, maps in by_level.items():
            if not maps[kind]:
                continue
            size = atlas.sizes[level]
            with Image.open(maps[kind]) as picture:
                picture = picture.convert("RGB")
                if picture.size != (size, size):
                    picture = picture.resize((size, size), Image.BOX)
                sheet.paste(with_border(picture), atlas.origins[level])
        for patch, colour in enumerate(colours):
            sheet.paste(colour[kind], (atlas.patch_x, patch * PATCH,
                                       atlas.width, (patch + 1) * PATCH))
        file = f"{name}_{kind}.jpg"
        sheet.save(out / file, quality=90)
        sheet.resize((atlas.width // 2, atlas.height // 2), Image.BOX).save(
            out / "half" / file, quality=90)
        pictures.append(file)

    entry = {"name": name, "file": f"{name}.mpart", "fits": fits,
             "pictures": pictures}
    if strength:
        entry["emissiveStrength"] = round(strength, 3)
    print(f"{name}: {len(fits)} fits, {len(shared)} vertices", flush=True)
    return entry


def plain_name(text):
    return re.sub(r"[^a-z0-9]", "", text.lower())


def spaced(name):
    """A garment's part name as the simulation spells its design; for the
    garments no robot wears, whose spelling parts.json does not give."""
    words = re.sub(r"(?<=[a-z])(?=[A-Z])", " ", name)
    return words[0] + words[1:].lower()


def designs_of(names):
    """Which parts belong to each body part design of the simulation; the
    garments are designs too, spelled with spaces."""
    body = {}
    for style in STYLES:
        body[f"Body_Torso_{style}"] = [
            "Body_Torso_1", "Body_Torso_2", f"Body_Torso_{style}",
            "Body_Hips", f"Body_Hips_{style}", "Body_Head"]
        body[f"Body_Arms_{style}"] = [
            "Body_Arms", f"Body_Arms_{style}_1", f"Body_Arms_{style}_2"]
        body[f"Body_Legs_{style}"] = [
            "Body_Legs_1", "Body_Legs_2", "Body_Feet",
            *(f"Body_Legs_{style}_{n}" for n in (1, 2, 3))]
        body[f"Body_LeftHand_{style}"] = ["Body_HandL", f"Body_HandL_{style}"]
        body[f"Body_RightHand_{style}"] = ["Body_HandR",
                                           f"Body_HandR_{style}"]
    for single in [f"Body_Face{n}" for n in range(4)] + [
            f"Body_Jaw{n}" for n in range(4)] + [
            "Body_Ears0"] + [
            f"Body_Hair{n}" for n in range(1, 5)]:
        body[single] = [single]
    # The blades of ears 1 grow out of the discs of ears 0.
    body["Body_Ears1"] = ["Body_Ears0", "Body_Ears1"]
    return {design: [p for p in parts if p in names]
            for design, parts in body.items()
            if any(p in names for p in parts)}


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("source", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--parts", help="only these, separated by commas")
    parser.add_argument("--processes", type=int, default=6)
    args = parser.parse_args()
    if args.out.resolve().is_relative_to(args.source.resolve()):
        sys.exit("the output must not be inside the source")

    listing = json.loads(
        (args.source / "parts.json").read_text(encoding="utf-8"))
    parts = listing["parts"]
    if args.parts:
        wanted = args.parts.split(",")
        unknown = set(wanted) - {p["name"] for p in parts}
        if unknown:
            sys.exit(f"no such parts: {', '.join(sorted(unknown))}")
        parts = [p for p in parts if p["name"] in wanted]
    (args.out / "half").mkdir(parents=True, exist_ok=True)

    names = {p["name"] for p in parts}
    garments = {plain_name(n): n for n in names if not n.startswith("Body_")}
    designs = designs_of(names)
    outfits = []
    for robot in listing["robots"]:
        _, _, style, suit = robot["name"].split("_", 3)
        for garment in robot["wear"]:
            if plain_name(garment) in garments:
                designs[garment] = [garments[plain_name(garment)]]
        if all(part in names for part, _ in robot["parts"]):
            outfits.append({"style": style, "suit": suit,
                            "parts": [{"part": p, "fit": f}
                                      for p, f in robot["parts"]]})
    used = {p for list_ in designs.values() for p in list_}
    for part in sorted(set(garments.values()) - used):
        designs[spaced(part)] = [part]
        used.add(part)
    used |= {piece["part"] for o in outfits for piece in o["parts"]}
    loose = sorted(names - used)
    parts = [p for p in parts if p["name"] in used]

    first = Gltf(args.source / parts[0]["name"] / f"{parts[0]['name']}.gltf")
    joints = [first.json["nodes"][n]["name"]
              for n in first.json["skins"][0]["joints"]]
    jobs = [(args.source, args.out, part, joints) for part in parts]
    with Pool(args.processes) as pool:
        entries = pool.map(pack_part, jobs, chunksize=1)
    catalogue = {"version": VERSION, "joints": joints, "parts": entries,
                 "outfits": outfits, "designs": designs}
    (args.out / "catalogue.json").write_text(
        json.dumps(catalogue, indent=1), encoding="utf-8")
    print(f"{len(entries)} parts, {len(outfits)} outfits, "
          f"{len(designs)} designs; left out as unused: {loose or 'none'}")


if __name__ == "__main__":
    main()
