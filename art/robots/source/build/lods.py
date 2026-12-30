
# ---------- levels of detail ----------
# Every part and garment keeps its full mesh and has simpler ones for the game: same skeleton weights, body fits, UVs, wear mask and materials.
# They are stored on the object as custom properties "lod full", "lod 0" ... "lod 5"; switching only changes which mesh the object shows.
# LOD0-LOD3 are for the close views, LOD4 and LOD5 for the city from above, where a robot is 50 to 14 pixels tall.
#             allowed surface error in mm (body, clothes), smallest separate piece kept in mm (below 1: the largest pieces that make up this share of what is seen), faces dropped when less than this share of them is open to view, whole parts smaller than this many mm left out
LOD_LEVELS = ((.5, .7, 0, .0), (1.5, 2., 9, .03), (4., 3.8, 22, .08), (9., 7.5, 45, .15), (20., 15., .93, .2, 75), (45., 36., .84, .25, 125))
def lod_objects(): return [o for o in bpy.data.objects if o.type == 'MESH' and ("label" in o or "part_slot" in o or "zone" in o or o.name.startswith("MP_")) and any(m.type == 'ARMATURE' and m.object == rig() for m in o.modifiers)]
def lod_full(o): return o.get("lod full") or o.data
def tri_count(me): return len(me.loops) - 2 * len(me.polygons)

def glows(m):
    if not m: return False
    if any(k in m.name for k in ("Glow", "Eyes", "Voice", "Neon")): return True
    b = next((n for n in m.node_tree.nodes if n.type == 'BSDF_PRINCIPLED'), None) if m.node_tree else None; s = b.inputs.get("Emission Strength") if b else None
    return bool(s and (s.is_linked or s.default_value > .2) and (b.inputs["Emission Color"].is_linked or max(b.inputs["Emission Color"].default_value[:3]) > .05))

def two_sided(m):
    """copy of a material that is also drawn from behind, for the far levels that have no lining"""
    c = bpy.data.materials.get(m.name + " 2s")
    if not c: c = m.copy(); c.name = m.name + " 2s"; c.use_backface_culling = False; c.use_backface_culling_shadow = False
    return c

def fix_inside_out(me):
    """turns closed pieces whose faces look inwards the right way round; returns how many faces were turned"""
    import numpy as np
    S = _lod_source(me, False); c = S["co"][S["tv"]]; vol = np.zeros(len(S["size"])); isl = S["isl"][S["tv"][:, 0]]; mid = np.zeros((len(vol), 3)); cnt = np.bincount(S["isl"], minlength=len(vol)); np.add.at(mid, S["isl"], S["co"]); mid /= cnt[:, None]; c = c - mid[isl][:, None]
    np.add.at(vol, isl, (c[:, 0] * np.cross(c[:, 1], c[:, 2])).sum(1) / 6); lv = S["lv"]; E = {}
    a, b = lv, np.empty_like(lv); nx = np.arange(len(lv)) + 1; e_ = np.r_[S["ls"][1:], len(lv)] - 1; nx[e_] = S["ls"]; b = lv[nx]; k = np.minimum(a, b) * len(S["co"]) + np.maximum(a, b); u, inv, n = np.unique(k, return_inverse=True, return_counts=True); op = np.zeros(len(vol), bool); op[S["isl"][a[n[inv] != 2]]] = True      # pieces with an open border have no inside
    bad = (vol < -1e-12) & ~op; from mathutils.bvhtree import BVHTree; tree = BVHTree.FromPolygons(S["co"].tolist(), S["tv"].tolist()); rs = np.random.default_rng(0)
    for i in np.where(op & (np.bincount(S["pisl"], minlength=len(vol)) > 30))[0]:      # open ones: turned when they only see their own inside
        q = rs.choice(np.where(S["pisl"] == i)[0], 60); fr = [0, 0]
        for j in q:
            nrm = Vector(S["pn"][j]); ax = nrm.orthogonal().normalized(); bx = nrm.cross(ax)
            for sg in (0, 1):
                d0 = nrm * (1 - 2 * sg); o0 = Vector(S["pc"][j]) + d0 * 2e-4; fr[sg] += sum(tree.ray_cast(o0, (d0 + ax * u_ + bx * w_).normalized(), .6)[0] is None for u_, w_ in ((0, 0), (.6, 0), (-.6, 0), (0, .6), (0, -.6)))
        bad[i] = fr[0] < 30 and fr[1] > 120
    f = np.where(bad[S["pisl"]])[0]
    if len(f):
        cn = {}; ln = S["ln"]; ends = np.r_[S["ls"], len(lv)]
        for i in f:
            for l in range(ends[i], ends[i + 1]): cn[(i, lv[l])] = -ln[l]
        for i in f: me.polygons[i].flip()
        me.update(); new = ln.copy(); me.loops.foreach_get("vertex_index", lv)
        for i in f:
            for l in range(ends[i], ends[i + 1]): new[l] = cn[(i, lv[l])]
        me.normals_split_custom_set(new.tolist())
    return len(f)

