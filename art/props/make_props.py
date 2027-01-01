"""Models the game's props in Blender and writes their OBJ files.

    blender -b --factory-startup --python art/props/make_props.py -- [--preview DIR] [name ...]

Each model is a function below, in metres with z up, its front toward -y and
its base on z = 0. A model has up to four parts, each in a look of its own in
the game (KitMeshes in app/KitLook.hpp):
    main    <name>.obj         the piece's own colour
    soft    <name>_soft.obj    a second colour: side art, a label, a print
    dark    <name>_dark.obj    black rubber and plastic
    accent  <name>_accent.obj  lit: screens and lamps
Edges are bevelled and curves round, with the normals Blender gives them. UVs
are projected from the nearest axis, one unit a metre, as the engine's normal
mapping needs them. With --preview a picture of each model goes to DIR.
"""

import math
import pathlib
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector

ROOT = pathlib.Path(__file__).resolve().parents[2]
OUT = ROOT / "assets" / "models" / "deco"
SMOOTH_ANGLE = math.radians(38)


class Model:
    def __init__(self):
        self.parts = {"main": [], "soft": [], "dark": [], "accent": []}

    def add(self, part, mesh, at=(0, 0, 0), turn=(0, 0, 0)):
        place = Matrix.Translation(at)
        for axis, degrees in zip("XYZ", turn):
            place = place @ Matrix.Rotation(math.radians(degrees), 4, axis)
        mesh.transform(place)
        self.parts[part].append(mesh)
        return self

    def box(self, part, size, at, bevel=0.006, segments=2, turn=(0, 0, 0)):
        """A bevelled box, by the middle of its bottom."""
        bm = bmesh.new()
        bmesh.ops.create_cube(bm, size=1.0)
        bmesh.ops.transform(bm, matrix=Matrix.Diagonal((*size, 1.0)), verts=bm.verts)
        bmesh.ops.translate(bm, vec=(0, 0, size[2] * 0.5), verts=bm.verts)
        width = min(bevel, min(size) * 0.45)
        if width > 0:
            bmesh.ops.bevel(bm, geom=bm.edges[:], offset=width, segments=segments, profile=0.5, affect="EDGES")
        return self.add(part, finished(bm), at, turn)

    def lathe(self, part, profile, at, sides=20, turn=(0, 0, 0)):
        """Round about z: the (radius, height) points from the bottom up."""
        bm = bmesh.new()
        rings = []
        for radius, height in profile:
            if radius < 1e-5:
                rings.append([bm.verts.new((0, 0, height))])
            else:
                rings.append([bm.verts.new((radius * math.cos(a), radius * math.sin(a), height))
                              for a in (2 * math.pi * k / sides for k in range(sides))])
        for low, high in zip(rings, rings[1:]):
            for k in range(sides):
                n = (k + 1) % sides
                around = [low[k % len(low)], low[n % len(low)], high[n % len(high)], high[k % len(high)]]
                face = [v for i, v in enumerate(around) if v not in around[:i]]
                if len(face) > 2:
                    bm.faces.new(face)
        return self.add(part, finished(bm), at, turn)

    def rod(self, part, radius, length, at, turn=(0, 0, 0), sides=12, round_by=0.25):
        r = radius * round_by
        return self.lathe(part, [(0, 0), (radius - r, 0), (radius, r), (radius, length - r), (radius - r, length), (0, length)],
                          at, sides, turn)

    def slab(self, part, outline, thick, at, bevel=0.004, turn=(0, 0, 0), segments=2):
        """An outline of (y, z) points, `thick` along x about its middle."""
        bm = bmesh.new()
        near = [bm.verts.new((-thick * 0.5, y, z)) for y, z in outline]
        far = [bm.verts.new((thick * 0.5, y, z)) for y, z in outline]
        bm.faces.new(near)
        bm.faces.new(far[::-1])
        for k in range(len(outline)):
            n = (k + 1) % len(outline)
            bm.faces.new((near[k], far[k], far[n], near[n]))
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        if bevel > 0:
            rim = [e for e in bm.edges if (e.verts[0].co.x > 0) == (e.verts[1].co.x > 0)]
            bmesh.ops.bevel(bm, geom=rim, offset=min(bevel, thick * 0.45), segments=segments, profile=0.5, affect="EDGES")
        return self.add(part, finished(bm), at, turn)

    def tube(self, part, points, radius, sides=8, closed=False):
        """A round bar or cable through the points."""
        bm = bmesh.new()
        points = [Vector(p) for p in points]
        count = len(points)
        rings = []
        up = None
        for k, p in enumerate(points):
            before = points[(k - 1) % count] if closed or k > 0 else p
            after = points[(k + 1) % count] if closed or k + 1 < count else p
            along = (after - before).normalized()
            if up is None:
                up = along.orthogonal().normalized()
            up = (up - along * up.dot(along)).normalized()
            side = along.cross(up)
            rings.append([bm.verts.new(p + (up * math.cos(a) + side * math.sin(a)) * radius)
                          for a in (2 * math.pi * s / sides for s in range(sides))])
        pairs = list(zip(rings, rings[1:])) + ([(rings[-1], rings[0])] if closed else [])
        for low, high in pairs:
            for s in range(sides):
                n = (s + 1) % sides
                bm.faces.new((low[s], low[n], high[n], high[s]))
        if not closed:
            bm.faces.new(rings[0][::-1])
            bm.faces.new(rings[-1])
        return self.add(part, finished(bm))

    def grid(self, part, rows, thick=0.0):
        """A sheet through rows of points, with a back `thick` behind it."""
        bm = bmesh.new()
        verts = [[bm.verts.new(p) for p in row] for row in rows]
        for a, b in zip(verts, verts[1:]):
            for k in range(len(a) - 1):
                bm.faces.new((a[k], a[k + 1], b[k + 1], b[k]))
        if thick:
            bmesh.ops.solidify(bm, geom=bm.faces[:], thickness=thick)
        return self.add(part, finished(bm))


