"""Movements the CC0 libraries lack, made from the resting ones: hands over a
keyboard or an arcade machine's panel, a drink at a table and a look around.
Used by make_robot_clips.py. REQ-366, REQ-367, REQ-368"""

import math

import bpy
from mathutils import Matrix, Vector

NAME = "mixamorig:"
# Where the wrists are: aside, before the movement's origin and over the floor,
# in metres. A desk is 0.75 m high and its edge 0.08 m before the origin; an
# arcade machine's panel 1.0 m high and 0.3 m before who plays.
KEYS = (0.13, 0.13, 0.82)
PANEL = (0.14, 0.36, 1.06)


def soft(x):
    x = min(1.0, max(0.0, x))
    return x * x * (3 - 2 * x)


class Hands:
    """Solves arms for wrists at given places."""

    def __init__(self, rig, sides):
        self.rig, self.solvers = rig, {}
        for side in sides:
            target = bpy.data.objects.new("wrist_" + side, None)
            bpy.context.scene.collection.objects.link(target)
            solver = rig.pose.bones[f"{NAME}{side}ForeArm"].constraints.new("IK")
            solver.target, solver.chain_count, solver.use_stretch, solver.mute = target, 2, False, True
            self.solvers[side] = (target, solver)

    def put(self, places):
        bones = self.rig.pose.bones
        for side, place in places.items():
            target, solver = self.solvers[side]
            target.location = self.rig.matrix_world @ Vector(place)
            solver.mute = False
        bpy.context.view_layer.update()
        solved = {f"{NAME}{side}{part}": bones[f"{NAME}{side}{part}"].matrix.copy()
                  for side in places for part in ("Arm", "ForeArm")}
        for _, solver in self.solvers.values():
            solver.mute = True
        for bone, matrix in solved.items():
            bones[bone].matrix = matrix
            bpy.context.view_layer.update()

    def drop(self):
        for side, (target, solver) in self.solvers.items():
            self.rig.pose.bones[f"{NAME}{side}ForeArm"].constraints.remove(solver)
            bpy.data.objects.remove(target)


def made(rig, play, rest, name, seconds, pose):
    """The action of the resting movement `rest` changed by `pose(t)`, t from 0
    to 1, in every frame."""
    first, last = (int(round(x)) for x in rest.frame_range)
    count = int(round(seconds * bpy.context.scene.render.fps))
    bones = [b.name for b in rig.pose.bones if b.name.startswith(NAME)]
    action = bpy.data.actions.new("clip_" + name)
    for k in range(count + 1):
        play(rest, first + k % (last - first))
        basis = {b: rig.pose.bones[b].matrix_basis.copy() for b in bones}
        play(None, 1)
        for bone, matrix in basis.items():
            rig.pose.bones[bone].matrix_basis = matrix
        bpy.context.view_layer.update()
        pose(k / count)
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
    play(action, 1)
    return action


def typing(rig, play, rest, name="Type", wrist=KEYS, seconds=5.0):
    """Both hands at work side by side, one busier than the other by turns."""
    hands = Hands(rig, ("Left", "Right"))
    sides = {"Left": 1.0, "Right": -1.0}

    def pose(t):
        turn = 2.0 * math.pi * t
        hands.put({side: (aside * wrist[0] + 0.02 * math.sin(2 * turn + aside), -wrist[1],
                          wrist[2] + 0.006 * math.sin(11 * turn + aside)) for side, aside in sides.items()})
        for side, aside in sides.items():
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

    action = made(rig, play, rest, name, seconds, pose)
    hands.drop()
    return action


def drinking(rig, play, sit):
    """From the table to the mouth and back with the right hand."""
    hands = Hands(rig, ("Right",))
    table = Vector((-0.16, -0.26, 0.84))

    def pose(t):
        bones = rig.pose.bones
        start = bones[NAME + "RightHand"].head.copy()
        head = bones[NAME + "Head"]
        mouth = head.head + Vector((-0.07, -0.2, 0.0))
        up = soft((t - 0.3) / 0.18) - soft((t - 0.62) / 0.16)
        out = soft(t / 0.2) - soft((t - 0.84) / 0.16)
        middle = Matrix.Translation(head.head)
        head.matrix = middle @ Matrix.Rotation(-0.2 * up, 4, "X") @ middle.inverted() @ head.matrix
        bpy.context.view_layer.update()
        hands.put({"Right": start.lerp(table.lerp(mouth, up), out)})
        for finger in ("Index", "Middle", "Ring", "Pinky"):
            for joint, bend in ((1, 0.7), (2, 0.8), (3, 0.4)):
                rig.pose.bones[f"{NAME}RightHand{finger}{joint}"].matrix_basis = Matrix.Rotation(bend * out, 4, "X")

    action = made(rig, play, sit, "Drink", 4.0, pose)
    hands.drop()
    return action


def looking(rig, play, stand):
    """Over one shoulder and then the other."""
    def pose(t):
        aside = (soft(t / 0.15) - soft((t - 0.35) / 0.25)) * 0.75 - (soft((t - 0.35) / 0.25) - soft((t - 0.8) / 0.2)) * 0.6
        for bone, part in (("Spine1", 0.25), ("Neck", 0.35), ("Head", 0.4)):
            b = rig.pose.bones[NAME + bone]
            middle = Matrix.Translation(b.head)
            b.matrix = middle @ Matrix.Rotation(aside * part, 4, "Z") @ middle.inverted() @ b.matrix
            bpy.context.view_layer.update()

    return made(rig, play, stand, "Look", 4.0, pose)