def _lod_source(me, full=True):
    import numpy as np
    from mathutils.bvhtree import BVHTree
    n = len(me.vertices); co = np.empty(n * 3); me.vertices.foreach_get("co", co); co = co.reshape(-1, 3)
    me.calc_loop_triangles(); T = len(me.loop_triangles); tv = np.empty(T * 3, int); tl = np.empty(T * 3, int); tp = np.empty(T, int)
    me.loop_triangles.foreach_get("vertices", tv); me.loop_triangles.foreach_get("loops", tl); me.loop_triangles.foreach_get("polygon_index", tp); tv = tv.reshape(-1, 3); tl = tl.reshape(-1, 3)
    ln = np.empty(len(me.loops) * 3); me.corner_normals.foreach_get("vector", ln); ln = ln.reshape(-1, 3)
    P = len(me.polygons); pn = np.empty(P * 3); pc = np.empty(P * 3); pa = np.empty(P); me.polygons.foreach_get("normal", pn); me.polygons.foreach_get("center", pc); me.polygons.foreach_get("area", pa); pn = pn.reshape(-1, 3); pc = pc.reshape(-1, 3)
    # how open to view every face is: rays that leave the part without hitting it
    tree = BVHTree.FromPolygons(co.tolist(), tv.tolist()); R = 18; k = np.arange(R) + .5; z = 1 - k / R * .95; a = k * 2.399963; s = np.sqrt(1 - z * z); D = np.c_[s * np.cos(a), s * np.sin(a), z]
    if not full: D = D[:0]
    h = np.where(np.abs(pn[:, :1]) < .8, np.array([[1., 0, 0]]), np.array([[0, 1., 0]])); tx = np.cross(h, pn); tx /= np.maximum(np.linalg.norm(tx, axis=1), 1e-9)[:, None]; ty = np.cross(pn, tx); see = np.zeros(P)
    org = (pc + pn * 2e-4).tolist()
    for d in D:
        W = (tx * d[0] + ty * d[1] + pn * d[2]).tolist(); see += np.fromiter((tree.ray_cast(Vector(p), Vector(w), .6)[0] is None for p, w in zip(org, W)), bool, P)
    see /= R
    # separate pieces
    E = np.empty(len(me.edges) * 2, int); me.edges.foreach_get("vertices", E); E = E.reshape(-1, 2); isl = np.arange(n)
    while True:
        q = isl.copy(); m = np.minimum(isl[E[:, 0]], isl[E[:, 1]]); np.minimum.at(isl, E[:, 0], m); np.minimum.at(isl, E[:, 1], m); isl = isl[isl]
        if (q == isl).all(): break
    u, isl = np.unique(isl, return_inverse=True); lo = np.full((len(u), 3), 9.); hi = -lo; np.minimum.at(lo, isl, co); np.maximum.at(hi, isl, co)
    ls = np.empty(P, int); me.polygons.foreach_get("loop_start", ls); lv = np.empty(len(me.loops), int); me.loops.foreach_get("vertex_index", lv)
    keys = {}
    if me.shape_keys:
        for kb in me.shape_keys.key_blocks[1:]: q = np.empty(n * 3); kb.data.foreach_get("co", q); keys[kb.name] = q.reshape(-1, 3) - co
    mi = np.empty(P, int); me.polygons.foreach_get("material_index", mi); gl = np.array([glows(m) for m in me.materials] or [False]); main = np.bincount(np.minimum(mi, len(gl) - 1), weights=pa).argmax() if P else 0
    if not full: return dict(co=co, tv=tv, ln=ln, pn=pn, pc=pc, isl=isl, size=np.linalg.norm(hi - lo, axis=1), pisl=isl[lv[ls]], lv=lv, ls=ls)
    G = max((g.group for v in me.vertices for g in v.groups), default=-1) + 1; W = np.zeros((n, G), np.float32)
    for i, v in enumerate(me.vertices):
        for g in v.groups: W[i, g.group] = g.weight
    return dict(co=co, tv=tv, tl=tl, tp=tp, ln=ln, pn=pn, pa=pa, see=see, isl=isl, size=np.linalg.norm(hi - lo, axis=1), pisl=isl[lv[ls]], keys=keys, W=W, lv=lv, ls=ls, glow=gl[np.minimum(mi, len(gl) - 1)], trim=mi != main, pc=pc)