def finished(bm):
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-6)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    mesh = bpy.data.meshes.new("part")
    bm.to_mesh(mesh)
    bm.free()
    return mesh


def arc(centre, radius, start, end, steps):
    """Points (a, b) on an arc, in degrees."""
    return [(centre[0] + radius * math.cos(math.radians(start + (end - start) * k / steps)),
             centre[1] + radius * math.sin(math.radians(start + (end - start) * k / steps))) for k in range(steps + 1)]


def arcade_cabinet():
    m = Model()
    # The side panels: printed, in the outline every arcade machine has.
    side = [(0, 0.02), (-0.66, 0.02), (-0.68, 0.06), (-0.68, 0.80), (-0.775, 0.90), (-0.775, 0.955), (-0.74, 0.985), (-0.47, 1.06),
            (-0.37, 1.46), (-0.385, 1.53), (-0.57, 1.60), (-0.60, 1.64), (-0.60, 1.81), (-0.565, 1.85), (-0.05, 1.85), (0, 1.80)]
    for x in (-0.355, 0.355):
        m.slab("soft", side, 0.034, (x, 0, 0), bevel=0.0)
        # Black edging round the panel.
        m.tube("dark", [(x, y, z) for y, z in side], 0.0195, sides=6, closed=True)
    m.box("main", (0.68, 0.60, 0.74), (0, -0.33, 0.05), 0.008)            # the lower body
    m.box("dark", (0.66, 0.58, 0.05), (0, -0.31, 0.0), 0.004)             # the plinth, set back
    m.box("main", (0.68, 0.05, 1.72), (0, -0.03, 0.08), 0.004)            # the back
    m.box("main", (0.68, 0.50, 0.04), (0, -0.30, 1.795), 0.006)           # the top
    # The coin door: a frame, two slots with lit buttons, a lock, hinges.
    m.box("dark", (0.34, 0.016, 0.40), (0, -0.634, 0.20), 0.006)
    m.box("main", (0.30, 0.014, 0.36), (0, -0.643, 0.22), 0.005)
    for x in (-0.07, 0.07):
        m.box("dark", (0.075, 0.014, 0.12), (x, -0.653, 0.40), 0.004)
        m.box("accent", (0.045, 0.012, 0.05), (x, -0.660, 0.44), 0.004)
        m.box("main", (0.05, 0.016, 0.012), (x, -0.660, 0.415), 0.002)
    m.rod("dark", 0.013, 0.012, (0, -0.648, 0.345), (90, 0, 0))
    m.box("dark", (0.16, 0.012, 0.055), (0, -0.653, 0.25), 0.004)
    # The control panel, sloping to the player.
    m.slab("main", [(-0.10, 0.79), (-0.66, 0.79), (-0.755, 0.90), (-0.755, 0.945), (-0.735, 0.962), (-0.46, 1.035), (-0.10, 1.035)], 0.676,
           (0, 0, 0), 0.006)
    slope = 15.0

    def on_panel(x, back):  # a point of the sloping top, `back` metres from its front edge
        return (x, -0.735 + back * math.cos(math.radians(slope)), 0.963 + back * math.sin(math.radians(slope)))

    for x, ball in ((-0.20, 1), (0.08, 1)):
        m.lathe("dark", [(0, 0), (0.034, 0), (0.034, 0.003), (0.014, 0.010), (0, 0.010)], on_panel(x, 0.13), 20, (slope, 0, 0))
        m.rod("main", 0.006, 0.075, on_panel(x, 0.13), (slope, 0, 0), 10)
        top = Vector(on_panel(x, 0.13)) + Vector((0, -math.sin(math.radians(slope)), math.cos(math.radians(slope)))) * 0.085
        m.lathe("accent", [(0.019 * math.sin(a), -0.019 * math.cos(a)) for a in (math.pi * k / 8 for k in range(9))], top, 16)
    for first in (-0.13, 0.15):
        for k, (dx, dy) in enumerate(((0, 0), (0.042, 0.016), (0.086, 0.018), (0, 0.045), (0.042, 0.061), (0.086, 0.063))):
            at = on_panel(first + dx, 0.085 + dy)
            m.lathe("dark", [(0, 0), (0.0175, 0), (0.0175, 0.005), (0.014, 0.006), (0, 0.006)], at, 16, (slope, 0, 0))
            m.lathe("accent", [(0.0125, 0.004), (0.0125, 0.010), (0.010, 0.0125), (0, 0.0115)], at, 16, (slope, 0, 0))
    # The screen leans back in a deep black bezel; its glass bulges a little.
    lean = -14.0
    m.slab("dark", [(-0.05, 1.03), (-0.47, 1.045), (-0.45, 1.07), (-0.33, 1.50), (-0.37, 1.53), (-0.05, 1.53)], 0.676, (0, 0, 0), 0.004)
    rows = []
    for j in range(9):
        v = j / 8 * 2 - 1
        row = []
        for i in range(11):
            u = i / 10 * 2 - 1
            bulge = 0.022 * (1 - u * u) * (1 - v * v)
            p = Matrix.Rotation(math.radians(lean), 3, "X") @ Vector((u * 0.262, -bulge, v * 0.190))
            row.append(p + Vector((0, -0.398, 1.275)))
        rows.append(row)
    m.grid("accent", rows)
    frame = Matrix.Rotation(math.radians(lean), 3, "X")
    for size, x, z in (((0.60, 0.035, 0.035), 0, 0.195), ((0.60, 0.035, 0.035), 0, -0.230), ((0.037, 0.035, 0.44), -0.281, -0.22),
                       ((0.037, 0.035, 0.44), 0.281, -0.22)):
        at = frame @ Vector((x, 0, z)) + Vector((0, -0.400, 1.275))
        m.box("main", size, at, 0.010, 3, (lean, 0, 0))
    # Under the marquee: two round speakers behind slots.
    m.slab("main", [(-0.05, 1.53), (-0.37, 1.52), (-0.56, 1.592), (-0.56, 1.612), (-0.05, 1.612)], 0.676, (0, 0, 0), 0.003)
    for x in (-0.18, 0.18):
        for k in range(5):
            half = (0.045, 0.06, 0.066, 0.06, 0.045)[k]
            m.box("dark", (half * 2, 0.012, 0.008), (x, -0.425 - k * 0.024, 1.536 + k * 0.009), 0.002, 1, (-20, 0, 0))
    # The marquee: a lit box in a metal frame.
    m.box("accent", (0.630, 0.05, 0.165), (0, -0.565, 1.632), 0.006)
    m.box("main", (0.676, 0.44, 0.20), (0, -0.325, 1.612), 0.004)
    for z in (1.606, 1.796):
        m.box("dark", (0.676, 0.065, 0.026), (0, -0.565, z), 0.006)
    return m


