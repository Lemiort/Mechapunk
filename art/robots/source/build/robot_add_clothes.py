"""Turn a mesh into clothes for the robot.
1. Model the garment around the robot in its T-pose and keep it selected (active).
2. Press Run Script (Alt+P) and fill in the dialog.
The garment appears in the matching dropdown on MP_Rig (Object Properties > Custom Properties)."""
import bpy
from mathutils.kdtree import KDTree

RIG = "MP_Rig"
SLOTS = ("head", "coat", "top", "legs", "feet")
ZONES = ("hair", "chest", "waist", "shoulders", "upperarms", "forearms", "pelvis", "thighs", "knees", "shins", "feet")
BUILD = {"Heavy": 1, "Light": 2}
_keep = []

def garments():
    return [o for o in bpy.data.objects if "replaces_body" in o]

def sources(self, context):
    _keep[:] = [(o.name, o.name.replace("MP_Wear_", ""), "") for o in garments()]
    return _keep

def add_driver(owner, path, expr, variables):
    owner.driver_remove(path)
    d = owner.driver_add(path).driver
    d.type = 'SCRIPTED'
    for name, (idb, data_path) in variables.items():
        v = d.variables.new(); v.name = name
        v.targets[0].id = idb; v.targets[0].data_path = data_path
    d.expression = expr

def copy_fit(src, ob):
    """bone weights and body morphs, blended from the 4 nearest points of the source garment"""
    me, sm = ob.data, src.data
    kd = KDTree(len(sm.vertices))
    for i, v in enumerate(sm.vertices): kd.insert(src.matrix_world @ v.co, i)
    kd.balance()
    near = []
    for v in me.vertices:
        hits = kd.find_n(ob.matrix_world @ v.co, 4)
        w = [1 / (h[2] + 1e-4) for h in hits]; t = sum(w)
        near.append([(h[1], a / t) for h, a in zip(hits, w)])
    names = [g.name for g in src.vertex_groups]
    ob.vertex_groups.clear(); groups = {}
    for i, hits in enumerate(near):
        acc = {}
        for j, a in hits:
            for g in sm.vertices[j].groups: acc[g.group] = acc.get(g.group, 0) + a * g.weight
        for g, a in acc.items():
            if a > .004:
                vg = groups.get(g) or groups.setdefault(g, ob.vertex_groups.new(name=names[g]))
                vg.add([i], a, 'REPLACE')
    if sm.shape_keys and not me.shape_keys:
        ob.shape_key_add(name="Basis", from_mix=False)
        base = sm.shape_keys.key_blocks[0].data
        for kb in sm.shape_keys.key_blocks[1:]:
            nk = ob.shape_key_add(name=kb.name, from_mix=False)
            for i, hits in enumerate(near):
                d = sum(((kb.data[j].co - base[j].co) * a for j, a in hits), base[0].co * 0)
                nk.data[i].co = me.vertices[i].co + d

def register_garment(ob, label, slot, covers, replaces, source):
    rig = bpy.data.objects[RIG]
    if "replaces_body" in ob: raise ValueError(ob.name + " is already a garment")
    if any(abs(a - b) > 1e-5 for r, q in zip(ob.matrix_world, __import__("mathutils").Matrix()) for a, b in zip(r, q)):
        ob.data.transform(ob.matrix_world); ob.matrix_world.identity()
    copy_fit(source, ob)
    prop = "wear_" + slot; ui = rig.id_properties_ui(prop); items = [tuple(i) for i in ui.as_dict()["items"]]
    index = max(i[-1] for i in items) + 1
    items.append((label.upper().replace(" ", "_"), label, "", index))
    ui.update(items=[(i[0], i[1], i[2], i[-1]) for i in items])
    ob.name = "MP_Wear_" + slot.title() + "_" + label.replace(" ", "")
    ob["replaces_body"] = bool(replaces); ob["covers"] = ", ".join(covers); ob["part_scheme"] = 0
    ob.parent = rig
    for m in [m for m in ob.modifiers if m.type == 'ARMATURE']: ob.modifiers.remove(m)
    ob.modifiers.new("Armature", 'ARMATURE').object = rig
    for path in ("hide_viewport", "hide_render"): add_driver(ob, path, f"v!={index}", {"v": (rig, f'["{prop}"]')})
    if ob.data.shape_keys:
        for kb in ob.data.shape_keys.key_blocks[1:]:
            if kb.name == "under_coat": add_driver(kb, "value", "v>0", {"v": (rig, '["wear_coat"]')}); continue
            part = kb.name.split(" ")
            if len(part) == 2 and part[1] in BUILD: add_driver(kb, "value", f"v=={BUILD[part[1]]}", {"v": (rig, f'["{part[0]}"]')})
    for o in bpy.data.objects:
        if o.get("zone") not in covers: continue
        for path in ("hide_viewport", "hide_render"):
            old = next((f.driver for f in (o.animation_data.drivers if o.animation_data else []) if f.data_path == path), None)
            var = {v.name: (v.targets[0].id, v.targets[0].data_path) for v in old.variables} if old else {}
            expr = old.expression if old else ""
            r = "r%d" % (len(var) + 1); var[slot[0]] = (rig, f'["{prop}"]'); var[r] = (ob, '["replaces_body"]')
            expr = (expr + " or " if expr else "") + f"({slot[0]}=={index} and {r}>0)"
            if len(expr) > 250: raise ValueError("Too many garments cover " + o.name)
            add_driver(o, path, expr, var)
    c = bpy.data.collections.get("MP_Clothes")
    if c and ob.name not in c.objects:
        for u in list(ob.users_collection): u.objects.unlink(ob)
        c.objects.link(ob)
    rig[prop] = index; rig.update_tag()
    return index

class MP_OT_add_clothes(bpy.types.Operator):
    bl_idname = "robot.add_clothes"; bl_label = "Make clothes from the active mesh"; bl_options = {'REGISTER', 'UNDO'}
    label: bpy.props.StringProperty(name="Name", default="My garment")
    slot: bpy.props.EnumProperty(name="Slot", items=[(s, s.title(), "") for s in SLOTS], default="top")
    source: bpy.props.EnumProperty(name="Copy fit from", items=sources, description="Bone weights and Heavy/Light morphs come from this garment. Pick one of a similar shape")
    replaces: bpy.props.BoolProperty(name="Replaces body parts", default=True, description="Hide the covered parts. Off: worn over them. Can be changed later on the garment")
    covers: bpy.props.EnumProperty(name="Covers", items=[(z, z.title(), "") for z in ZONES], options={'ENUM_FLAG'}, default={"chest", "waist"})
    def invoke(self, context, event): return context.window_manager.invoke_props_dialog(self, width=340)
    def draw(self, context):
        c = self.layout.column()
        for p in ("label", "slot", "source", "replaces"): c.prop(self, p)
        c.label(text="Covers:"); c.grid_flow(columns=3).prop(self, "covers")
    def execute(self, context):
        ob = context.active_object
        if not ob or ob.type != 'MESH': self.report({'ERROR'}, "Select the garment mesh first"); return {'CANCELLED'}
        try: register_garment(ob, self.label, self.slot, self.covers, self.replaces, bpy.data.objects[self.source])
        except ValueError as e: self.report({'ERROR'}, str(e)); return {'CANCELLED'}
        return {'FINISHED'}

if __name__ == "__main__":
    old = getattr(bpy.types, "MP_OT_add_clothes", None)
    if old: bpy.utils.unregister_class(old)
    bpy.utils.register_class(MP_OT_add_clothes)
    bpy.ops.robot.add_clothes('INVOKE_DEFAULT')
