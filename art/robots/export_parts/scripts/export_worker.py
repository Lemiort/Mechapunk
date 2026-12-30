"""Exports the parts listed in parts.json: one .gltf for each part, with every fit at LOD0 ... LOD5 and one set of textures for each level"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from partlib import *
OUT, ONLY = sys.argv[-2:]; PLAN = json.load(open(OUT + "/parts.json")); ONLY = [] if ONLY == "all" else ONLY.split(",")
SK, XS = clean_skeleton(); explib.XS = XS; setup_cycles(); scheme_from_mesh(); A = clips(SRC_DIR + "/clips"); pose = lambda a, f: lambda: play(a, f)
POSES = [lambda: play(None, 1), lambda: relaxed(), pose(A["walk"], 4), pose(A["walk"], 18), pose(A["run"], 5), pose(A["run"], 15), pose(A["samba"], 120), pose(A["samba"], 300), pose(A["samba"], 450)]
SIZES = TEX
def area(m): a = np.empty(len(m.polygons)); m.polygons.foreach_get("area", a); return float(a.sum())
def drop(q): m = q.data; bpy.data.objects.remove(q); bpy.data.meshes.remove(m)
def fetch(members, context, L, name):
    put_on(context); have = [n for n in members if len((bpy.data.objects[n].get("lod %d" % L) or bpy.data.objects[n].data).polygons)]
    if not have: return None
    WD["lod_objects"] = lambda: [bpy.data.objects[n] for n in have]; q = gather(L, name); WD["lod_objects"] = all_objects; m = q.data
    assert len(m.loops) == 3 * len(m.polygons), (name, "not triangles"); a = m.attributes.new("fid", 'INT', 'FACE'); a.data.foreach_set("value", np.arange(len(m.polygons), dtype=np.int32)); return q
def shown(q, poses):
    """which faces can be seen from outside when the part is alone"""
    c = bpy.data.objects.new("test", q.data.copy()); XS.collection.objects.link(c)
    for g in q.vertex_groups: c.vertex_groups.new(name=g.name)
    n = len(c.data.polygons); drop_hidden(c, poses); ok = np.zeros(n, bool); f = np.empty(len(c.data.polygons), np.int32); c.data.attributes["fid"].data.foreach_get("value", f); ok[f] = True; drop(c); return ok
def keep(q, ok):
    import bmesh; m = q.data; bm = bmesh.new(); bm.from_mesh(m); bm.faces.ensure_lookup_table(); bmesh.ops.delete(bm, geom=[bm.faces[i] for i in np.flatnonzero(~ok)], context='FACES'); bm.to_mesh(m); bm.free(); m.attributes.remove(m.attributes["fid"])
# the size of one whole dressed robot, so that parts get as many pixels as they have on the finished characters
put_on(15); WD["lod_objects"] = all_objects; q = gather(1, "all"); covered(q); drop_hidden(q, POSES[:3]); WHOLE = area(q.data); drop(q); os.makedirs(OUT + "/_temp/lock", exist_ok=True)
for part in PLAN["parts"]:
    pid = part["name"]; folder = f"{OUT}/{pid}"
    if (ONLY and pid not in ONLY) or os.path.exists(f"{folder}/{pid}.gltf"): continue
    try: os.mkdir(f"{OUT}/_temp/lock/{pid}")
    except FileExistsError: continue
    t0 = time.time(); os.makedirs(folder + "/textures", exist_ok=True); objs = []; tris = []; sizes = []; share = None; F = part["fits"]
    bodies = {}
    for k, f in enumerate(F): bodies.setdefault(CONTEXTS[f["context"]]["body"], k)
    test = sorted(set(bodies.values()))
    for L in range(6):
        Q = [fetch(part["objects"], f["context"], L, f"{pid}__{f['fit']}_LOD{L}") for f in F]
        if Q[0] is None or not len(Q[0].data.polygons): [drop(q) for q in Q if q]; tris.append(0); sizes.append(0); continue
        n = len(Q[0].data.polygons); loops = lambda q: np.array([l.vertex_index for l in q.data.loops])
        first = loops(Q[0]); assert all(len(q.data.polygons) == n and (loops(q) == first).all() for q in Q), (pid, L, "fits differ in more than shape")
        ok = np.zeros(n, bool)
        for k in test: ok |= shown(Q[k], POSES if L < 4 else POSES[:3])
        if not ok.any(): [drop(q) for q in Q]; tris.append(0); sizes.append(0); continue
        for q in Q: keep(q, ok)
        if share is None: share = area(Q[0].data) / WHOLE
        size = int(min(SIZES[L], max(32, 2 ** round(math.log2(SIZES[L] * math.sqrt(share)))))); explib.TEX = tuple(size if i == L else s for i, s in enumerate(SIZES))
        unwrap(Q[0], size); u = np.empty(len(Q[0].data.loops) * 2); Q[0].data.uv_layers["Atlas"].uv.foreach_get("vector", u); first = loops(Q[0])
        for q in Q[1:]: assert (loops(q) == first).all(), (pid, L, "corner order"); q.data.uv_layers.new(name="Atlas").uv.foreach_set("vector", u)
        im = bake(Q[0], L, f"{pid}_LOD{L}", folder + "/textures"); mat = body_mat(f"{pid}_LOD{L}", im, any(x.name.endswith(" 2s") for x in Q[0].data.materials)); tris.append([finish(q, mat) for q in Q][0]); sizes.append(size)
        for q in Q: q.parent = SK; q.modifiers.new("Armature", "ARMATURE").object = SK; objs.append(q)
    bpy.context.window.scene = XS; bpy.ops.object.select_all(action='DESELECT')
    for o in [SK] + objs: o.hide_set(False); o.select_set(True)
    XS.view_layers[0].objects.active = SK
    bpy.ops.export_scene.gltf(filepath=f"{folder}/{pid}.gltf", export_format='GLTF_SEPARATE', export_keep_originals=True, use_selection=True, use_active_scene=True, export_yup=True, export_animations=False, export_skins=True, export_morph=False, export_tangents=True, export_image_format='AUTO', export_extras=False, export_influence_nb=4)
    bpy.context.window.scene = sc
    for o in objs: drop(o)
    json.dump(dict(name=pid, fits=[f["fit"] for f in F], triangles=tris, texture=sizes), open(f"{OUT}/_temp/{pid}.json", "w")); print("@@", pid, "fits", len(F), "tris", tris, "texture", sizes, round(time.time() - t0), "s", flush=True)
print("@@ worker done")