def charger():
    m = Model()
    # The foot: a rounded plate with a ribbed mat to stand on.
    plate = [(x, y) for x, y in arc((0.34, -0.06), 0.06, 0, 90, 5) + arc((-0.34, -0.06), 0.06, 90, 180, 5) +
             arc((-0.28, -0.38), 0.12, 180, 270, 7) + arc((0.28, -0.38), 0.12, 270, 360, 7)]
    bm = bmesh.new()
    low = bm.faces.new([bm.verts.new((x, y, 0)) for x, y in plate])
    up = bmesh.ops.extrude_face_region(bm, geom=[low])
    bmesh.ops.translate(bm, vec=(0, 0, 0.07), verts=[v for v in up["geom"] if isinstance(v, bmesh.types.BMVert)])
    bmesh.ops.bevel(bm, geom=[e for e in bm.edges if min(v.co.z for v in e.verts) > 0.06], offset=0.016, segments=3, profile=0.5, affect="EDGES")
    m.add("main", finished(bm))
    for k in range(9):
        m.box("dark", (0.56 - 0.006 * k, 0.018, 0.010), (0, -0.215 - 0.028 * k, 0.067), 0.004, 2)
    # The pillar: round-edged, tapering, with a seam, louvres and a base trim.
    bm = bmesh.new()
    outline = (arc((0.20, -0.03), 0.03, 0, 90, 3) + arc((-0.20, -0.03), 0.03, 90, 180, 3) +
               arc((-0.14, -0.15), 0.09, 180, 270, 7) + arc((0.14, -0.15), 0.09, 270, 360, 7))
    rings = []
    for z, wide, deep in ((0.06, 1.14, 1.10), (0.11, 1.14, 1.10), (0.135, 1.05, 1.03), (0.60, 1.01, 1.0), (0.604, 0.985, 0.975),
                          (0.612, 0.985, 0.975), (0.616, 1.01, 1.0), (1.90, 0.98, 0.95), (1.96, 0.98, 0.95)):
        rings.append([bm.verts.new((x * wide, y * deep, z)) for x, y in outline])
    for a, b in zip(rings, rings[1:]):
        for k in range(len(a)):
            n = (k + 1) % len(a)
            bm.faces.new((a[k], a[n], b[n], b[k]))
    bm.faces.new(rings[0][::-1])
    bm.faces.new(rings[-1])
    m.add("main", finished(bm))
    for k in range(6):
        m.box("dark", (0.22, 0.016, 0.014), (0, -0.240, 0.24 + 0.04 * k), 0.005, 2, (25, 0, 0))
    # The hood: a curved canopy with a lit ring over who stands there.
    hood = [(0, 1.94), (-0.20, 1.94), (-0.34, 1.965), (-0.45, 2.005), (-0.49, 2.03), (-0.485, 2.045), (-0.40, 2.065), (-0.26, 2.09), (-0.10, 2.10), (0, 2.10)]
    m.slab("main", hood, 0.66, (0, 0, 0), 0.018, segments=3)
    ring = [(0.17 * math.cos(a), -0.315 + 0.10 * math.sin(a), 1.952 - 0.045 * math.sin(a)) for a in (2 * math.pi * k / 24 for k in range(24))]
    m.tube("accent", ring, 0.009, 8, True)
    # The display in its bezel, a key pad and a big stop button.
    m.box("dark", (0.27, 0.035, 0.33), (-0.03, -0.245, 1.33), 0.016, 4, (-6, 0, 0))
    m.box("accent", (0.225, 0.01, 0.20), (-0.03, -0.271, 1.44), 0.008, 2, (-6, 0, 0))
    for row in range(2):
        for k in range(4):
            m.box("main", (0.034, 0.012, 0.022), (-0.096 + 0.044 * k, -0.262, 1.358 + 0.034 * row), 0.004, 2, (-6, 0, 0))
    m.lathe("dark", [(0, 0), (0.033, 0), (0.033, 0.01), (0, 0.01)], (-0.13, -0.234, 1.19), 20, (90, 0, 0))
    m.lathe("soft", [(0.013, 0.008), (0.013, 0.022), (0.026, 0.024), (0.026, 0.034), (0.018, 0.042), (0, 0.044)], (-0.13, -0.234, 1.19), 20, (90, 0, 0))
    # Light strips up both front edges.
    for x in (-0.205, 0.205):
        m.tube("accent", [(x, -0.203, 0.70), (x * 0.985, -0.196, 1.28), (x * 0.97, -0.190, 1.86)], 0.009, 8)
    # The plug in its holster, and the coiled lead looping down to the pillar.
    m.box("dark", (0.085, 0.06, 0.15), (0.11, -0.250, 1.02), 0.014, 3)
    m.rod("soft", 0.026, 0.13, (0.11, -0.300, 1.10), (-28, 0, 0), 14)
    m.rod("dark", 0.031, 0.05, (0.11, -0.262, 1.19), (-28, 0, 0), 14)
    loop = []
    turns = 22
    for k in range(turns * 8 + 1):
        t = k / (turns * 8)
        centre = Vector((0.11 - 0.16 * math.sin(math.pi * t) - 0.20 * t, -0.315 + 0.035 * t, 1.09 - 0.44 * math.sin(math.pi * t) - 0.24 * t))
        a = 2 * math.pi * turns * t
        loop.append(centre + Vector((0.5 * math.cos(a), 0.9 * math.sin(a), 0.5 * math.cos(a))) * 0.017)
    m.tube("dark", loop, 0.0068, 5)
    m.rod("dark", 0.022, 0.05, (-0.09, -0.235, 0.85), (90, 0, 0), 14)
    return m


