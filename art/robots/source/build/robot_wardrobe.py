"""Robot wardrobe: a panel in the 3D view sidebar (N key, tab "Robot").

How clothes work
- Every garment is its own object with these custom properties (Object Properties > Custom Properties):
    slots          text, e.g. "top, bottom". Empty = an accessory that never conflicts with anything.
    covers         text, body zones this garment lies over, e.g. "chest, waist".
    replaces_body  on = the covered body parts are hidden, off = the garment is worn over them.
- Putting a garment on takes off only the garments that share a slot with it.
- After editing "slots" or "covers" by hand press "Refresh links" in the panel.
Press Run Script (Alt+P) once if the "Robot" tab is missing."""
import bpy, json
from mathutils import Matrix, Vector
from mathutils.kdtree import KDTree

RIG = "MP_Rig"
SLOTS = ("head", "eyes", "face", "neck", "under", "top", "waist", "outer", "gloves", "bottom", "legs", "feet")
SLOT_LABEL = {"head": "Head", "eyes": "Eyes", "face": "Face", "neck": "Neck", "under": "Under layer", "top": "Top", "waist": "Waist", "outer": "Outer layer",
              "gloves": "Gloves", "bottom": "Bottom", "legs": "Stockings", "feet": "Feet", "": "Accessories (no slot)"}
ZONES = ("hair", "chest", "waist", "shoulders", "upperarms", "forearms", "pelvis", "thighs", "knees", "shins", "feet")
BUILD = {"Heavy": 1, "Light": 2}
ALSO = {("shoulders", "Heavy"): 3}                       # clothes fit the Diva shoulders with their Heavy shape; other Diva parts use the Standard one
FEM = {"torso": 3, "hips": 3, "shoulders": 4, "arms": 4, "legs": 4}      # menu position of the Feminine parts
BODIES = {3: (2, 3, 3, 2, 3), 4: (3, 4, 4, 3, 4)}        # the Diva build borrows the Light torso and hips
_keep = []

def rig(): return bpy.data.objects.get(RIG)
def split(text): return [s.strip() for s in str(text).split(",") if s.strip()]
def garments(): return sorted((o for o in bpy.data.objects if "replaces_body" in o and "slots" in o), key=lambda o: o["label"])
def prop(o): return "wear " + o["label"]
def path(name): return '["%s"]' % name
def worn(o): return bool(rig().get(prop(o), False))

def refresh():
    rig().update_tag(); rig().data.update_tag()
    for o in garments(): o.update_tag()
    for w in (bpy.context.window_manager.windows if bpy.context.window_manager else []):
        for a in w.screen.areas: a.tag_redraw()
    if bpy.context.view_layer: bpy.context.view_layer.update()

def equip(o, on=True, update=True):
    """put on / take off one garment; returns the names that had to come off"""
    r = rig(); off = []; mine = set(split(o["slots"]))
    if on:
        for q in garments():
            if q != o and worn(q) and mine & set(split(q["slots"])): r[prop(q)] = False; off.append(q["label"])
    r[prop(o)] = bool(on)
    if update: refresh()
    return off

def outfits(): return json.loads(rig().get("outfits", "{}"))
def wear_only(labels):
    by = {o["label"]: o for o in garments()}
    for o in by.values(): rig()[prop(o)] = False
    for n in labels:
        if n in by: equip(by[n], True, False)
    refresh()

# ---------- links (drivers) ----------
def drv(owner, data_path, expr, variables, kind='SCRIPTED'):
    owner.driver_remove(data_path)
    d = owner.driver_add(data_path).driver; d.type = kind
    for name, (idb, dp) in variables.items():
        v = d.variables.new(); v.name = name; v.targets[0].id_type = idb.id_type; v.targets[0].id = idb; v.targets[0].data_path = dp
    if kind == 'SCRIPTED': d.expression = expr

