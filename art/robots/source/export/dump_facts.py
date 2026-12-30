
import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); from wearlib import *
OUT=sys.argv[-1]; R={}; U={}
for k in rig.keys():
    try: d=rig.id_properties_ui(k).as_dict()
    except Exception: continue
    v=rig[k]
    if isinstance(v,(int,float)): U[k]=dict(min=d.get("min"),max=d.get("max"),default=d.get("default"),description=d.get("description"),items=[(i[0] if isinstance(i,(tuple,list)) else i,i[1] if isinstance(i,(tuple,list)) else "") for i in (d.get("items") or [])])
R["controls_on_MP_Rig"]=U; R["other_keys"]=[k for k in rig.keys() if k not in U]
R["garments"]=[dict(label=o["label"],object=o.name,**{k:(list(o[k]) if hasattr(o[k],"__len__") and not isinstance(o[k],str) else o[k]) for k in("slots","covers","replaces_body","layer") if k in o},materials=[m.name for m in WD["lod_full"](o).materials if m],triangles=WD["tri_count"](WD["lod_full"](o)),shape_keys=len(o.data.shape_keys.key_blocks) if o.data.shape_keys else 0) for o in WD["garments"]()]
R["outfits"]=json.loads(rig["outfits"]); b=rig.data.bones
R["skeleton"]=dict(total=len(b),deform=sum(x.use_deform for x in b),mixamorig=sum(x.name.startswith("mixamorig:") for x in b),swing=sum(x.name.startswith("SWG_") for x in b),swing_helpers=sum(x.name.startswith("SWT_") for x in b),piston_helpers=sum(x.name.startswith("HLP") for x in b),swing_names=sorted(x.name for x in b if x.name.startswith("SWG_")))
R["parts"]=[dict(object=o.name,**{k:o[k] for k in("part_slot","part_index","part_scheme") if k in o},triangles=WD["tri_count"](WD["lod_full"](o))) for o in WD["lod_objects"]() if "label" not in o]
R["collections"]=[c.name for c in bpy.data.collections]; R["texts"]=[t.name for t in bpy.data.texts]; R["materials"]=[m.name for m in bpy.data.materials if m.users]; R["images"]=[(i.name,tuple(i.size)) for i in bpy.data.images if i.size[0]]
R["blender"]=bpy.app.version_string; R["lod_levels"]=[str(x) for x in WD["LOD_LEVELS"]]
json.dump(R,open(OUT,"w",encoding="utf-8"),indent=1,default=str); print("## keys",{k:(len(v) if hasattr(v,"__len__") else v) for k,v in R.items()})
print("## ctl",json.dumps(U)[:6000]); print("## other",R["other_keys"],R["lod_levels"]); print("## sk",{k:v for k,v in R["skeleton"].items() if k!="swing_names"},R["skeleton"]["swing_names"][:7]); print("## texts",R["texts"]); print("## g0",R["garments"][0])