def carton_side(size, z0, z1, bulge, steps=4):
    """Rows of a box's walls that bulge a little, and its rounded corners."""
    w, d = size[0] * 0.5, size[1] * 0.5
    rows = []
    for j in range(3):
        v = j / 2
        out = bulge * math.sin(math.pi * v)
        row = []
        for (ax, ay), (bx, by), (nx, ny) in (((-w, -d), (w, -d), (0, -1)), ((w, -d), (w, d), (1, 0)), ((w, d), (-w, d), (0, 1)), ((-w, d), (-w, -d), (-1, 0))):
            r = 0.006
            tx, ty = (bx - ax), (by - ay)
            long = math.hypot(tx, ty)
            tx, ty = tx / long, ty / long
            for k in range(steps + 1):
                s = r + (long - 2 * r) * k / steps
                o = out * math.sin(math.pi * k / steps)
                row.append((ax + tx * s + nx * o, ay + ty * s + ny * o, z0 + (z1 - z0) * v))
        row.append(row[0])
        rows.append(row)
    return rows


def carton():
    m = Model()
    w, d = 0.508, 0.438
    m.grid("main", carton_side((w, d), 0.0, 0.388, 0.005))
    m.box("main", (w - 0.01, d - 0.01, 0.01), (0, 0, 0.0), 0.0)
    # Two flaps meet over the other two: their free edges lift a little.
    for s in (-1, 1):
        rows = []
        for k in range(3):
            t = k / 2
            y = s * (d * 0.5 - 0.002 - t * (d * 0.5 - 0.0045))
            z = 0.388 + 0.005 * math.sin(math.pi * 0.5 * t) + 0.002 * t
            rows.append([(x, y, z + 0.002 * abs(x) / 0.25 * t) for x in (-w * 0.5 + 0.002, -0.12, 0.12, w * 0.5 - 0.002)])
        m.grid("main", rows, 0.005)
    m.box("main", (w - 0.012, d - 0.012, 0.005), (0, 0, 0.383), 0.0)
    # Printed tape along the seam and down both ends.
    m.box("soft", (w + 0.006, 0.052, 0.0016), (0, 0, 0.3995), 0.0)
    for s in (-1, 1):
        m.box("soft", (0.0016, 0.052, 0.085), (s * (w * 0.5 + 0.0045), 0, 0.320), 0.0)
    # The label on the front, and the hand holes in both ends.
    m.box("soft", (0.20, 0.002, 0.125), (-0.11, -d * 0.5 - 0.0055, 0.10), 0.0)
    m.box("soft", (0.085, 0.002, 0.060), (0.16, -d * 0.5 - 0.0045, 0.045), 0.0)
    return m


