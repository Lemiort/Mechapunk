
# ---------- cloth swing ----------
# 12 chains of bones (SWG_<degrees from the front>_<level>) hang from the hips. All skirts and coats share them.
# "Bake" simulates them against the legs for the scene's frame range and stores plain keyframes on the NLA track "Cloth swing".
SW_TRACK = "Cloth swing"
def swing_garments(): return [o for o in garments() if worn(o) and any(g.name.startswith("SWG_") for g in o.vertex_groups)]
def swing_key(): return ", ".join(o["label"] for o in swing_garments())
def swing_clear():
    r = rig(); r["swing"] = 0.0; ad = r.animation_data
    if ad:
        for t in [t for t in ad.nla_tracks if t.name == SW_TRACK]:
            acts = {s.action for s in t.strips if s.action}; ad.nla_tracks.remove(t)
            for a in acts:
                if a.users - int(a.use_fake_user) <= 0: bpy.data.actions.remove(a)
    refresh()

def _rest_shapes(r, chains, L, Z):
    """radius of the innermost worn skirt at every node, its hem, and leg thickness, all read from the meshes in the rest pose"""
    import numpy as np
    vl = bpy.context.view_layer; old = r.data.pose_position; r.data.pose_position = 'REST'; vl.update(); dg = bpy.context.evaluated_depsgraph_get()
    C = len(chains); cloth = []; legs = []; sw = {o.name for o in swing_garments()}
    try:
        for o in bpy.context.scene.objects:
            if o.type != 'MESH' or not o.visible_get() or o.parent != r: continue
            e = o.evaluated_get(dg); me = e.to_mesh(); P = np.empty(len(me.vertices) * 3); me.vertices.foreach_get("co", P); P = P.reshape(-1, 3)
            mw = np.array(r.matrix_world.inverted() @ o.matrix_world); P = P @ mw[:3, :3].T + mw[:3, 3]; e.to_mesh_clear()
            if o.name in sw: cloth.append(P[P[:, 2] < 1.01])
            elif len(P) and P[:, 2].min() < .85:
                gi = {g.index for g in o.vertex_groups if g.name.endswith(("UpLeg", "Leg", "Foot", "ToeBase"))}
                if len(P) == len(o.data.vertices): m = np.fromiter((sum(g.weight for g in v.groups if g.group in gi) > .6 for v in o.data.vertices), bool, len(P)); legs.append(P[m])
    finally: r.data.pose_position = old; vl.update()
    A = np.concatenate(cloth); hem = max(float(np.percentile(A[:, 2], .5)), Z[-1]); q = np.stack([A[:, 0], -(A[:, 1] - .010)], 1); th = np.arctan2(q[:, 0], q[:, 1]); rad = np.hypot(q[:, 0], q[:, 1])
    R = np.full((L + 1, C), np.nan); base = np.array([[np.hypot(.150 * np.sin(a), .120 * np.cos(a)) for a in chains]] * (L + 1))
    for l in range(L + 1):
        z = max(Z[l], hem + .01)
        for c, a in enumerate(chains):
            m = (np.abs(A[:, 2] - z) < .025) & (np.abs((th - a + np.pi) % (2 * np.pi) - np.pi) < np.pi / C)
            if m.sum() > 5: R[l, c] = np.percentile(rad[m], 12)
        ok = ~np.isnan(R[l])
        R[l] = np.interp(np.arange(C), np.concatenate([np.flatnonzero(ok) - C, np.flatnonzero(ok), np.flatnonzero(ok) + C]), np.tile(R[l][ok], 3)) if ok.any() else (R[l - 1] if l else base[l])
    for l in range(1, L + 1): q = R[l]; q = np.median([np.roll(q, -1), q, np.roll(q, 1)], 0) if l == L else q; R[l] = np.maximum(.75 * q + .125 * (np.roll(q, 1) + np.roll(q, -1)), .85 * R[l - 1])
    tie = np.ones((L + 1, C))                                                              # neighbours are not tied across a slit or an open front
    for l in range(1, L + 1):
        z = max(Z[l], hem + .03); m = np.abs(A[:, 2] - z) < .02
        if not m.any(): continue
        t = np.sort(th[m] % (2 * np.pi)); t = np.concatenate([t[-1:] - 2 * np.pi, t, t[:1] + 2 * np.pi]); wide = np.flatnonzero(np.diff(t) * np.median(rad[m]) > .018)
        for i in wide:                                                                     # a real gap: untie the pair of chains around its middle
            tie[l, int(((t[i] + t[i + 1]) / 2 % (2 * np.pi)) / (2 * np.pi) * C) % C] = 0
    B = np.concatenate(legs) if legs else np.zeros((0, 3)); zb = np.linspace(.06, .92, 18); thick = {}
    for s, sg in (("Left", 1), ("Right", -1)):
        v = []
        for z in zb:
            m = (B[:, 0] * sg > 0) & (np.abs(B[:, 2] - z) < .03) if len(B) else np.zeros(0, bool)
            d = np.hypot(B[m, 0] - sg * .098, B[m, 1] - .004); d = d[d < .15]; v.append(np.percentile(d, 97 if z > .72 else 92) if len(d) > 5 else .055)
        thick[s] = np.array(v)
    return R, hem, zb, thick, tie