def _bind(tree, co, tri, pts):
    """nearest source triangle and its corner weights for every point"""
    import numpy as np
    H = [tree.find_nearest(p) for p in pts.tolist()]; t = np.array([h[2] for h in H]); q = np.array([h[0][:] for h in H]); A, B, C = (co[tri[t][:, i]] for i in range(3))
    v0, v1, v2 = B - A, C - A, q - A; d = lambda a, b: (a * b).sum(1); d00, d01, d11, d20, d21 = d(v0, v0), d(v0, v1), d(v1, v1), d(v2, v0), d(v2, v1); den = np.maximum(d00 * d11 - d01 * d01, 1e-18)
    v = (d11 * d20 - d01 * d21) / den; w = (d00 * d21 - d01 * d20) / den; b = np.clip(np.c_[1 - v - w, v, w], 0, 1); return t, b / np.maximum(b.sum(1), 1e-9)[:, None]

def _outward(o, S):
    """for every face: +1 when it looks away from the limb it is on, -1 for a lining; and whether another layer lies right behind it"""
    import numpy as np
    from mathutils.bvhtree import BVHTree
    bones = rig().data.bones; A = []; B = []
    for g in o.vertex_groups:
        b = bones.get(g.name)
        if b is None or g.name.startswith("SW"): A.append((0, 0, 0)); B.append((0, 0, 2))      # skirts hang around the middle axis
        else: A.append(b.head_local[:]); B.append(b.tail_local[:])
    A = np.array(A, float).reshape(-1, 3); B = np.array(B, float).reshape(-1, 3); v0 = S["lv"][S["ls"]]; g = S["W"][v0].argmax(1) if len(A) else None; p = S["pc"]
    if g is None: return np.ones(len(p)), np.zeros(len(p), bool), S["pn"]
    a, d = A[g], B[g] - A[g]; t = np.clip(((p - a) * d).sum(1) / np.maximum((d * d).sum(1), 1e-9), 0, 1); r = p - a - d * t[:, None]; out = np.where((r * S["pn"]).sum(1) >= 0, 1., -1.)
    tree = BVHTree.FromPolygons(S["co"].tolist(), S["tv"].tolist()); near = np.fromiter((tree.ray_cast(Vector(q - n * 2e-4), Vector(-n), .009)[0] is not None for q, n in zip(p, S["pn"])), bool, len(p))
    return out, near, r / np.maximum(np.linalg.norm(r, axis=1), 1e-9)[:, None]