def carton_open():
    m = Model()
    w, d, t = 0.508, 0.438, 0.006
    x, y = w * 0.5, d * 0.5
    # The walls; the front is torn down to a low lip along its perforation.
    back = [(-x, 0.0), (x, 0.0), (x, 0.385), (-x, 0.385)]
    front = [(-x, 0.0), (x, 0.0), (x, 0.30), (x - 0.035, 0.235), (x - 0.06, 0.165), (x - 0.10, 0.135), (0.10, 0.128), (0.0, 0.122), (-0.10, 0.128),
             (-x + 0.10, 0.135), (-x + 0.06, 0.165), (-x + 0.035, 0.235), (-x, 0.30)]
    for outline, at in ((back, y - t * 0.5), (front, -y + t * 0.5)):
        m.slab("main", [(px, pz) for px, pz in outline], t, (0, at, 0), 0.0015, (0, 0, 90), 1)
    for s in (-1, 1):
        m.slab("main", [(-y + 0.002, 0), (y - 0.002, 0), (y - 0.002, 0.385), (-y + 0.03, 0.385), (-y + 0.002, 0.30)], t, (s * (x - t * 0.5), 0, 0), 0.0015, segments=1)
        # The side flaps, folded over and hanging down outside.
        rows = []
        for px, pz in ((0.000, 0.383), (0.004, 0.389), (0.0075, 0.384), (0.0085, 0.33), (0.0115, 0.265)):
            rows.append([(s * (x + px), py, pz) for py in (-y + 0.04, 0, y - 0.012)])
        m.grid("main", rows, 0.0035)
    m.box("main", (w - 0.008, d - 0.008, 0.008), (0, 0, 0), 0.0)
    m.box("soft", (0.17, 0.002, 0.075), (-0.10, -y - 0.001, 0.030), 0.0)
    m.box("soft", (0.0016, 0.052, 0.07), (x + 0.0125, 0.05, 0.285), 0.0)
    return m


def goods_can():
    m = Model()
    m.lathe("main", [(0, 0.004), (0.024, 0.004), (0.027, 0.0), (0.030, 0.004), (0.033, 0.014), (0.033, 0.112), (0.028, 0.124), (0.0285, 0.128),
                     (0.027, 0.129), (0.025, 0.1255), (0, 0.1255)], (0, 0, 0), 14)
    m.box("main", (0.012, 0.020, 0.0015), (0, -0.005, 0.1265), 0.0)
    return m


def goods_pouch():
    m = Model()
    # A pillow bag: fat in the middle, flat and crimped at both ends. Each row
    # goes all round and the two sides meet at the ends, so the bag is closed:
    # of two loose sheets Blender cannot tell the outside.
    rows = []
    for j in range(8):
        v = j / 7
        full = math.sin(math.pi * min(1, max(0, (v - 0.08) / 0.84))) ** 0.6
        apart = 0.0008 if 0 < j < 7 else 0
        ring = []
        for s, across in ((-1, range(7)), (1, range(6, -1, -1))):
            for i in across:
                u = i / 6 * 2 - 1
                wave = 0.0016 * math.sin(i * 2.4) * (1 - full)
                ring.append((u * (0.042 - 0.005 * full), s * (0.040 * full * max(0, 1 - u * u) ** 0.55 + apart) + wave, 0.150 * v))
        rows.append(ring + ring[:1])
    m.grid("main", rows)
    # The crimped seals.
    for z in (0.0, 0.006, 0.137, 0.143):
        m.box("main", (0.082, 0.006, 0.0035), (0, 0, z), 0.001, 1)
    return m


