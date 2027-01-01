# REQ-352
"""The movements up and down stairs, made from the walk: its arms and back,
with the legs set on steps. Used by make_robot_clips.py, in Blender.

A round is two steps. At `s` steps up the stair the body is over step `s`, and
the left foot stands on the even steps, the right one on the odd. So a robot
drawn at round s / 2 (app/RobotMotion.cpp) has its feet on the steps.
"""
import math

import bpy
from mathutils import Matrix, Vector

RISE, TREAD = 0.18, 0.28  # The steps of the city's buildings, in metres.
SECONDS = 1.2
STAND = 0.6  # A foot stands from so many steps before the body's to after it.
REACH = 0.985  # Of a leg's length, at most.
NAME = "mixamorig:"


def smooth(t):
    t = min(1.0, max(0.0, t))
    return t * t * (3.0 - 2.0 * t)


def foot_at(s, up):
    """A foot of step 0 with the body `s` steps on, in [-STAND, 2 - STAND):
    steps ahead of the body, steps above it, a lift in metres, and how far the
    toes point down in radians."""
    sign = 1.0 if up else -1.0
    if s <= STAND:
        push = smooth((s - 0.3) / (STAND - 0.3)) * (0.5 if up else 0.55)
        land = 0.0 if up else smooth((-0.35 - s) / (STAND - 0.35)) * 0.3
        return -s, -s * sign, 0.0, push + land
    w = (s - STAND) / (2.0 - 2.0 * STAND)
    along = smooth(w) if up else smooth(w / 0.8)
    above = smooth(w / 0.75) if up else smooth((w - 0.25) / 0.75)
    left = 0.5 if up else 0.55
    down = left * (1.0 - smooth(w / 0.6)) + (0.0 if up else 0.3 * smooth((w - 0.5) / 0.5))
    return 2.0 * along - s, (2.0 * above - s) * sign, 0.05 * math.sin(math.pi * w), down


def turned(rest, was, now):
    """The bone's rest turned so that what pointed along `was` points `now`,
    about the axis across the body as far as it can."""
    def frame(way):
        a = way.normalized()
        c = Vector((1, 0, 0))
        c = (c - a * c.dot(a)).normalized()
        return Matrix((a, c, a.cross(c))).transposed()
    return (frame(now) @ frame(was).transposed() @ rest.to_3x3()).to_4x4()


class Leg:
    def __init__(self, rig, side):
        bones = rig.data.bones
        self.names = [NAME + side + n for n in ("UpLeg", "Leg", "Foot", "ToeBase")]
        self.rest = [bones[n].matrix_local.copy() for n in self.names]
        self.hip, self.knee, self.ankle, self.ball = (bones[n].head_local.copy() for n in self.names)
        self.tip = bones[NAME + side + "ToeBase"].tail_local.copy()
        self.thigh, self.shin = (self.knee - self.hip).length, (self.ankle - self.knee).length

    def target(self, s, up):
        """Where the ankle and the ball go, facing -y, and the toes' pitch."""
        ahead, above, lift, down = foot_at(s, up)
        # The heel is about a third of the sole behind the ankle.
        middle = self.ankle.y + (self.tip.y - self.ankle.y) * 0.36
        move = Vector((0, -ahead * TREAD - middle, above * RISE + lift))
        ball = self.ball + move
        turn = Matrix.Rotation(down, 3, "X")
        return ball + turn @ (self.ankle - self.ball), ball, down

    def pose(self, rig, hip, ankle, ball, down):
        way = ankle - hip
        far = min(way.length, (self.thigh + self.shin) * 0.9995)
        along = (self.thigh ** 2 - self.shin ** 2 + far ** 2) / (2 * far)
        out = math.sqrt(max(0.0, self.thigh ** 2 - along ** 2))
        line = way.normalized()
        front = Vector((0, -1, 0))
        front = (front - line * front.dot(line)).normalized()
        knee = hip + line * along + front * out
        turn = Matrix.Rotation(down, 4, "X")
        # The toes stay flat while the heel is up.
        flat = Matrix.Rotation(down * 0.25, 4, "X")
        for name, place, rest in zip(self.names, (hip, knee, ankle, ball), (
                turned(self.rest[0], self.knee - self.hip, knee - hip),
                turned(self.rest[1], self.ankle - self.knee, ankle - knee),
                turn @ self.rest[2].to_3x3().to_4x4(),
                flat @ self.rest[3].to_3x3().to_4x4())):
            rig.pose.bones[name].matrix = Matrix.Translation(place) @ rest
            bpy.context.view_layer.update()