def swing_bake(looseness=.5, progress=None):
    import numpy as np
    r = rig(); sc = bpy.context.scene; f0, f1 = sc.frame_start, sc.frame_end; keep = sc.frame_current; P_ = "mixamorig:"
    if not swing_garments(): raise ValueError("Put on a skirt, dress or long coat first")
    swing_clear(); bones = r.data.bones; ids = sorted({b.name.split("_")[1] for b in bones if b.name.startswith("SWG_")}); C = len(ids)
    L = sum(b.name.startswith("SWG_" + ids[0]) for b in bones); Z = [bones["SWG_%s_%d" % (ids[0], l + 1)].head_local.z for l in range(L)] + [bones["SWG_%s_%d" % (ids[0], L)].tail_local.z]
    ang = np.radians([float(i) for i in ids]); R, hem, zb, thick, tie = _rest_shapes(r, ang, L, Z)
    X0 = np.array([[(R[l, c] * np.sin(ang[c]), .010 - R[l, c] * np.cos(ang[c]), Z[l]) for c in range(C)] for l in range(L + 1)])
    use = next((l for l in range(1, L + 1) if Z[l] <= hem + .02), L)                       # last node that carries cloth
    # ----- legs and hips for every frame
    need = ("Hips", "LeftUpLeg", "LeftLeg", "LeftFoot", "LeftToeBase", "RightUpLeg", "RightLeg", "RightFoot", "RightToeBase"); H = []; J = []
    rest = {n: np.array(bones[P_ + n].matrix_local) for n in need}; inv = np.linalg.inv(rest["Hips"])
    for f in range(f0, f1 + 1):
        sc.frame_set(f); pb = r.evaluated_get(bpy.context.evaluated_depsgraph_get()).pose.bones; H.append(np.array(pb[P_ + "Hips"].matrix) @ inv)
        J.append([list(pb[P_ + s + n].head) for s in ("Left", "Right") for n in ("UpLeg", "Leg", "Foot", "ToeBase")] + [list(pb[P_ + s + "ToeBase"].tail) for s in ("Left", "Right")])
        if progress: progress(.6 * (f - f0) / max(1, f1 - f0))
    H = np.array(H); J = np.array(J); N = len(H); J0 = np.array([list(bones[P_ + s + n].head_local) for s in ("Left", "Right") for n in ("UpLeg", "Leg", "Foot", "ToeBase")] + [list(bones[P_ + s + "ToeBase"].tail_local) for s in ("Left", "Right")])
    CAPS = [(0, 1, 0), (1, 2, 0), (2, 8, 0), (4, 5, 1), (5, 6, 1), (6, 9, 1)]
    # ----- collision points: a finer grid over the cloth, each a mix of nodes
    pts = []
    for lf in np.arange(.5, use + .01, .5):
        z = np.interp(lf, range(L + 1), Z)
        if z < hem - .03: continue
        for cf in np.arange(0, C, .5):
            l0, c0 = min(int(lf), L - 1), int(cf); a, b = lf - l0, cf - c0; w = np.zeros((L + 1) * C)
            for l, x in ((l0, 1 - a), (l0 + 1, a)):
                for c, y in ((c0, 1 - b), ((c0 + 1) % C, b)): w[l * C + c] += x * y
            pts.append((w, 2 * np.pi * cf / C))
    B = np.array([p[0] for p in pts]); th = np.array([p[1] for p in pts]); free = np.ones((L + 1) * C); free[:C] = 0; Bf = B * free; den = np.maximum((Bf * Bf).sum(1), .05); hit_w = np.maximum(Bf.sum(0), 1e-6)
    nrm0 = np.stack([np.sin(th), -np.cos(th), 0 * th], 1); foot = {0: .050, 1: .050}
    def capsules(Q, j, rad_extra=None):
        out = []
        for i, (a, b, s) in enumerate(CAPS):
            A, D = j[a], j[b] - j[a]; t = np.clip(((Q - A) @ D) / max(1e-9, D @ D), 0, 1); d = Q - (A + t[:, None] * D); n = np.linalg.norm(d, axis=1)
            za, zb_ = J0[a][2], J0[b][2]; rr = np.interp(za + t * (zb_ - za), zb, thick["Left" if s == 0 else "Right"]) if i % 3 < 2 else np.full(len(Q), foot[s])
            out.append((d, n, rr))
        return out
    Q0 = B @ X0.reshape(-1, 3); slack = [np.minimum(.030, n - rr) for d, n, rr in capsules(Q0, J0)]
    seg0 = X0[1:] - X0[:-1]; len0 = np.linalg.norm(seg0, axis=2); ring0 = np.linalg.norm(np.roll(X0, -1, 1) - X0, axis=2)
    hi = np.where(tie > 0, 1.55, 3.); BEND, SWAY = np.radians(42), np.radians(62)
    def cone(d, ref, lim):
        """turn the unit vectors d so that they stay within 'lim' of ref"""
        c = (d * ref).sum(1); bad = c < np.cos(lim)
        if bad.any():
            s = d[bad] - c[bad][:, None] * ref[bad]; s /= np.maximum(np.linalg.norm(s, axis=1, keepdims=True), 1e-6); d = d.copy(); d[bad] = ref[bad] * np.cos(lim) + s * np.sin(lim)
        return d
    fps = sc.render.fps / sc.render.fps_base; SUB = max(3, int(round(150 / fps))); dt = 1 / (fps * SUB); lo = min(1., max(0., looseness))
    om = (17 - 11 * lo) * np.linspace(1.35, .85, L); pull = (1 - np.exp(-(om * dt) ** 2))[:, None, None]; damp = np.exp(-(7.5 - 5 * lo) * dt); up = np.clip(np.linspace(.0, .75, L), 0, 1)
    def upright(m):
        y = np.arctan2(m[1, 0] - m[0, 1], m[0, 0] + m[1, 1]); c, s = np.cos(y), np.sin(y); return np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]])
    dir0 = seg0 / len0[..., None]
    def link_(Y, T):
        """keep every link its length, and limit how far it leans and bends"""
        for l in range(use):
            d = Y[l + 1] - Y[l]; d = d / np.maximum(np.linalg.norm(d, axis=1, keepdims=True), 1e-6); d = cone(d, T[l], SWAY)
            if l: d = cone(d, d1, BEND)
            Y[l + 1] = Y[l] + d * len0[l][:, None]; d1 = d
    def step(X, V, h, j):
        yaw = upright(h); top = X0[0] @ h[:3, :3].T + h[:3, 3]; new = X + V * damp; new[0] = top; Y = new.copy()
        for l in range(use):                                                                  # hang back towards the sewn shape, link by link
            m = h[:3, :3] * (1 - up[l]) + yaw * up[l]; Y[l + 1] += (Y[l] + seg0[l] @ m.T - Y[l + 1]) * pull[l]
        nw = nrm0 @ yaw.T; T = [dir0[l] @ (h[:3, :3] * (1 - up[l]) + yaw * up[l]).T for l in range(use)]; T = [t / np.linalg.norm(t, axis=1, keepdims=True) for t in T]
        for it in range(7):
            link_(Y, T)
            d = np.roll(Y, -1, 1) - Y; n = np.linalg.norm(d, axis=2); lim = np.clip(n, ring0 * .60, ring0 * hi); e = (d / np.maximum(n, 1e-6)[..., None]) * ((n - lim) * .5)[..., None]; e[0] = 0; Y[1:] += (e - np.roll(e, 1, 1))[1:] * .8
            Yf = Y.reshape(-1, 3); Q = B @ Yf; push = np.zeros_like(Q)
            for (d, n, rr), sl in zip(capsules(Q, j), slack):
                dep = rr + sl - n; m = dep > 0
                if not m.any(): continue
                u = d[m] / np.maximum(n[m], 1e-6)[:, None]; k = (u * nw[m]).sum(1); bad = k < .15                    # never let the cloth slip through to the inner side of a leg
                u[bad] += (.55 - k[bad])[:, None] * nw[m][bad]; u[:, 2] *= .3; u /= np.linalg.norm(u, axis=1, keepdims=True); p = u * dep[m][:, None] * np.where(bad, 1.6, 1.)[:, None]
                big = np.linalg.norm(p, axis=1) > np.linalg.norm(push[m], axis=1); t = push[m]; t[big] = p[big]; push[m] = t
            if push.any():
                act = np.linalg.norm(push, axis=1) > 0; Yf += (Bf[act] / den[act][:, None]).T @ push[act] / np.maximum((Bf[act] > 0).sum(0), 1)[:, None] * 1.5
            Y[..., 2] = np.maximum(Y[..., 2], .012); Y[0] = top
        link_(Y, T); Vn = Y - X; s = np.linalg.norm(Vn, axis=2, keepdims=True); return Y, Vn * np.minimum(1, 6. * dt / np.maximum(s, 1e-9))
    lerp = lambda a, b, t: a * (1 - t) + b * t
    I = np.eye(4); X = X0.copy(); V = np.zeros_like(X); loop = N > 8 and np.abs(J[0] - J[-1]).max() < .05
    for k in range(40): t = min(1, (k + 1) / 25); X, V = step(X, V, lerp(I, H[0], t), lerp(J0, J[0], t))
    V *= .3; out = np.zeros((N,) + X0.shape)
    runs = max(3, int(np.ceil(3 * fps / N)) + 1) if loop else 1
    for run in range(runs):
        before = out.copy()
        for f in range(N):
            for s in range(SUB):
                g = max(0, f - 1); t = (s + 1) / SUB; X, V = step(X, V, lerp(H[g], H[f], t), lerp(J[g], J[f], t))
            out[f] = X
            if progress: progress(.6 + .35 * (f + run * N) / (N * runs))
    # ----- a light smoothing in time, relative to the hips, then rotations
    if loop:                                                                               # the last third eases into the pass before, whose end runs into this start
        t = np.clip((np.arange(N) - N * .66) / max(1, N * .34 - 1), 0, 1); t = (t * t * (3 - 2 * t))[:, None, None, None]; out = out * (1 - t) + before * t
    rel = out - H[:, None, None, :3, 3]; pad = np.concatenate([rel[-3:-1], rel, rel[1:3]] if loop else [rel[:1], rel[:1], rel, rel[-1:], rel[-1:]]); w = (.06, .24, .40, .24, .06); out = sum(a * pad[i:i + N] for i, a in enumerate(w)); keys = {}
    from mathutils import Quaternion
    for c in range(C):
        rq = [bones["SWG_%s_%d" % (ids[c], l + 1)].matrix_local.to_quaternion() for l in range(L)]; last = [None] * L; d0 = [Vector(seg0[l, c]).normalized() for l in range(L)]
        for f in range(N):
            D = Matrix(H[f][:3, :3].tolist()).to_quaternion(); D.normalize()
            for l in range(use):
                d = Vector(out[f, l + 1, c] - out[f, l, c]); E = (D @ d0[l]).rotation_difference(d) @ D; q = rq[l].inverted() @ (D.inverted() @ E) @ rq[l]; q.normalize()
                if last[l]: q.make_compatible(last[l])
                last[l] = q; keys.setdefault((c, l), []).append(q); D = E
    act = bpy.data.actions.new("Cloth swing"); ad = r.animation_data or r.animation_data_create(); fr = np.arange(f0, f1 + 1, dtype=float)
    prev, slot = ad.action, ad.action_slot; ad.action = act                                 # curves can only be made on the assigned action
    for (c, l), qs in keys.items():
        nm = "SWG_%s_%d" % (ids[c], l + 1); q = np.array([tuple(x) for x in qs])
        for i in range(4):
            fc = act.fcurve_ensure_for_datablock(r, 'pose.bones["%s"].rotation_quaternion' % nm, index=i, group_name=SW_TRACK); fc.keyframe_points.add(N); fc.keyframe_points.foreach_set("co", np.stack([fr, q[:, i]], 1).ravel()); fc.update()
    ad.action = prev
    if prev and slot: ad.action_slot = slot
    t = ad.nla_tracks.new(); t.name = SW_TRACK; s = t.strips.new(SW_TRACK, int(f0), act); s.extrapolation = 'HOLD'
    if s.action_slot is None: s.action_slot = act.slots[0]
    r["swing"] = 1.0; r["swing for"] = swing_key(); sc.frame_set(keep); refresh()
    return {"frames": N, "loop": bool(loop), "hem": round(hem, 2), "levels": use}