def make_lods(o, levels=LOD_LEVELS):
    """builds the simpler meshes of one object and stores them on it; returns the triangle counts"""
    import numpy as np, bmesh
    from mathutils.bvhtree import BVHTree
    me = lod_full(o); S = _lod_source(me); cloth = "label" in o; names = [g.name for g in o.vertex_groups]; out = [tri_count(me)]; made = []; way, near, rad = _outward(o, S) if cloth else (np.ones(len(S["pn"])), np.zeros(len(S["pn"]), bool), S["pn"]); hat = "head" in str(o.get("slots", ""))
    sc = bpy.data.scenes.new("lod tmp"); vl = sc.view_layers[0]; cap = None
    try:
        for L, (eb, ec, small, open_, *tiny) in enumerate(levels):
            diag = np.linalg.norm(np.ptp(S["co"], axis=0)) * 1000
            if tiny and diag < tiny[0] and not S["glow"].any():      # too small to see from there
                new = bpy.data.meshes.new(me.name + ".LOD%d" % L); made.append(new); out.append(0); continue
            tol = (ec if cloth else eb) * .001 * (.4 if o.get("part_slot") in ("face", "jaw") else 1); keep = S["see"] > open_
            pv = np.repeat(np.arange(len(S["pn"])), np.diff(np.r_[S["ls"], len(S["lv"])]))
            for _ in range(4 if L == 0 else 2): nb = np.zeros(len(S["co"]), bool); nb[S["lv"][keep[pv]]] = True; hit = np.zeros(len(keep)); np.add.at(hit, pv, nb[S["lv"]]); keep = keep | (hit >= 1)      # some rings more, so no gap shows at the border
            single = False
            if cloth and L >= 2 and not hat:      # far away the lining is not needed
                k2 = keep & ~((way < 0) & near); single = S["pa"][k2].sum() > .3 * S["pa"][keep].sum(); keep = k2 if single else keep
            area = max(S["pa"][keep].sum(), 1e-9); th = min(small * .001, .3 * np.linalg.norm(np.ptp(S["co"], axis=0)))
            if 0 < small < 1:
                pa = np.bincount(S["pisl"][keep], weights=S["pa"][keep], minlength=len(S["size"])); od_ = np.argsort(-pa); n_ = int(np.searchsorted(np.cumsum(pa[od_]), small * area)) + 1; ki = np.zeros(len(pa), bool); ki[od_[:n_]] = True
                gi = np.zeros(len(pa), bool); gi[S["pisl"][S["glow"] & keep]] = True; ki |= gi & ((pa > (.004 if small > .9 else .015) * area) | (o.get("part_slot") == "face")); keep = keep & ki[S["pisl"]]; th = 0
            while th > .002:      # drop small pieces, but always leave a fair share of what is seen
                k2 = keep & ((S["size"][S["pisl"]] >= th) | S["glow"])
                if S["pa"][k2].sum() > (.75, .75, .5, .3, .3, .3)[min(L, 5)] * area: keep = k2; break
                th *= .7
            m = me.copy(); t = bpy.data.objects.new("lod tmp", m); sc.collection.objects.link(t)
            if m.shape_keys: t.shape_key_clear()
            bm = bmesh.new(); bm.from_mesh(m); bm.faces.ensure_lookup_table(); bmesh.ops.delete(bm, geom=[bm.faces[i] for i in np.where(~keep)[0]], context='FACES'); bmesh.ops.triangulate(bm, faces=bm.faces[:]); bm.to_mesh(m); N = len(bm.faces); bm.free()
            md = t.modifiers.new("d", 'DECIMATE'); md.use_collapse_triangulate = True
            used = np.unique(S["tv"][keep[S["tp"]]]); rs = np.random.default_rng(1); fk = np.where(keep)[0]; pr = S["pa"][fk] / S["pa"][fk].sum(); smp = np.r_[S["co"][rs.permutation(used)[:2200]], S["pc"][rs.choice(fk, 1500, p=pr)]].tolist()
            def test(r):
                md.ratio = r; vl.update(); e = t.evaluated_get(vl.depsgraph).data; nv = len(e.vertices); c = np.empty(nv * 3); e.vertices.foreach_get("co", c); T = BVHTree.FromPolygons(c.reshape(-1, 3).tolist(), [p.vertices[:] for p in e.polygons]); 
                if not len(e.polygons): return False
                d = np.sort([T.find_nearest(p)[3] for p in smp]); return d[int(.95 * (len(d) - 1))] <= tol and d[int(.995 * (len(d) - 1))] <= 2.5 * tol
            lo, hi = np.log(max(12 / N, .002)), np.log(min(1., (cap or N) / N)); best = np.exp(hi)
            for _ in range(7):
                mid = (lo + hi) / 2
                if test(np.exp(mid)): hi = mid; best = np.exp(mid)
                else: lo = mid
            md.ratio = best; vl.update(); dg = vl.depsgraph; new = bpy.data.meshes.new_from_object(t.evaluated_get(dg), preserve_all_data_layers=True, depsgraph=dg); bpy.data.objects.remove(t); bpy.data.meshes.remove(m)
            new.validate(); cap = len(new.polygons); nv = len(new.vertices); new.name = me.name.split(".LOD")[0] + ".LOD%d" % L
            # everything else comes from the nearest spot on the full mesh
            sel = np.where(keep[S["tp"]])[0]; tri = S["tv"][sel]; tree = BVHTree.FromPolygons(S["co"].tolist(), tri.tolist()); c = np.empty(nv * 3); new.vertices.foreach_get("co", c); c = c.reshape(-1, 3); ti, b = _bind(tree, S["co"], tri, c); mix = lambda X: (X[tri[ti]] * b[:, :, None]).sum(1)
            P = len(new.polygons); vi = np.empty(P * 3, int); new.polygons.foreach_get("vertices", vi); vi = vi.reshape(-1, 3); sn = (S["ln"][S["tl"][sel][ti]] * b[:, :, None]).sum(1); sn /= np.maximum(np.linalg.norm(sn, axis=1), 1e-9)[:, None]
            # layers must not cut through each other: clothes end up just outside their full shape, body parts just inside
            for _ in range(4):
                T2 = BVHTree.FromPolygons(c.tolist(), vi.tolist()); need = np.zeros(nv)
                if cloth:
                    fo = fk[(way[fk] > 0) & ~S["trim"][fk]]; fo = fo if len(fo) > 20 else fk; smpn = S["pn"][fo]; pts = S["pc"][fo]
                    if len(pts) > 6000: j = rs.choice(len(pts), 6000, replace=False); pts = pts[j]; smpn = smpn[j]
                    ta, ba = _bind(T2, c, vi, pts); q = (c[vi[ta]] * ba[:, :, None]).sum(1); dep = ((pts - q) * smpn).sum(1); f2 = c[vi[ta]]; fnn = np.cross(f2[:, 1] - f2[:, 0], f2[:, 2] - f2[:, 0]); ok = (fnn * smpn).sum(1) > 0
                    for a_ in range(3): np.maximum.at(need, vi[ta][:, a_], np.where(ok & (ba[:, a_] > .12), dep, 0))
                    c = c + sn * np.clip(need, 0, min(tol, .01))[:, None] * .7
                else:
                    B_ = np.array([[1/3] * 3, [.5, .5, 0], [0, .5, .5], [.5, 0, .5], [1, 0, 0], [0, 1, 0], [0, 0, 1]]); pts = np.einsum("kj,tjd->tkd", B_, c[vi]).reshape(-1, 3); ta, ba = _bind(tree, S["co"], tri, pts); q = (S["co"][tri[ta]] * ba[:, :, None]).sum(1); nn = S["pn"][S["tp"][sel][ta]]; dep = ((pts - q) * nn).sum(1).reshape(P, 7)
                    for a_ in range(3): np.maximum.at(need, vi[:, a_], np.max(dep[:, [0, 1 + a_, 1 + (a_ + 2) % 3, 4 + a_]], axis=1))
                    c = c - sn * np.clip(need, 0, min(tol, .01))[:, None] * .7
            pt = min(tol, .01); sp = S["tp"][sel][ti]; od = sn * way[sp][:, None]; lin = (way[sp] < 0) & near[sp]; c = c + od * (np.where(lin, -.45, S["trim"][sp] * (.35 if cloth else .1)) * pt + (~lin) * S["glow"][sp] * pt * (.35 if cloth else .5))[:, None]; tk = od + rad[sp]; tk /= np.maximum(np.linalg.norm(tk, axis=1), .3)[:, None]; new.vertices.foreach_set("co", c.ravel()); new.update()
            ob = bpy.data.objects.new("lod tmp", new); ob.vertex_groups.clear(); vg = [ob.vertex_groups.new(name=x) for x in names]
            if len(names):
                w = mix(S["W"]); top = np.argsort(-w, axis=1)[:, :4]; x = np.take_along_axis(w, top, 1); x[x < .01] = 0; x /= np.maximum(x.sum(1), 1e-9)[:, None]
                for i in range(nv):
                    for g, a in zip(top[i], x[i]):
                        if a > 0: vg[g].add([i], float(a), 'REPLACE')
            fc = c[vi]; cen = fc.mean(1, keepdims=True); fn = np.cross(fc[:, 1] - fc[:, 0], fc[:, 2] - fc[:, 0]); fn /= np.maximum(np.linalg.norm(fn, axis=1), 1e-12)[:, None]
            q = (fc * .85 + cen * .15).reshape(-1, 3); ti2, b2 = _bind(tree, S["co"], tri, q); nr = (S["ln"][S["tl"][sel][ti2]] * b2[:, :, None]).sum(1); nr /= np.maximum(np.linalg.norm(nr, axis=1), 1e-9)[:, None]; F = np.repeat(fn, 3, 0); bad = (nr * F).sum(1) < .35; nr[bad] = F[bad]; vf = vi.ravel()
            for _ in range(2):      # corners of one vertex that nearly agree share one normal, so the surface stays smooth in every body shape
                m_ = np.zeros((nv, 3)); np.add.at(m_, vf, nr); m_ /= np.maximum(np.linalg.norm(m_, axis=1), 1e-9)[:, None]; ag = (nr * m_[vf]).sum(1) > .86; m_ = np.zeros((nv, 3)); np.add.at(m_, vf[ag], nr[ag]); m_ /= np.maximum(np.linalg.norm(m_, axis=1), 1e-9)[:, None]; nr[ag] = m_[vf][ag]
            at = new.attributes.get("sharp_edge")
            if at: new.attributes.remove(at)
            new.polygons.foreach_set("use_smooth", np.ones(P, bool)); new.normals_split_custom_set(nr.tolist())
            if S["keys"]:
                ob.shape_key_add(name="Basis", from_mix=False)
                for k, dlt in S["keys"].items(): ob.shape_key_add(name=k, from_mix=False).data.foreach_set("co", (c + mix(dlt) - (tk * pt * 1.4 if k.startswith("under ") else 0)).ravel())      # one more notch under outer layers
            if single:
                for i, x in enumerate(new.materials):
                    if x and x.use_backface_culling: new.materials[i] = two_sided(x)
            bpy.data.objects.remove(ob); made.append(new); out.append(P)
    finally: bpy.data.scenes.remove(sc)
    o["lod full"] = me
    for L, m in enumerate(made):
        old = o.get("lod %d" % L); o["lod %d" % L] = m; nm = me.name + ".LOD%d" % L
        if old and old != m:
            if o.data == old: o.data = m
            bpy.data.meshes.remove(old)
        m.name = nm
    return out

