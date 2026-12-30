"""What the part export and its plan have in common. Only reads the master model."""
import sys, os, json, time, math, collections
HERE = os.path.dirname(os.path.abspath(__file__)); SRC_DIR = os.path.join(os.path.dirname(os.path.dirname(HERE)), "source").replace("\\", "/")
sys.dont_write_bytecode = True; sys.path.insert(0, SRC_DIR + "/export")
import bpy, numpy as np
from explib import *
import explib
LIST = SRC_DIR + "/export/characters_list.py"; exec(open(LIST, encoding="utf-8").read()); explib.tint_ = globals().get("tint", explib.tint_)
all_objects = WD["lod_objects"]; BODIES = dict(A="Standard", B="Heavy", C="Light", D="Diva", F="Feminine")

# the 64 characters, then what they do not use: bare bodies with every head part, and the other garments on every body
used = {g for c in ALL_CH for g in c["wear"]}; CONTEXTS = [dict(c) for c in ALL_CH]
for k, b in enumerate(("AAAAA", "BBBBB", "CCCCC", "FFFFF", "CDDCD")): CONTEXTS.append(dict(name="bare_" + b, body=b, face=k % 4, jaw=k % 4, hair=k, ears=k % 2, scheme=0, wear=[]))
for g in sorted(o["label"] for o in WD["garments"]() if o["label"] not in used):
    for b in "ABCF": CONTEXTS.append(dict(name=f"{g}_{b}", body=b * 5, face=0, jaw=0, hair=0, ears=0, scheme=0, wear=[g]))
def put_on(i):
    """dresses the model as context i, in the model's own colours and metal"""
    WD["lod_objects"] = all_objects; wear(dict(CONTEXTS[i], tint={}, parts={}, scheme=0)); WD["show_lod"](-1); vl.update()
def is_wear(o): return o.name.startswith("MP_Wear")
def bone_zone(o):
    W = collections.Counter()
    for v in (o.get("lod full") or o.data).vertices:
        for g in v.groups: W[g.group] += g.weight
    b = o.vertex_groups[W.most_common(1)[0][0]].name.split(":")[-1]; s = "L" if b.startswith("Left") else "R" if b.startswith("Right") else ""
    if b in ("Head", "Neck", "HeadTop_End"): return "Head"
    if "ForeArm" in b or "Hand" in b: return "Hand" + s
    return "Arms" if "Arm" in b else "Feet" if "Foot" in b or "Toe" in b else "Legs" if "Leg" in b else "Hips" if b == "Hips" else "Torso"
def part_name(o):
    if is_wear(o): return "".join(w[:1].upper() + w[1:] for w in o["label"].replace("-", " ").split())
    slot, i = o.get("part_slot"), o.get("part_index")
    if slot in ("face", "jaw", "hair", "ears"): return f"Body_{slot.title()}{i}"
    if o.name == "MP_Ears": return "Body_Ears0"
    return f"Body_{bone_zone(o)}" + ("" if slot is None else "_" + "Standard Heavy Light".split()[i] if i < 3 else "_" + ("Diva" if i == 3 and slot not in ("torso", "hips") else "Feminine"))
def fit_of(o, hem, swing):
    """which body fits, fits under other clothes and slimming under a skirt shape this object now"""
    f = o.get("lod full") or o.data; keys = [[b.name, round(b.value, 2)] for b in f.shape_keys.key_blocks[1:] if abs(b.value) > .01] if f.shape_keys else []
    lw = leg_weight(o) if hem and o.name not in swing else None
    return keys, [round(x, 2) for x in hem] if lw is not None and len(lw) and lw.max() > .3 else None
