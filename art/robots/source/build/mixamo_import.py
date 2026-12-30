"""Import Mixamo FBX clips onto the robot rig.
Press Run Script (Alt+P), pick one or more .fbx files ("Without Skin" is enough).
Each file becomes an action named after it, assigned to MP_Rig and kept in the file.
Clips are matched by pose, not by raw keys, so any Mixamo character's clip works and
hip movement is scaled to the robot's legs. Tick "Root motion" to move travel to the root bone."""
import bpy, os
from math import atan2
from mathutils import Matrix, Vector, Quaternion
RIG = "MP_Rig"
AIM = {"Arm": "ForeArm", "ForeArm": "Hand", "Hand": "HandMiddle1", "UpLeg": "Leg", "Leg": "Foot"}
for f in ("Thumb", "Index", "Middle", "Ring", "Pinky"):
    for i in (1, 2, 3): AIM[f"Hand{f}{i}"] = f"Hand{f}{i+1}"
short = lambda n: n.split(":")[-1]

def retarget(src, rig, name, root_motion=False):
    """Bake the action now on armature 'src' into a new action on 'rig'."""
    S = {short(b.name): b.name for b in src.data.bones}
    order = [b for b in rig.data.bones if not b.name.startswith(("HLP_", "SWG_", "SWT_"))]
    order.sort(key=lambda b: len(b.parent_recursive))
    if "Hips" not in S: raise ValueError("no Mixamo skeleton in this file")
    W = src.matrix_world.copy(); rot = lambda m: m.to_3x3().normalized()
    head = lambda n: W @ src.data.bones[S[n]].head_local
    l = head("LeftArm") - head("RightArm")
    F = Matrix.Rotation(-atan2(l.y, l.x), 3, 'Z')               # turn the source to face -Y
    rest_s = {n: F @ rot(W @ src.data.bones[S[n]].matrix_local) for n in S}
    rest_t = {b.name: b.matrix_local.to_3x3() for b in order}; T = {short(b.name): b for b in order}
    fix = {}
    for n in T:                                                 # small rest-pose differences in the limbs
        side = next((s for s in ("Left", "Right") if n.startswith(s)), None)
        c = side and AIM.get(n[len(side):])
        if c and n in S and side + c in S:
            a = T[side + c].head_local - T[n].head_local; b = F @ (head(side + c) - head(n))
            fix[n] = a.rotation_difference(b).to_matrix()
    leg = lambda h: (h("LeftUpLeg") - h("LeftFoot")).length
    k = leg(lambda n: T[n].head_local) / leg(head); hip0 = F @ head("Hips")
    act0 = src.animation_data.action; f0, f1 = (int(round(x)) for x in act0.frame_range)
    tmp = bpy.data.scenes.new("_retarget"); tmp.render.fps = bpy.context.scene.render.fps
    tmp.collection.objects.link(src); tmp.view_layers[0].update()
    keys = {b.name: [] for b in order}; loc = {"Hips": [], "root": []}
    try:
        for f in range(f0, f1 + 1):
            tmp.frame_set(f); pb = src.evaluated_get(tmp.view_layers[0].depsgraph).pose.bones; pose = {}
            for b in order:
                n = short(b.name); R = rest_t[b.name]; p = b.parent
                rel = (rest_t[p.name].inverted() @ R) if p else R
                base = (pose[p.name] @ rel) if p else rel
                if n in S:
                    pose[b.name] = F @ rot(W @ pb[S[n]].matrix) @ rest_s[n].inverted() @ fix.get(n, Matrix.Identity(3)) @ R
                else: pose[b.name] = base
                q = (base.inverted() @ pose[b.name]).to_quaternion(); q.normalize()
                if keys[b.name]: q.make_compatible(keys[b.name][-1])
                keys[b.name].append(q)
            d = (F @ (W @ pb[S["Hips"]].matrix).translation - hip0) * k; g = Vector((d.x, d.y, 0)) if root_motion else Vector()
            loc["root"].append(rest_t["root"].inverted() @ g); loc["Hips"].append(rest_t[T["Hips"].name].inverted() @ (d - g))
    finally:
        bpy.data.scenes.remove(tmp)
    act = bpy.data.actions.new(name); act.use_fake_user = True
    if not rig.animation_data: rig.animation_data_create()
    rig.animation_data.action = act; frames = range(1, f1 - f0 + 2)
    def curve(path, i, vals, grp):
        fc = act.fcurve_ensure_for_datablock(rig, path, index=i, group_name=grp)
        fc.keyframe_points.add(len(vals)); fc.keyframe_points.foreach_set("co", [x for p in zip(frames, vals) for x in p]); fc.update()
    for b in order:
        n = short(b.name); base = f'pose.bones["{b.name}"].'
        if n in S:
            for i in range(4): curve(base + "rotation_quaternion", i, [q[i] for q in keys[b.name]], b.name)
        if n == "Hips" or (n == "root" and root_motion):
            for i in range(3): curve(base + "location", i, [v[i] for v in loc[n]], b.name)
    return act

def import_clip(path, rig, root_motion=False):
    data = (bpy.data.objects, bpy.data.meshes, bpy.data.armatures, bpy.data.actions, bpy.data.materials, bpy.data.images)
    before = [set(d) for d in data]
    try:
        bpy.ops.wm.fbx_import(filepath=path)
        src = next((o for o in bpy.data.objects if o not in before[0] and o.type == 'ARMATURE'), None)
        if not src or not src.animation_data or not src.animation_data.action: raise ValueError("no animation in " + os.path.basename(path))
        act = retarget(src, rig, os.path.splitext(os.path.basename(path))[0], root_motion)
    finally:
        keep = rig.animation_data.action if rig.animation_data else None
        for d, b in zip(data, before):
            for x in [x for x in d if x not in b and x != keep]: d.remove(x)
    return act

class MP_OT_import_mixamo(bpy.types.Operator):
    bl_idname = "robot.import_mixamo"; bl_label = "Import Mixamo clips"; bl_options = {'REGISTER', 'UNDO'}
    files: bpy.props.CollectionProperty(type=bpy.types.OperatorFileListElement)
    directory: bpy.props.StringProperty(subtype='DIR_PATH')
    filter_glob: bpy.props.StringProperty(default="*.fbx", options={'HIDDEN'})
    root_motion: bpy.props.BoolProperty(name="Root motion", description="Move horizontal travel from the hips to the root bone")
    def invoke(self, context, event): context.window_manager.fileselect_add(self); return {'RUNNING_MODAL'}
    def execute(self, context):
        rig = bpy.data.objects.get(RIG); done = 0
        for f in self.files:
            try: act = import_clip(os.path.join(self.directory, f.name), rig, self.root_motion); done += 1
            except Exception as e: self.report({'WARNING'}, f"{f.name}: {e}")
        if done and "swing" in rig: rig["swing"] = 0.0                 # an older cloth bake does not fit the new clip
        if done: context.scene.frame_start = 1; context.scene.frame_end = int(act.frame_range[1])
        self.report({'INFO'}, f"{done} clip(s) imported"); return {'FINISHED'}

if __name__ == "__main__":
    bpy.utils.register_class(MP_OT_import_mixamo)
    bpy.ops.robot.import_mixamo('INVOKE_DEFAULT')