def goods_cup():
    m = Model()
    m.lathe("main", [(0, 0), (0.024, 0), (0.026, 0.004), (0.034, 0.082), (0.0355, 0.086), (0.034, 0.088), (0.032, 0.084), (0.024, 0.008), (0, 0.007)],
            (0, 0, 0), 16)
    m.tube("main", [(0.030, 0, 0.066), (0.045, 0, 0.068), (0.052, 0, 0.055), (0.049, 0, 0.036), (0.0285, 0, 0.026)], 0.0038, 6)
    return m


def goods_case():
    m = Model()
    m.box("main", (0.080, 0.062, 0.066), (0, 0, 0), 0.008, 3)
    m.box("main", (0.080, 0.062, 0.030), (0, 0, 0.069), 0.008, 3)
    for x in (-0.022, 0.022):
        m.box("main", (0.012, 0.006, 0.024), (x, -0.033, 0.055), 0.002, 1)
    m.tube("main", [(-0.020, 0, 0.097), (-0.018, 0, 0.114), (0.018, 0, 0.114), (0.020, 0, 0.097)], 0.004, 6)
    return m


def shopping_bag():
    m = Model()
    # Kraft paper, its narrow sides folded in; seen from the side it flares a little.
    levels = ((0.0, 0.066, 0.140, 0.000), (0.008, 0.070, 0.144, 0.001), (0.10, 0.073, 0.148, 0.006), (0.20, 0.074, 0.150, 0.014), (0.30, 0.071, 0.151, 0.026),
              (0.345, 0.068, 0.152, 0.032))

    def ring(x, y, fold, z):
        return [(-x, -y, z), (-x * 1.03, -y * 0.5, z), (-x * 1.05, 0, z), (-x * 1.03, y * 0.5, z), (-x, y, z), (0, y - fold, z), (x, y, z),
                (x * 1.03, y * 0.5, z), (x * 1.05, 0, z), (x * 1.03, -y * 0.5, z), (x, -y, z), (0, -y + fold, z)]

    rows = [ring(x, y, f, z) for z, x, y, f in levels]
    inner = [ring(x - 0.003, y - 0.003, f, z) for z, x, y, f in reversed(levels[1:])]
    m.grid("main", [r + [r[0]] for r in rows + inner])
    m.box("main", (0.128, 0.272, 0.004), (0, 0, 0.001), 0.0)
    # A turned-in rim, a printed band and a round mark on both broad sides.
    for s in (-1, 1):
        m.grid("soft", [[(s * (0.0745 + 0.0035 * (1 - abs(y) / 0.15)), y, z) for y in (-0.146, -0.074, 0, 0.074, 0.146)] for z in (0.055, 0.105)], 0.0008)
        m.lathe("soft", [(0, 0), (0.038, 0), (0.038, 0.0012), (0, 0.0012)], (s * 0.0775, 0, 0.215), 24, (0, s * 90, 0))
        handle = [(s * 0.066, -0.060, 0.315), (s * 0.067, -0.060, 0.350)]
        handle += [(s * (0.067 - 0.058 * math.sin(math.pi * 0.5 * min(1, (1 - abs(c)) * 1.6))), c * 0.060, 0.350 + 0.110 * (1 - abs(c) ** 2.6)) for c in (-0.95, -0.8, -0.55, -0.25, 0, 0.25, 0.55, 0.8, 0.95)]
        handle += [(s * 0.067, 0.060, 0.350), (s * 0.066, 0.060, 0.315)]
        m.tube("dark", handle, 0.0032, 6)
    # What was bought looks out of the top.
    m.lathe("soft", [(0, 0), (0.030, 0), (0.033, 0.01), (0.033, 0.10), (0.028, 0.112), (0, 0.112)], (-0.018, 0.070, 0.262), 14, (6, -5, 0))
    m.box("main", (0.07, 0.10, 0.10), (0.008, -0.055, 0.270), 0.010, 2, (4, 7, 0))
    return m


