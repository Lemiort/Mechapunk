# REQ-277
"""Puts the movements of the CC0 libraries onto the robots' skeleton, makes
those on stairs from the walk (robot_stair_clips.py) and writes clips.glb, as specs/004-animated-robots/contracts/robot-assets.md
describes. Runs in Blender on the master model, which is only read:

    blender -b <model>/robot_rigged.blend --python scripts/make_robot_clips.py
        -- <model> <UAL1_Standard.glb> <UAL1_Standard_RM.glb>
           <UAL2_Standard.glb> <out> [--check] [--stairs] [--only Name,Name]

<out> holds the catalogue.json of pack_robot_parts.py, which gets the walk's
stride. --check also renders each clip on the four bodies into <out>/../check.
--stairs makes only those on stairs anew and puts them into the clips.glb that
is there: the skirts of the others would come out a little different. --only does
the same for the movements named.
The model's own scripts (<model>/source/export) do the retargeting, the
pistons and the skirt bones.
"""
import json
import os
import struct
import sys

import bpy
from mathutils import Matrix, Quaternion, Vector

ARGS = sys.argv[sys.argv.index("--") + 1:]
CHECK = "--check" in ARGS
STAIRS_ONLY = "--stairs" in ARGS
ONLY = set()
if "--only" in ARGS:
    ONLY = set(ARGS.pop(ARGS.index("--only") + 1).split(","))
    ARGS.remove("--only")
MODEL, UAL1, UAL1_RM, UAL2, OUT = [os.path.abspath(a) for a in ARGS
                                   if a not in ("--check", "--stairs")]
EXPORT = os.path.join(MODEL, "source", "export")
if os.path.commonpath([OUT, MODEL]) == MODEL:
    sys.exit("the output must not be inside the model folder")
sys.path.insert(0, EXPORT)
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import explib  # noqa: E402  (the model's own helpers)
from explib import *  # noqa: E402,F401,F403
from pokefix import patch_swing  # noqa: E402
from robot_stair_clips import climb  # noqa: E402
from robot_work_clips import PANEL, drinking, looking, typing  # noqa: E402

CLIPS = (("Walk", UAL1, "Walk_Loop"), ("Stand", UAL1, "Idle_Loop"),
         ("Sit", UAL1, "Sitting_Idle_Loop"), ("Lie", UAL2, "LayToIdle"),
         # Robots that talk: who speaks, and how the other answers. REQ-365
         ("Talk", UAL1, "Idle_Talking_Loop"),
         ("SitTalk", UAL1, "Sitting_Talking_Loop"),
         ("Nod", UAL2, "Yes"), ("Shake", UAL2, "Idle_No_Loop"),
         # Robots at work; "Type" is made from the seated rest. REQ-366
         ("Use", UAL1, "Interact"), ("Reach", UAL1, "PickUp_Table"),
         ("Fix", UAL1, "Fixing_Kneeling"),
         # Guests and who stands about; "Drink", "Play" and "Look" are made from
         # the rests. REQ-367, REQ-368
         ("Dance", UAL1, "Dance_Loop"), ("Fold", UAL2, "Idle_FoldArms_Loop"),
         ("Phone", UAL2, "Idle_TalkingPhone_Loop"))


def mixamo_names():
    """The libraries' bone names as the retargeting knows them."""
    names = {"root": "_root", "pelvis": "Hips", "spine_01": "Spine",
             "spine_02": "Spine1", "spine_03": "Spine2", "neck_01": "Neck",
             "Head": "Head"}
    limbs = {"clavicle": "Shoulder", "upperarm": "Arm", "lowerarm": "ForeArm",
             "hand": "Hand", "thigh": "UpLeg", "calf": "Leg", "foot": "Foot",
             "ball": "ToeBase"}
    for short, side in (("l", "Left"), ("r", "Right")):
        for theirs, ours in limbs.items():
            names[f"{theirs}_{short}"] = side + ours
        for finger in ("thumb", "index", "middle", "ring", "pinky"):
            for joint in (1, 2, 3):
                names[f"{finger}_0{joint}_{short}"] = (
                    f"{side}Hand{finger.title()}{joint}")
    return names


def load(path, want):
    """The library's armature playing `want`, with Mixamo's bone names, and
    everything the import added."""
    before = set(bpy.data.objects)
    actions = set(bpy.data.actions)
    bpy.ops.import_scene.gltf(filepath=path)
    new = [o for o in bpy.data.objects if o not in before]
    source = next(o for o in new if o.type == "ARMATURE")
    action = next(a for a in bpy.data.actions if a not in actions
                  and (a.name == want or a.name.startswith(want + "_Armature")
                       or a.name.startswith(want + ".")))
    source.animation_data_create()
    for track in list(source.animation_data.nla_tracks):
        source.animation_data.nla_tracks.remove(track)
    source.animation_data.action = action
    source.animation_data.action_slot = action.slots[0]
    for theirs, ours in mixamo_names().items():
        if theirs in source.data.bones:
            source.data.bones[theirs].name = ours
    return source, new


