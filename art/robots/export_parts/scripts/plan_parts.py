"""Lists every part with its fits, and which parts each of the 64 characters is made of: parts.json"""
import sys, os; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from partlib import *
OUT = sys.argv[-1]; seen = {}; fits = {}; names = {}; skirt = {}
for i, c in enumerate(CONTEXTS):
    put_on(i); hem = skirt_hem(WD, rig, vl, bpy); swing = {o.name for o in WD["swing_garments"]()}; skirt[i] = [g for g in c["wear"] if g in ("Pleated mini skirt", "Diva pleated skirt", "Diva petal overskirt", "Neon qipao")]
    for o in all_objects():
        if o.visible_get() and len(o.data.polygons): seen.setdefault(o.name, []).append(i); fits[o.name, i] = fit_of(o, hem, swing); names.setdefault(o.name, None)
for n in names: names[n] = part_name(bpy.data.objects[n])
groups = {}
for n, where in seen.items(): groups.setdefault((names[n], tuple(where)), []).append(n)      # objects that always show together form one part
count = collections.Counter(k[0] for k in groups); number = collections.Counter(); parts = []; robots = {c["name"]: [] for c in ALL_CH}
for (name, where), members in sorted(groups.items()):
    number[name] += 1; pid = name if count[name] == 1 else f"{name}_{number[name]}"; found = {}
    for i in where: found.setdefault(json.dumps([fits[n, i] for n in members]), []).append(i)
    keyed = any((bpy.data.objects[n].get("lod full") or bpy.data.objects[n].data).shape_keys for n in members); table = []; taken = set()
    for s, at in found.items():
        keys = [k for m in json.loads(s) for k in m[0]]; slim = any(m[1] for m in json.loads(s)); body = sorted({k.split()[-1] for k, _ in keys if not k.startswith("under ") and not k.startswith("hair")}); under = sorted({k[6:] for k, _ in keys if k.startswith("under ")})
        label = "-".join(body) or ("Standard" if keyed else "Any"); label += "".join("_under" + "".join(u.title().split()) for u in under) + ("_slim" + "".join("".join(x.title().split()) for x in skirt[at[0]]) if slim else ""); k = 2; base = label
        while label in taken: label = f"{base}_{k}"; k += 1
        taken.add(label); table.append(dict(fit=label, context=at[0], keys=keys))
        for i in at:
            if i < len(ALL_CH): robots[ALL_CH[i]["name"]].append([pid, label])
    parts.append(dict(name=pid, objects=members, fits=table))
json.dump(dict(parts=parts, robots=[dict({k: c[k] for k in ("name", "body", "scheme", "wear")}, metals=c.get("parts", {}), colours=c.get("tint", {}), parts=robots[c["name"]]) for c in ALL_CH]), open(OUT, "w"), indent=1)
print("@@ parts", len(parts), "garments", sum(not p["name"].startswith("Body_") for p in parts), "fits", sum(len(p["fits"]) for p in parts))
for p in parts: print("@@P", p["name"], len(p["objects"]), [f["fit"] for f in p["fits"]][:30])
