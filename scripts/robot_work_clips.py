"""The typing movement, which the CC0 libraries lack: the seated rest with its
hands over a keyboard, one tapping after the other. Used by
make_robot_clips.py. REQ-366"""

import math

import bpy
from mathutils import Matrix, Vector

NAME = "mixamorig:"
# Where the wrists are: aside, before the movement's origin and over the floor,
# in metres, for a desk 0.75 m high whose edge is 0.08 m before the origin.
WRIST = (0.13, 0.13, 0.82)
SECONDS = 5.0


def typing(rig, play, sit):
    """The action; `sit` is the seated rest on this rig."""
    scene = bpy.context.scene
    first, last = (int(round(x)) for x in sit.frame_range)
    count = int(round(SECONDS * scene.render.fps))
    bones = [b.name for b in rig.pose.bones if b.name.startswith(NAME)]
    action = bpy.data.actions.new("clip_Type")
    targets = {}
    for side, aside in (("Left", 1.0), ("Right", -1.0)):
        target = bpy.data.objects.new("wrist_" + side, None)
        scene.collection.objects.link(target)
        solver = rig.pose.bones[f"{NAME}{side}ForeArm"].constraints.new("IK")
        solver.target, solver.chain_count = target, 2
        solver.use_stretch = False
        targets[side] = (target, solver, aside)
    for k in range(count + 1):
        for _, solver, _ in targets.values():
            solver.mute = True
        play(sit, first + k % (last - first))
        basis = {b: rig.pose.bones[b].matrix_basis.copy() for b in bones}
        play(None, 1)
        for bone, matrix in basis.items():
            rig.pose.bones[bone].matrix_basis = matrix
        turn = 2.0 * math.pi * k / count
        # Every second and a half or so the other hand is the busy one.
        for side, (target, solver, aside) in targets.items():
            solver.mute = False
            lift = 0.006 * math.sin(11 * turn + aside)
            drift = 0.02 * math.sin(2 * turn + aside)
            target.location = rig.matrix_world @ Vector((aside * WRIST[0] + drift, -WRIST[1], WRIST[2] + lift))
        bpy.context.view_layer.update()
        solved = {}
        for side in targets:
            for part in ("Arm", "ForeArm"):
                solved[f"{NAME}{side}{part}"] = rig.pose.bones[f"{NAME}{side}{part}"].matrix.copy()
        for _, solver, _ in targets.values():
            solver.mute = True
        for bone, matrix in solved.items():
            rig.pose.bones[bone].matrix = matrix
            bpy.context.view_layer.update()
        for side, (_, _, aside) in targets.items():
            # Palm down, as at rest with the arms spread, fingers to the front.
            hand = rig.pose.bones[f"{NAME}{side}Hand"]
            at = hand.matrix.translation.copy()
            level = (Matrix.Rotation(aside * -math.radians(80), 4, "Z") @
                     rig.data.bones[hand.name].matrix_local)
            hand.matrix = Matrix.Translation(at) @ level.to_3x3().to_4x4()
            busy = 0.5 + 0.5 * math.sin(3 * turn + (0.0 if side == "Left" else math.pi))
            for number, finger in enumerate(("Index", "Middle", "Ring", "Pinky")):
                tap = max(0.0, math.sin(13 * turn + 1.7 * number + aside)) * busy
                for joint, bend in ((1, 0.25 + 0.3 * tap), (2, 0.35), (3, 0.2)):
                    rig.pose.bones[f"{NAME}{side}Hand{finger}{joint}"].matrix_basis = Matrix.Rotation(bend, 4, "X")
        bpy.context.view_layer.update()
        posed = {bone: rig.pose.bones[bone].matrix_basis.copy() for bone in bones}
        rig.animation_data_create()
        rig.animation_data.action = action
        for bone, matrix in posed.items():
            b = rig.pose.bones[bone]
            b.matrix_basis = matrix
            b.scale = (1.0, 1.0, 1.0)  # Solving leaves a trace of it.
            b.keyframe_insert("rotation_quaternion" if b.rotation_mode == "QUATERNION" else "rotation_euler",
                              frame=k + 1)
            b.keyframe_insert("location", frame=k + 1)
    for side, (target, solver, _) in targets.items():
        rig.pose.bones[f"{NAME}{side}ForeArm"].constraints.remove(solver)
        bpy.data.objects.remove(target)
    play(action, 1)
    return action