def drop(objects):
    for o in objects:
        bpy.data.objects.remove(o)


def retargeted(name, path, want):
    source, new = load(path, want)
    explib.ns["retarget"](source, explib.rig, "clip_" + name)
    action = explib.rig.animation_data.action
    drop(new)
    return action


def hold_first_frame(action):
    """Lying is the first frame of getting up, held."""
    for layer in action.layers:
        for strip in layer.strips:
            for bag in strip.channelbags:
                for curve in bag.fcurves:
                    points = curve.keyframe_points
                    while len(points) > 1:
                        points.remove(points[-1])
                    curve.update()
    action.use_frame_range = True
    action.frame_start, action.frame_end = 1, 2


def slowed(action, times):
    """It takes so many times as long."""
    for layer in action.layers:
        for strip in layer.strips:
            for bag in strip.channelbags:
                for curve in bag.fcurves:
                    for point in curve.keyframe_points:
                        for at in (point.handle_left, point.co, point.handle_right):
                            at.x = 1 + (at.x - 1) * times
                    curve.update()
    action.use_frame_range = False


def eased(action, rest, rounds=2, ease=10):
    """`rounds` rounds of a loop that begin and end in the first pose of `rest`,
    `ease` frames long each: the game changes movements without blending."""
    def curves(of):
        return {(c.data_path, c.array_index): c for layer in of.layers
                for strip in layer.strips for bag in strip.channelbags
                for c in bag.fcurves}

    first, last = (int(round(x)) for x in action.frame_range)
    length = last - first
    still = {key: c.evaluate(rest.frame_range[0])
             for key, c in curves(rest).items()}
    own = curves(action)
    frames = range(rounds * length + 1)
    bones = {}
    for (path, index), curve in own.items():
        bones.setdefault(path, {})[index] = [
            curve.evaluate(first + f % length) for f in frames]
    for path, channels in bones.items():
        base = {i: still.get((path, i), values[0])
                for i, values in channels.items()}
        turn = path.endswith("rotation_quaternion")
        for f in frames:
            x = min(1.0, f / ease, (frames[-1] - f) / ease)
            x = x * x * (3 - 2 * x)
            sign = 1.0
            if turn and sum(base[i] * channels[i][f] for i in channels) < 0:
                sign = -1.0
            mixed = {i: base[i] + (sign * channels[i][f] - base[i]) * x
                     for i in channels}
            size = 1.0
            if turn and len(mixed) == 4:
                size = sum(v * v for v in mixed.values()) ** 0.5
            for i in channels:
                channels[i][f] = mixed[i] / size
        for index, values in channels.items():
            points = own[path, index].keyframe_points
            points.clear()
            points.add(len(values))
            for f, value in enumerate(values):
                points[f].co = (first + f, value)
                points[f].interpolation = "LINEAR"
            own[path, index].update()
    action.use_frame_range = True
    action.frame_start, action.frame_end = first, first + rounds * length


def stride():
    """Metres of ground one round of the walk covers, on the robots' legs."""
    source, new = load(UAL1_RM, "Walk_Loop")
    action = source.animation_data.action
    first, last = (int(round(x)) for x in action.frame_range)
    scene = bpy.context.scene
    places = []
    for frame in (first, last):
        scene.frame_set(frame)
        bpy.context.view_layer.update()
        posed = source.evaluated_get(bpy.context.evaluated_depsgraph_get())
        places.append(posed.matrix_world @ posed.pose.bones["_root"].head)

    def leg(data, prefix):
        return (data.bones[prefix + "LeftUpLeg"].head_local
                - data.bones[prefix + "LeftFoot"].head_local).length

    scale = (leg(explib.rig.data, "mixamorig:")
             / (leg(source.data, "") * source.matrix_world.to_scale().x))
    travel = places[1] - places[0]
    drop(new)
    return Vector((travel.x, travel.y, 0)).length * scale


# ---------- one clips.glb from the exports ----------
def read_glb(path):
    with open(path, "rb") as file:
        data = file.read()
    length = struct.unpack_from("<I", data, 12)[0]
    return json.loads(data[20:20 + length]), bytearray(data[28 + length:])


