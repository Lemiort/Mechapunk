"""Puts characters together from parts.json and compares their shape with the finished ones, both drawn in plain grey (the parts carry the model's own colours).

    blender -b --factory-startup --python check_robots.py -- <parts folder> <picture folder> 1,17,34
"""
import bpy, sys, os, json, numpy as np
from mathutils import Vector
PARTS, OUT, NUM = sys.argv[-3:]; ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))).replace("\\", "/"); os.makedirs(OUT, exist_ok=True); PLAN = json.load(open(PARTS + "/parts.json"))
with bpy.data.libraries.load(ROOT + "/robot_rigged.blend", link=False) as (a, c): c.scenes = ["Robot"]
sc = bpy.data.scenes["Robot"]; bpy.context.window.scene = sc; vl = sc.view_layers[0]
for o in list(sc.objects):
    if o.type in ("MESH", "ARMATURE"): bpy.data.objects.remove(o)
grey = bpy.data.materials.new("grey"); grey.use_nodes = True
def load(path): old = set(bpy.data.objects); bpy.ops.import_scene.gltf(filepath=path); return [o for o in bpy.data.objects if o not in old]
def pixels(fn): i = bpy.data.images.load(fn); a = np.array(i.pixels[:]).reshape(-1, 4)[:, :3]; bpy.data.images.remove(i); return a
def shot(loc, tgt, lens, w, h, fn):
    c = sc.camera; c.data.lens = lens; c.location = loc; c.rotation_euler = (Vector(tgt) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler(); r = sc.render; r.resolution_x, r.resolution_y, r.resolution_percentage = w, h, 100; r.image_settings.file_format = 'PNG'; r.filepath = fn; sc.eevee.taa_render_samples = 16; bpy.ops.render.render(write_still=True)
ACT = {}
for k in ("Idle", "Walk", "Run"):
    acts = set(bpy.data.actions); new = load(f"{ROOT}/export/Animations/Anim_{k}.glb"); ACT[k] = [a for a in bpy.data.actions if a not in acts][0]; ACT[k].use_fake_user = True
    for o in new: bpy.data.objects.remove(o)
for n in NUM.split(","):
    R = PLAN["robots"][int(n) - 1]; whole = load(f"{ROOT}/export/Characters/{R['name']}.glb"); parts = []
    for pid, fit in R["parts"]:
        new = load(f"{PARTS}/{pid}/{pid}.gltf"); want = [f"{pid}__{fit}_LOD{L}" for L in range(6)]; got = [o for o in new if o.type == "MESH" and o.name.split(".")[0] in want]
        for o in new:
            if o.type == "MESH" and o not in got: bpy.data.objects.remove(o)
            elif o.type == "MESH": o["part"] = pid; parts.append(o)
            else: parts.append(o)
        if not got: print("@@ MISSING", pid, fit)
    rigs = [o for o in whole + parts if o.type == "ARMATURE"]
    for v, clip, frame, loc, tgt in (("idle", "Idle", 20, (1.9, -5, 1.35), (0, 0, .95)), ("run", "Run", 5, (-1.9, 5, 1.5), (0, 0, .95))):
        for r in rigs: r.animation_data_create(); r.animation_data.action = ACT[clip]; r.animation_data.action_slot = ACT[clip].slots[0]
        sc.frame_set(frame); vl.update()
        for L in ((0, 2) if v == "idle" else (0,)):
            f = []
            for kind in ("whole", "parts", "colour"):
                vl.material_override = None if kind == "colour" else grey
                for o in whole + parts:
                    if o.type == "MESH": o.hide_render = not (o in (whole if kind == "whole" else parts) and o.name.split(".")[0].endswith("LOD%d" % L))
                fn = f"{OUT}/{n}_{v}_LOD{L}_{kind}.png"; shot(loc, tgt, 95, 400, 633, fn); f.append(pixels(fn))
            print("@@ %s %s LOD%d shape clearly different %.2f%%" % (R["name"], v, L, 100 * (np.abs(f[0] - f[1]).max(1) > .1).mean()), flush=True)
    vl.material_override = None
    for o in whole + parts: bpy.data.objects.remove(o)
    for b in (bpy.data.meshes, bpy.data.armatures, bpy.data.images):
        for x in [x for x in b if not x.users]: b.remove(x)
print("@@ checked")