class MP_OT_swing_bake(bpy.types.Operator):
    bl_idname = "robot.swing_bake"; bl_label = "Bake cloth swing"; bl_options = {'REGISTER', 'UNDO'}
    bl_description = "Simulate the worn skirts and coats for the scene's frame range. Press again after changing the animation or the clothes"
    looseness: bpy.props.FloatProperty(name="Looseness", description="0 = stiff cloth, 1 = light and floaty", default=.5, min=0, max=1)
    def execute(self, context):
        wm = context.window_manager; wm.progress_begin(0, 100)
        try: i = swing_bake(self.looseness, lambda x: wm.progress_update(int(x * 100)))
        except ValueError as e: self.report({'ERROR'}, str(e)); return {'CANCELLED'}
        finally: wm.progress_end()
        self.report({'INFO'}, "Swing baked for %d frames" % i["frames"]); return {'FINISHED'}
class MP_OT_swing_clear(bpy.types.Operator):
    bl_idname = "robot.swing_clear"; bl_label = "Remove baked swing"; bl_options = {'REGISTER', 'UNDO'}; bl_description = "Go back to skirts and coats that simply follow the legs"
    def execute(self, context): swing_clear(); return {'FINISHED'}
class MP_PT_swing(_Panel, bpy.types.Panel):
    bl_label = "Cloth swing"; bl_idname = "MP_PT_swing"
    def draw(self, context):
        c = self.layout.column(); r = rig(); on = r.get("swing", 0) > 0; k = swing_key(); s = context.scene
        c.label(text="Frames %d to %d" % (s.frame_start, s.frame_end))
        c.operator("robot.swing_bake", icon='PHYSICS')
        if on:
            c.operator("robot.swing_clear", icon='X')
            if k and k != r.get("swing for", ""): c.label(text="Clothes changed: bake again", icon='ERROR')
        elif not k: c.label(text="No skirt or long coat worn")