def add_accessor(gltf, binary, raw, component, count, kind, **extra):
    while len(binary) % 4:
        binary.append(0)
    gltf["bufferViews"].append(
        {"buffer": 0, "byteOffset": len(binary), "byteLength": len(raw)})
    binary.extend(raw)
    gltf["accessors"].append(
        {"bufferView": len(gltf["bufferViews"]) - 1,
         "componentType": component, "count": count, "type": kind, **extra})
    return len(gltf["accessors"]) - 1


def merge_clip(gltf, binary, path):
    other, data = read_glb(path)
    nodes = {n["name"]: i for i, n in enumerate(gltf["nodes"])}
    copied = {}

    def copy(index):
        if index not in copied:
            accessor = dict(other["accessors"][index])
            view = other["bufferViews"][accessor.pop("bufferView")]
            start = view.get("byteOffset", 0)
            raw = data[start:start + view["byteLength"]]
            component = accessor.pop("componentType")
            count, kind = accessor.pop("count"), accessor.pop("type")
            copied[index] = add_accessor(gltf, binary, raw, component, count,
                                         kind, **accessor)
        return copied[index]

    for animation in other["animations"]:
        for sampler in animation["samplers"]:
            sampler["input"] = copy(sampler["input"])
            sampler["output"] = copy(sampler["output"])
        for channel in animation["channels"]:
            name = other["nodes"][channel["target"]["node"]]["name"]
            channel["target"]["node"] = nodes[name]
        gltf["animations"].append(animation)


def add_stand_in(gltf, binary):
    """A box as large as a dressed robot, and a point at every joint: NEE
    drops a joint that no vertex uses."""
    skin = gltf["skins"][0]
    hips = next(i for i, n in enumerate(skin["joints"])
                if gltf["nodes"][n]["name"].endswith("Hips"))
    accessor = gltf["accessors"][skin["inverseBindMatrices"]]
    view = gltf["bufferViews"][accessor["bufferView"]]
    start = view.get("byteOffset", 0) + accessor.get("byteOffset", 0)
    corners = [(x, y, z) for x in (-0.4, 0.4) for y in (0.0, 1.8)
               for z in (-0.25, 0.25)]
    faces = ((0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6),
             (0, 2, 6, 4), (1, 5, 7, 3))
    indices = [f[i] for f in faces for i in (0, 1, 2, 0, 2, 3)]
    points, bound = list(corners), [hips] * len(corners)
    for joint in range(len(skin["joints"])):
        m = struct.unpack_from("<16f", binary, start + 64 * joint)
        place = tuple(-sum(m[4 * c + r] * m[12 + r] for r in range(3))
                      for c in range(3))
        indices += [len(points) + i for i in range(3)]
        points += [place] * 3
        bound += [joint] * 3
    count = len(points)
    position = add_accessor(
        gltf, binary, b"".join(struct.pack("<3f", *p) for p in points), 5126,
        count, "VEC3", min=[min(p[i] for p in points) for i in range(3)],
        max=[max(p[i] for p in points) for i in range(3)])
    joints = add_accessor(
        gltf, binary,
        b"".join(struct.pack("<4H", j, 0, 0, 0) for j in bound), 5123, count,
        "VEC4")
    weights = add_accessor(
        gltf, binary, struct.pack("<4f", 1, 0, 0, 0) * count, 5126, count,
        "VEC4")
    index = add_accessor(
        gltf, binary, struct.pack(f"<{len(indices)}H", *indices), 5123,
        len(indices), "SCALAR")
    gltf["meshes"] = [{"name": "StandIn", "primitives": [{
        "attributes": {"POSITION": position, "JOINTS_0": joints,
                       "WEIGHTS_0": weights}, "indices": index}]}]
    gltf["nodes"].append({"name": "StandIn", "mesh": 0, "skin": 0})
    gltf["scenes"][0]["nodes"].append(len(gltf["nodes"]) - 1)


def write_clips(paths, out):
    gltf, binary = read_glb(paths[0])
    for path in paths[1:]:
        merge_clip(gltf, binary, path)
    add_stand_in(gltf, binary)
    write_glb(gltf, binary, out)


def replace_clips(names, paths, out):
    """Puts these clips into `out` in place of its own of the same names."""
    gltf, binary = read_glb(out)
    gltf["animations"] = [a for a in gltf["animations"]
                          if a["name"] not in names]
    for path in paths:
        merge_clip(gltf, binary, path)
    write_glb(gltf, binary, out)