def lift_car():
    m = Model()
    w, d = 1.60, 1.80
    x, y = w * 0.5, d * 0.5
    m.box("main", (w, d, 0.07), (0, 0, 0.0), 0.012)
    m.box("dark", (w - 0.10, d - 0.10, 0.012), (0, 0, 0.066), 0.004)      # the rubber floor
    for k in range(5):
        m.box("dark", (w - 0.16, 0.035, 0.008), (0, -0.62 + 0.31 * k, 0.077), 0.003, 1)
    m.box("main", (w - 0.2, 0.05, 0.014), (0, -y + 0.03, 0.068), 0.004)   # the sill
    # Waist-high panels with rails above; over them the car is open to look into.
    for px in (-x + 0.03, x - 0.03):
        for k in range(3):
            m.box("main", (0.035, 0.54, 0.82), (px, -0.57 + 0.57 * k, 0.11), 0.012, 3)
        m.box("dark", (0.045, d - 0.06, 0.05), (px, 0, 0.065), 0.006)
        m.tube("main", [(px * 0.985, -y + 0.14, 0.97), (px * 0.93, -y + 0.16, 1.03), (px * 0.93, y - 0.16, 1.03), (px * 0.985, y - 0.14, 0.97)], 0.019, 10)
    for k in range(3):
        m.box("main", (0.47, 0.035, 0.82), (-0.50 + 0.50 * k, y - 0.03, 0.11), 0.012, 3)
    m.box("dark", (w - 0.06, 0.045, 0.05), (0, y - 0.03, 0.065), 0.006)
    m.tube("main", [(-x + 0.14, y - 0.04, 0.97), (-x + 0.16, y - 0.085, 1.03), (x - 0.16, y - 0.085, 1.03), (x - 0.14, y - 0.04, 0.97)], 0.019, 10)
    for sx in (-1, 1):
        for sy in (-1, 1):
            m.box("main", (0.06, 0.06, 2.24), (sx * (x - 0.03), sy * (y - 0.03), 0.06), 0.014, 3)
    # The head frame with a light all round, and the sheave on its beam.
    for sx in (-1, 1):
        m.box("main", (0.09, d, 0.10), (sx * (x - 0.045), 0, 2.28), 0.014, 3)
        m.box("accent", (0.022, d - 0.30, 0.016), (sx * (x - 0.10), 0, 2.30), 0.005)
    for sy in (-1, 1):
        m.box("main", (w - 0.14, 0.09, 0.10), (0, sy * (y - 0.045), 2.28), 0.014, 3)
    m.box("main", (w - 0.1, 0.10, 0.07), (0, 0, 2.31), 0.010)
    m.lathe("dark", [(0, 0), (0.11, 0), (0.11, 0.012), (0.095, 0.020), (0.095, 0.045), (0.11, 0.053), (0.11, 0.065), (0, 0.065)], (-0.0325, 0, 2.385), 24, (0, 90, 0))
    # The panel of buttons by the door.
    m.box("dark", (0.03, 0.20, 0.62), (x - 0.072, -y + 0.24, 0.98), 0.010, 3)
    m.box("accent", (0.01, 0.12, 0.07), (x - 0.090, -y + 0.24, 1.48), 0.003)
    for row in range(5):
        for k in (-1, 1):
            m.lathe("accent" if (row + k) % 3 == 0 else "main", [(0, 0), (0.019, 0), (0.019, 0.006), (0.015, 0.010), (0, 0.010)],
                    (x - 0.086, -y + 0.24 + 0.040 * k, 1.07 + 0.072 * row), 14, (0, -90, 0))
    return m


def lift_door():
    m = Model()
    # One leaf, 0.55 x 2.1 m: a steel skin with two pressed panels and a dark edge.
    m.box("main", (0.55, 0.032, 2.10), (0, 0, 0), 0.004)
    for z, h in ((0.14, 0.78), (1.00, 0.98)):
        m.box("main", (0.43, 0.040, h), (0, 0, z), 0.014, 3)
    m.box("dark", (0.50, 0.036, 0.06), (0, 0, 0.03), 0.004)
    for x in (-0.268, 0.268):
        m.box("dark", (0.014, 0.037, 2.08), (x, 0, 0.01), 0.003, 1)
    return m


MODELS = {f.__name__: f for f in (arcade_cabinet, charger, carton, carton_open, goods_can, goods_pouch, goods_cup, goods_case, shopping_bag, lift_car, lift_door)}


def joined(name, meshes):
    """The part as one triangulated object with Blender's smoothed normals."""
    bm = bmesh.new()
    for mesh in meshes:
        bm.from_mesh(mesh)
    bmesh.ops.triangulate(bm, faces=bm.faces)
    bmesh.ops.dissolve_degenerate(bm, dist=1e-6, edges=bm.edges)
    whole = bpy.data.meshes.new(name)
    bm.to_mesh(whole)
    bm.free()
    whole.shade_smooth()
    whole.set_sharp_from_angle(angle=SMOOTH_ANGLE)
    item = bpy.data.objects.new(name, whole)
    bpy.context.scene.collection.objects.link(item)
    weighted = item.modifiers.new("Normals", "WEIGHTED_NORMAL")
    weighted.keep_sharp = True
    return item