def climb(rig, play, walk, name, up):
    """The action of two steps up or down; `walk` is the walk on this rig."""
    scene = bpy.context.scene
    first, last = (int(round(x)) for x in walk.frame_range)
    legs = [Leg(rig, side) for side in ("Left", "Right")]
    hips = rig.pose.bones[NAME + "Hips"]
    poses, ahead = {}, {}
    for frame in range(first, last + 1):
        play(walk, frame)
        poses[frame] = {b.name: b.matrix_basis.copy() for b in rig.pose.bones
                        if b.name.startswith(NAME)}
        ahead[frame] = hips.head.y - rig.pose.bones[NAME + "LeftFoot"].head.y
    contact = max(ahead, key=ahead.get)
    count = int(round(SECONDS * scene.render.fps))
    rest_hips = rig.data.bones[NAME + "Hips"].head_local.copy()

    def steps(k, foot):
        s = 2.0 * k / count - foot
        return (s + STAND) % 2.0 - STAND

    # As high as both legs let the hips be, and no sudden drop.
    lean = -0.035 if up else 0.01
    heights = []
    for k in range(count):
        most = rest_hips.z
        for foot, leg in enumerate(legs):
            ankle, _, _ = leg.target(steps(k, foot), up)
            joint = leg.hip - rest_hips
            flat = Vector((ankle.x - joint.x, ankle.y - joint.y - lean)).length
            reach = (leg.thigh + leg.shin) * REACH
            most = min(most, ankle.z + math.sqrt(reach ** 2 - flat ** 2) - joint.z)
        heights.append(most)
    wide = max(1, count // 8)
    lowest = [min(heights[(k + d) % count] for d in range(-wide, wide + 1)) for k in range(count)]
    level = [sum(lowest[(k + d) % count] for d in range(-wide, wide + 1)) / (2 * wide + 1)
             for k in range(count)]

    action = bpy.data.actions.new("clip_" + name)
    for k in range(count + 1):
        part = ((steps(k, 0) + STAND) / 2.0) % 1.0
        source = poses[first + (contact - first + int(round(part * (last - first)))) % (last - first)]
        play(None, 1)
        for bone, basis in source.items():
            rig.pose.bones[bone].matrix_basis = basis
        bpy.context.view_layer.update()
        at = hips.matrix.copy()
        at.translation = Vector((at.translation.x, lean, level[k % count]))
        hips.matrix = at
        spine = rig.pose.bones[NAME + "Spine"]
        bpy.context.view_layer.update()
        bend = Matrix.Rotation(0.06 if up else 0.02, 4, "X")
        middle = Matrix.Translation(spine.head)
        spine.matrix = middle @ bend @ middle.inverted() @ spine.matrix
        bpy.context.view_layer.update()
        for foot, leg in enumerate(legs):
            ankle, ball, down = leg.target(steps(k, foot), up)
            joint = rig.pose.bones[leg.names[0]].head.copy()
            leg.pose(rig, joint, ankle, ball, down)
        posed = {bone: rig.pose.bones[bone].matrix_basis.copy() for bone in source}
        rig.animation_data_create()
        rig.animation_data.action = action
        for bone, basis in posed.items():
            b = rig.pose.bones[bone]
            b.matrix_basis = basis
            turn = "rotation_quaternion" if b.rotation_mode == "QUATERNION" else "rotation_euler"
            b.keyframe_insert(turn, frame=k + 1)
            b.keyframe_insert("location", frame=k + 1)
    play(action, 1)
    return action