def show_lod(level):
    """-1 = full detail, 0 ... 5 = game levels; parts without that level keep their full mesh"""
    for o in lod_objects():
        full = o.get("lod full")
        if full: o.data = full if level < 0 else (o.get("lod %d" % level) or full)
    rig()["lod shown"] = level; link()

class MP_OT_show_lod(bpy.types.Operator):
    bl_idname = "robot.show_lod"; bl_label = "Show this level of detail"; bl_options = {'REGISTER', 'UNDO'}; bl_description = "Show the full model, or one of the simpler levels for the game"
    level: bpy.props.IntProperty()
    def execute(self, context): show_lod(self.level); return {'FINISHED'}
class MP_OT_make_lods(bpy.types.Operator):
    bl_idname = "robot.make_lods"; bl_label = "Make LODs for selected"; bl_options = {'REGISTER', 'UNDO'}; bl_description = "Build or rebuild the simpler levels of the selected parts and clothes. Do this after adding or editing one"
    def execute(self, context):
        ok = lod_objects(); obs = [o for o in context.selected_objects if o in ok]
        if not obs: self.report({'ERROR'}, "Select a robot part or a garment first"); return {'CANCELLED'}
        for o in obs: n = make_lods(o)
        show_lod(rig().get("lod shown", -1)); self.report({'INFO'}, "%d done. Last: %s triangles" % (len(obs), " > ".join(map(str, n)))); return {'FINISHED'}
class MP_PT_lods(_Panel, bpy.types.Panel):
    bl_label = "Level of detail"; bl_idname = "MP_PT_lods"
    def draw(self, context):
        now = rig().get("lod shown", -1); r = self.layout.row(align=True)
        for L in range(-1, len(LOD_LEVELS)): r.operator("robot.show_lod", text="Full" if L < 0 else "LOD%d" % L, depress=L == now).level = L
        vis = [o for o in lod_objects() if o.visible_get() and len(o.data.polygons)]; self.layout.label(text="{:,} triangles, {} objects".format(sum(tri_count(o.data) for o in vis), len(vis)))
        self.layout.operator("robot.make_lods", icon='MOD_DECIM')