def link():
    """(re)build every driver from the properties on the garments and body parts"""
    r = rig(); arm = r.data; gs = garments(); cover = {z: [] for z in ZONES}
    for k in [k for k in arm.keys() if k.startswith("hides ")]: arm.driver_remove(path(k)); del arm[k]
    for o in gs:
        p = prop(o); r[p] = bool(r.get(p, False)); r.id_properties_ui(p).update(description="Slots: " + (o["slots"] or "none"))
        w = {"w": (r, path(p))}
        for dp in ("hide_viewport", "hide_render"): drv(o, dp, "1-w", w)
        if "hiding" in o: o.driver_remove('["hiding"]'); del o["hiding"]
        h = "hides " + o["label"]; arm[h] = 0.0; drv(arm, path(h), "w*b", {**w, "b": (o, '["replaces_body"]')})   # kept on the skeleton data: drivers on hidden objects are not evaluated
        for z in split(o["covers"]):
            if z in cover: cover[z].append(o)
        if o.data.shape_keys:
            for kb in o.data.shape_keys.key_blocks[1:]:
                if kb.name.startswith("under "):
                    q = "wear " + kb.name[6:]
                    if q in r: drv(kb, "value", "w", {"w": (r, path(q))})
                    continue
                part = kb.name.split(" ")
                if len(part) == 2 and part[0] == "hair" and part[1].isdigit(): drv(kb, "value", "v==" + part[1], {"v": (r, path("hair"))}); continue   # sits on that hairstyle
                if len(part) == 2 and part[1] == "Feminine" and part[0] in FEM: drv(kb, "value", "v==%d" % FEM[part[0]], {"v": (r, path(part[0]))}); continue
                if len(part) == 2 and part[1] in BUILD: x = ALSO.get((part[0], part[1])); drv(kb, "value", "v==%d" % BUILD[part[1]] + (" or v==%d" % x if x else ""), {"v": (r, path(part[0]))})
    for z, obs in cover.items():
        k = "zone " + z; arm[k] = 0.0; arm.driver_remove(path(k))
        if obs: drv(arm, path(k), "", {"g%d" % i: (arm, path("hides " + o["label"])) for i, o in enumerate(obs)}, 'MAX')
    for o in bpy.data.objects:
        if "part_slot" not in o and "zone" not in o: continue
        ex = []; var = {}
        if "part_slot" in o: var["s"] = (r, path(o["part_slot"])); ex.append("s!=%d" % o["part_index"])
        if o.get("zone") in cover: var["z"] = (arm, path("zone " + o["zone"])); ex.append("z>0")
        for dp in ("hide_viewport", "hide_render"): drv(o, dp, " or ".join(ex), var)
    refresh()

# ---------- your own clothes ----------
def copy_fit(src, ob):
    """bone weights and morphs, blended from the 4 nearest points of a similar garment"""
    me, sm = ob.data, src.get("lod full") or src.data
    kd = KDTree(len(sm.vertices))
    for i, v in enumerate(sm.vertices): kd.insert(src.matrix_world @ v.co, i)
    kd.balance(); near = []
    for v in me.vertices:
        hits = kd.find_n(ob.matrix_world @ v.co, 4); w = [1 / (h[2] + 1e-4) for h in hits]; t = sum(w)
        near.append([(h[1], a / t) for h, a in zip(hits, w)])
    names = [g.name for g in src.vertex_groups]; ob.vertex_groups.clear(); groups = {}
    for i, hits in enumerate(near):
        acc = {}
        for j, a in hits:
            for g in sm.vertices[j].groups: acc[g.group] = acc.get(g.group, 0) + a * g.weight
        for g, a in acc.items():
            if a > .004:
                vg = groups.get(g) or groups.setdefault(g, ob.vertex_groups.new(name=names[g])); vg.add([i], a, 'REPLACE')
    if sm.shape_keys and not me.shape_keys:
        ob.shape_key_add(name="Basis", from_mix=False); base = sm.shape_keys.key_blocks[0].data
        for kb in sm.shape_keys.key_blocks[1:]:
            nk = ob.shape_key_add(name=kb.name, from_mix=False)
            for i, hits in enumerate(near):
                nk.data[i].co = me.vertices[i].co + sum(((kb.data[j].co - base[j].co) * a for j, a in hits), base[0].co * 0)