def write_glb(gltf, binary, out):
    while len(binary) % 4:
        binary.append(0)
    gltf["buffers"] = [{"byteLength": len(binary)}]
    text = json.dumps(gltf).encode()
    text += b" " * (-len(text) % 4)
    with open(out, "wb") as file:
        file.write(struct.pack("<4sII", b"glTF", 2,
                               28 + len(text) + len(binary)))
        file.write(struct.pack("<I4s", len(text), b"JSON") + text)
        file.write(struct.pack("<I4s", len(binary), b"BIN\0") + binary)


# ---------- the pictures to look at ----------
def box(name, size, place):
    bpy.ops.mesh.primitive_cube_add(location=place)
    cube = bpy.context.object
    cube.name = name
    cube.scale = [s / 2 for s in size]
    return cube


def check_pictures(actions, characters, folder):
    """Each clip on the four bodies in trousers, a skirt and the long coat,
    the sitting one with a chair whose seat is 0.45 m high. The skirt bones
    move as clips.glb moves them: simulated once, for the qipao."""
    os.makedirs(folder, exist_ok=True)
    by_name = {tuple(c["name"].split("_", 3)[2:]): c for c in characters}
    coat = by_name["Standard", "Detective"]["wear"]
    chair = box("check_chair", (0.45, 0.45, 0.45), (0, 0.1, 0.225))
    floor = box("check_floor", (6, 6, 0.02), (0, 0, -0.011))
    for name, action in actions.items():
        lie = name == "Lie"
        explib.wear(by_name["Light", "Qipao"])
        explib.play(action, 1)
        scene = explib.sc
        scene.frame_start, scene.frame_end = (
            int(round(x)) for x in action.frame_range)
        if not lie:
            explib.WD["swing_bake"](0.5)
        frame = 1 if lie else (scene.frame_start + scene.frame_end) // 2
        chair.hide_render = not name.startswith("Sit")
        eye, height = ((3.0, -1.6, 2.6), 0.2) if lie else (
            (3.4, -2.4, 1.6), 0.85)
        for style in ("Standard", "Heavy", "Light", "Feminine"):
            office = by_name[style, "Office"]
            for dress_name, character in (
                    ("trousers", office),
                    ("skirt", by_name[style, "HoodieSkirt"]),
                    ("coat", dict(office, wear=coat))):
                explib.wear(character)
                scene.frame_set(frame)
                explib.cam(eye, (0, 0, height), 60, 360, 440,
                           f"{folder}/{style}_{dress_name}_{name}.png", 8)
        if not lie:
            explib.WD["swing_clear"]()
    drop([chair, floor])

def ease_cloth(path, movements, seconds=1 / 3):
    """The simulated cloth of each movement begins and ends as the first
    picture of its rest has it: its bones are baked after `eased`."""
    with open(path, "rb") as file:
        data = bytearray(file.read())
    size = struct.unpack_from("<I", data, 12)[0]
    gltf = json.loads(data[20:20 + size])

    def place(index):
        accessor = gltf["accessors"][index]
        view = gltf["bufferViews"][accessor["bufferView"]]
        width = {"SCALAR": 1, "VEC3": 3, "VEC4": 4}[accessor["type"]]
        assert accessor["componentType"] == 5126 and "byteStride" not in view
        start = 28 + size + view.get("byteOffset", 0) + accessor.get("byteOffset", 0)
        return start, width, accessor["count"]

    def read(index):
        start, width, count = place(index)
        flat = struct.unpack_from(f"<{width * count}f", data, start)
        return [flat[i:i + width] for i in range(0, len(flat), width)]

    def turns(name):
        animation = next(a for a in gltf["animations"] if a["name"] == name)
        return {gltf["nodes"][c["target"]["node"]]["name"]: animation["samplers"][c["sampler"]]
                for c in animation["channels"] if c["target"]["path"] == "rotation"}

    for name, rest in movements:
        still = turns(rest)
        for bone, sampler in turns(name).items():
            if not bone.startswith("SWG") or bone not in still:
                continue
            base = read(still[bone]["output"])[0]
            times = [t[0] for t in read(sampler["input"])]
            values = []
            for time, value in zip(times, read(sampler["output"])):
                x = min(1.0, (time - times[0]) / seconds, (times[-1] - time) / seconds)
                x = x * x * (3 - 2 * x)
                sign = -1.0 if sum(a * b for a, b in zip(base, value)) < 0 else 1.0
                mixed = [a + (sign * b - a) * x for a, b in zip(base, value)]
                length = sum(v * v for v in mixed) ** 0.5
                values += [v / length for v in mixed]
            struct.pack_into(f"<{len(values)}f", data, place(sampler["output"])[0], *values)
    with open(path, "wb") as file:
        file.write(data)