def write_obj(item, path):
    """Blender's z up and front -y to the game's y up and front +z."""
    evaluated = item.evaluated_get(bpy.context.evaluated_depsgraph_get())
    mesh = evaluated.to_mesh()
    lines = [f"# {path.stem}: made by art/props/make_props.py"]
    lines += [f"v {v.co.x:.6g} {v.co.z:.6g} {-v.co.y:.6g}" for v in mesh.vertices]
    texture, normal, faces = {}, {}, []
    for face in mesh.polygons:
        n = face.normal
        game = (n.x, n.z, -n.y)
        main = max(range(3), key=lambda axis: abs(game[axis]))
        corners = []
        for loop in face.loop_indices:
            co = mesh.vertices[mesh.loops[loop].vertex_index].co
            at = (co.x, co.z, -co.y)
            uv = tuple(f"{at[axis]:.4f}" for axis in range(3) if axis != main)
            c = mesh.corner_normals[loop].vector
            turned = tuple(f"{value:.4f}" for value in (c.x, c.z, -c.y))
            corners.append(f"{mesh.loops[loop].vertex_index + 1}/{texture.setdefault(uv, len(texture) + 1)}/{normal.setdefault(turned, len(normal) + 1)}")
        faces.append("f " + " ".join(corners))
    lines += ["vt " + " ".join(uv) for uv in texture]
    lines += ["vn " + " ".join(n) for n in normal]
    path.write_text("\n".join(lines + faces) + "\n", newline="\n")
    count = len(mesh.polygons)
    evaluated.to_mesh_clear()
    return count


LOOKS = {"main": ((0.16, 0.17, 0.20), 0.45, 0), "soft": ((0.62, 0.10, 0.20), 0.7, 0), "dark": ((0.012, 0.012, 0.014), 0.45, 0),
         "accent": ((0.05, 0.75, 1.0), 0.3, 3)}
CARDBOARD = {"carton", "carton_open", "shopping_bag"}


def preview(name, items, folder):
    scene = bpy.context.scene
    points = [item.matrix_world @ Vector(c) for _, item in items for c in item.bound_box]
    low = Vector([min(p[a] for p in points) for a in range(3)])
    high = Vector([max(p[a] for p in points) for a in range(3)])
    middle, size = (low + high) * 0.5, (high - low).length
    for part, item in items:
        color, rough, glow = LOOKS[part]
        if part == "main" and name in CARDBOARD:
            color, rough = (0.42, 0.28, 0.15), 0.9
        material = bpy.data.materials.new(part)
        material.use_nodes = True
        node = next(n for n in material.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
        node.inputs["Base Color"].default_value = (*color, 1)
        node.inputs["Roughness"].default_value = rough
        if glow:
            node.inputs["Emission Color"].default_value = (*color, 1)
            node.inputs["Emission Strength"].default_value = glow
        item.data.materials.append(material)
    extra = []
    floor = bpy.data.meshes.new("floor")
    s = size * 6
    floor.from_pydata([(-s, -s, 0), (s, -s, 0), (s, s, 0), (-s, s, 0)], [], [(0, 1, 2, 3)])
    extra.append(bpy.data.objects.new("floor", floor))
    for at, power in (((-1.2, -1.6, 2.0), 90), ((1.8, -0.8, 1.2), 40), ((0.3, 1.6, 1.8), 40)):
        light = bpy.data.lights.new("light", "AREA")
        light.size = size
        light.energy = power * size * size
        lamp = bpy.data.objects.new("light", light)
        lamp.location = middle + Vector(at) * size
        lamp.rotation_euler = (middle - lamp.location).to_track_quat("-Z", "Y").to_euler()
        extra.append(lamp)
    camera = bpy.data.objects.new("camera", bpy.data.cameras.new("camera"))
    camera.data.lens = 60
    camera.location = middle + Vector((0.95, -1.75, 0.85)) * size
    camera.rotation_euler = (middle - camera.location).to_track_quat("-Z", "Y").to_euler()
    extra.append(camera)
    for item in extra:
        scene.collection.objects.link(item)
    scene.camera = camera
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 48
    scene.render.resolution_x = scene.render.resolution_y = 640
    scene.render.filepath = str(pathlib.Path(folder).resolve() / f"{name}.png")
    bpy.ops.render.render(write_still=True)
    for item in extra:
        bpy.data.objects.remove(item)


def main():
    arguments = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    folder = None
    if "--preview" in arguments:
        at = arguments.index("--preview")
        folder = arguments[at + 1]
        del arguments[at:at + 2]
    for name in arguments or MODELS:
        for item in list(bpy.data.objects):
            bpy.data.objects.remove(item)
        model = MODELS[name]()
        items = [(part, joined(name + "_" + part, meshes)) for part, meshes in model.parts.items() if meshes]
        counts = []
        for part, item in items:
            counts.append(f"{part} {write_obj(item, OUT / (name + ('' if part == 'main' else '_' + part) + '.obj'))}")
        points = [Vector(c) for _, item in items for c in item.bound_box]
        size = [max(p[a] for p in points) - min(p[a] for p in points) for a in (0, 2, 1)]
        print(f"@@ {name}: {size[0]:.3f} x {size[1]:.3f} x {size[2]:.3f} m, triangles {', '.join(counts)}")
        if folder:
            preview(name, items, folder)


main()