def register_garment(ob, label, slots, covers, replaces, source):
    label = label.strip().replace('"', "").replace("\\", "")[:40]
    if "replaces_body" in ob: raise ValueError(ob.name + " is already a garment")
    if not label or any(o["label"] == label for o in garments()): raise ValueError("Pick a name that is not used yet")
    ob.data.transform(ob.matrix_world); ob.matrix_world.identity()
    copy_fit(source, ob)
    ob.name = "MP_Wear_" + label.replace(" ", ""); ob["label"] = label; ob["slots"] = ", ".join(s for s in SLOTS if s in slots)
    ob["covers"] = ", ".join(z for z in ZONES if z in covers); ob["replaces_body"] = bool(replaces); ob["part_scheme"] = 0
    ob.parent = rig()
    for m in [m for m in ob.modifiers if m.type == 'ARMATURE']: ob.modifiers.remove(m)
    ob.modifiers.new("Armature", 'ARMATURE').object = rig()
    c = bpy.data.collections.get("MP_Clothes")
    if c and ob.name not in c.objects:
        for u in list(ob.users_collection): u.objects.unlink(ob)
        c.objects.link(ob)
    link(); equip(ob)

def source_items(self, context):
    _keep[:] = [(o.name, o["label"], "") for o in garments()]; return _keep

# ---------- operators ----------
class MP_OT_wear(bpy.types.Operator):
    bl_idname = "robot.wear"; bl_label = "Put on / take off"; bl_options = {'REGISTER', 'UNDO'}
    name: bpy.props.StringProperty()
    @classmethod
    def description(cls, context, p):
        o = bpy.data.objects.get(p.name); return "Slots: %s. Covers: %s" % (o["slots"] or "none", o["covers"] or "nothing") if o else ""
    def execute(self, context):
        o = bpy.data.objects[self.name]; off = equip(o, not worn(o))
        if off: self.report({'INFO'}, "Took off: " + ", ".join(off))
        return {'FINISHED'}
class MP_OT_replace(bpy.types.Operator):
    bl_idname = "robot.replaces_body"; bl_label = "Hide / show the body under it"; bl_options = {'REGISTER', 'UNDO'}
    bl_description = "Hide the body parts under this garment, or wear it over them"
    name: bpy.props.StringProperty()
    def execute(self, context):
        o = bpy.data.objects[self.name]; o["replaces_body"] = not o["replaces_body"]; refresh(); return {'FINISHED'}
class MP_OT_outfit(bpy.types.Operator):
    bl_idname = "robot.outfit"; bl_label = "Wear this outfit"; bl_options = {'REGISTER', 'UNDO'}; bl_description = "Take everything off and wear this outfit"
    name: bpy.props.StringProperty()
    def execute(self, context): wear_only(outfits().get(self.name, [])); return {'FINISHED'}
class MP_OT_save_outfit(bpy.types.Operator):
    bl_idname = "robot.save_outfit"; bl_label = "Save as outfit"; bl_options = {'REGISTER', 'UNDO'}; bl_description = "Remember what the robot wears now as an outfit"
    name: bpy.props.StringProperty(name="Name", default="My outfit")
    def invoke(self, context, event): return context.window_manager.invoke_props_dialog(self)
    def execute(self, context):
        d = outfits(); d[self.name] = [o["label"] for o in garments() if worn(o)]; rig()["outfits"] = json.dumps(d); return {'FINISHED'}
class MP_OT_body(bpy.types.Operator):
    bl_idname = "robot.body"; bl_label = "Set the whole body"; bl_options = {'REGISTER', 'UNDO'}; bl_description = "Set all five body parts to this build"
    index: bpy.props.IntProperty()
    def execute(self, context):
        for i, s in enumerate(("torso", "shoulders", "arms", "hips", "legs")): rig()[s] = BODIES[self.index][i] if self.index in BODIES else self.index
        refresh(); return {'FINISHED'}
class MP_OT_link(bpy.types.Operator):
    bl_idname = "robot.link"; bl_label = "Refresh links"; bl_options = {'REGISTER', 'UNDO'}; bl_description = "Press after editing 'slots' or 'covers' on a garment"
    def execute(self, context): link(); return {'FINISHED'}