# What each gesture begins and ends in.
RESTS = [("Talk", "Stand"), ("SitTalk", "Sit"), ("Nod", "Stand"), ("Shake", "Stand"), ("Use", "Stand"), ("Reach", "Stand"), ("Fix", "Stand"),
         ("Type", "Sit"), ("Drink", "Sit"), ("Play", "Stand"), ("Look", "Stand"),
         ("Dance", "Stand"), ("Fold", "Stand"), ("Phone", "Stand")]


def main():
    explib.LIST = os.path.join(EXPORT, "characters_list.py")
    with open(explib.LIST, encoding="utf-8") as file:
        exec(file.read(), explib.__dict__)
    explib.tint_ = explib.__dict__.get("tint", explib.tint_)
    all_characters = explib.__dict__["ALL_CH"]

    skeleton, export_scene = explib.clean_skeleton()
    explib.XS = export_scene
    export_scene.render.fps = explib.sc.render.fps
    actions = {name: retargeted(name, path, want)
               for name, path, want in CLIPS}
    hold_first_frame(actions["Lie"])
    eased(actions["Talk"], actions["Stand"])
    eased(actions["SitTalk"], actions["Sit"])
    slowed(actions["Reach"], 3)
    for name in ("Use", "Reach", "Fix"):
        eased(actions[name], actions["Stand"], rounds=1)
    actions["Type"] = typing(explib.rig, explib.play, actions["Sit"])
    eased(actions["Type"], actions["Sit"], rounds=1, ease=14)
    for name, rounds in (("Dance", 8), ("Fold", 3), ("Phone", 3)):
        eased(actions[name], actions["Stand"], rounds=rounds, ease=14)
    actions["Play"] = typing(explib.rig, explib.play, actions["Stand"], "Play", PANEL)
    eased(actions["Play"], actions["Stand"], rounds=1, ease=14)
    actions["Drink"] = drinking(explib.rig, explib.play, actions["Sit"])
    eased(actions["Drink"], actions["Sit"], rounds=1)
    actions["Look"] = looking(explib.rig, explib.play, actions["Stand"])
    eased(actions["Look"], actions["Stand"], rounds=1)
    for name, up in (("StairsUp", True), ("StairsDown", False)):
        actions[name] = climb(explib.rig, explib.play, actions["Walk"], name, up)
    if STAIRS_ONLY:
        actions = {n: a for n, a in actions.items() if n.startswith("Stairs")}
    if ONLY:
        if ONLY - set(actions):
            sys.exit(f"no such movements: {sorted(ONLY - set(actions))}")
        actions = {n: a for n, a in actions.items() if n in ONLY}
    walk_stride = stride()

    # The bake of one clip is the model's own, as export_animations.py has it.
    with open(os.path.join(EXPORT, "export_animations.py"),
              encoding="utf-8") as file:
        text = file.read()
    bake = text[text.index("B=[b.name"):text.index("from pokefix")]
    space = dict(explib.__dict__, SK=skeleton, XS=export_scene,
                 Quaternion=Quaternion, Matrix=Matrix, os=os)
    exec(bake, space)
    patch_swing(explib.WD, EXPORT, 0.06, 0.5)
    explib.wear(next(c for c in all_characters
                     if c["name"].endswith("Light_Qipao")))
    parts = os.path.join(OUT, "_clips")
    os.makedirs(parts, exist_ok=True)
    paths = []
    for name, action in actions.items():
        paths.append(f"{parts}/{name}.glb")
        # Lying, the simulated cloth is thrown up; it follows the hips.
        space["bake_clip"](name, action, paths[-1], name != "Lie")
    clips = os.path.join(OUT, "clips.glb")
    if STAIRS_ONLY or ONLY:
        replace_clips(list(actions), paths, clips)
    else:
        write_clips(paths, clips)
    ease_cloth(clips, [(name, rest) for name, rest in RESTS if name in actions])
    for path in paths:
        os.remove(path)
    os.rmdir(parts)

    if STAIRS_ONLY or ONLY:
        if CHECK:
            check_pictures(actions, all_characters, os.path.join(os.path.dirname(OUT), "robot-check"))
        print("## clips done", flush=True)
        return
    catalogue = os.path.join(OUT, "catalogue.json")
    with open(catalogue, encoding="utf-8") as file:
        listing = json.load(file)
    listing["walkStride"] = round(walk_stride, 3)
    with open(catalogue, "w", encoding="utf-8") as file:
        json.dump(listing, file, indent=1)
    print(f"## stride {walk_stride:.3f} m", flush=True)

    if CHECK:
        check_pictures(actions, all_characters,
                       os.path.join(os.path.dirname(OUT), "robot-check"))
    print("## clips done", flush=True)


main()