class MP_OT_add_clothes(bpy.types.Operator):
    bl_idname = "robot.add_clothes"; bl_label = "Make clothes from the active mesh"; bl_options = {'REGISTER', 'UNDO'}
    bl_description = "Model a garment around the robot in its T-pose, select it, then press this"
    label: bpy.props.StringProperty(name="Name", default="My garment")
    slots: bpy.props.EnumProperty(name="Slots", items=[(s, SLOT_LABEL[s], "") for s in SLOTS], options={'ENUM_FLAG'}, default={"top"}, description="None, one or several (Shift-click)")
    source: bpy.props.EnumProperty(name="Copy fit from", items=source_items, description="Bone weights and body morphs come from this garment. Pick one of a similar shape")
    replaces: bpy.props.BoolProperty(name="Replaces body parts", default=True)
    covers: bpy.props.EnumProperty(name="Covers", items=[(z, z.title(), "") for z in ZONES], options={'ENUM_FLAG'}, default={"chest", "waist"})
    def invoke(self, context, event): return context.window_manager.invoke_props_dialog(self, width=360)
    def draw(self, context):
        c = self.layout.column(); c.prop(self, "label"); c.prop(self, "source")
        c.label(text="Slots (Shift-click for several, none = accessory):"); c.grid_flow(columns=4).prop(self, "slots")
        c.label(text="Covers:"); c.grid_flow(columns=4).prop(self, "covers"); c.prop(self, "replaces")
    def execute(self, context):
        ob = context.active_object
        if not ob or ob.type != 'MESH': self.report({'ERROR'}, "Select the garment mesh first"); return {'CANCELLED'}
        try: register_garment(ob, self.label, self.slots, self.covers, self.replaces, bpy.data.objects[self.source])
        except ValueError as e: self.report({'ERROR'}, str(e)); return {'CANCELLED'}
        return {'FINISHED'}

# ---------- panels ----------
class _Panel:
    bl_space_type = 'VIEW_3D'; bl_region_type = 'UI'; bl_category = "Robot"
    @classmethod
    def poll(cls, context): return rig() is not None
class MP_PT_outfits(_Panel, bpy.types.Panel):
    bl_label = "Outfits"; bl_idname = "MP_PT_outfits"
    def draw(self, context):
        g = self.layout.grid_flow(columns=2, even_columns=True, align=True)
        for n in outfits(): g.operator("robot.outfit", text=n).name = n
        self.layout.operator("robot.save_outfit", icon='ADD')
class MP_PT_wardrobe(_Panel, bpy.types.Panel):
    bl_label = "Wardrobe"; bl_idname = "MP_PT_wardrobe"
    def draw(self, context):
        gs = garments()
        for s in SLOTS + ("",):
            row = [o for o in gs if (split(o["slots"]) or [""])[0] == s]
            if not row: continue
            c = self.layout.column(align=True); c.label(text=SLOT_LABEL[s])
            for o in row:
                w = worn(o); extra = split(o["slots"])[1:]; r = c.row(align=True)
                r.operator("robot.wear", text=o["label"] + (" (+ " + ", ".join(extra) + ")" if extra else ""), depress=w, icon='CHECKMARK' if w else 'BLANK1').name = o.name
                if o["covers"]: r.operator("robot.replaces_body", text="", icon='HIDE_ON' if o["replaces_body"] else 'HIDE_OFF').name = o.name
        c = self.layout.column(align=True); c.operator("robot.add_clothes", icon='MESH_DATA'); c.operator("robot.link", icon='FILE_REFRESH')
class MP_PT_look(_Panel, bpy.types.Panel):
    bl_label = "Head, mood and colour"; bl_idname = "MP_PT_look"
    def draw(self, context):
        c = self.layout.column()
        for p in ("face", "jaw", "hair", "ears", "scheme", "mood", "voice"):
            if p in rig(): c.prop(rig(), path(p), text=p.title())
class MP_PT_body(_Panel, bpy.types.Panel):
    bl_label = "Body"; bl_idname = "MP_PT_body"
    def draw(self, context):
        r = self.layout.row(align=True)
        for i, n in enumerate(("Standard", "Heavy", "Light", "Diva", "Feminine")): r.operator("robot.body", text=n).index = i
        c = self.layout.column()
        for p in ("torso", "shoulders", "arms", "hips", "legs"): c.prop(rig(), path(p), text=p.title())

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

CLASSES = (MP_OT_wear, MP_OT_replace, MP_OT_outfit, MP_OT_save_outfit, MP_OT_body, MP_OT_link, MP_OT_add_clothes, MP_OT_swing_bake, MP_OT_swing_clear, MP_OT_show_lod, MP_OT_make_lods, MP_PT_outfits, MP_PT_wardrobe, MP_PT_swing, MP_PT_look, MP_PT_body, MP_PT_lods)
def unregister():
    for c in reversed(CLASSES):
        old = getattr(bpy.types, c.__name__, None)
        if old: bpy.utils.unregister_class(old)
def register():
    unregister()
    for c in CLASSES: bpy.utils.register_class(c)
if __name__ == "__main__": register()
