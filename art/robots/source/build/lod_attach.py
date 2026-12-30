
# loads the prepared simpler meshes and stores them on their parts
import bpy,glob,json
def lod_attach(folder,W):
    n=0
    for f in sorted(glob.glob(folder+"/lods_*.blend")):
        with bpy.data.libraries.load(f,link=False) as (a,b): b.meshes=[x for x in a.meshes if ".LOD" in x]
        for m in b.meshes:
            o=bpy.data.objects[m["owner"]]; L=m["level"]; mats=json.loads(m["mats"])
            for i,x in enumerate(mats): m.materials[i]=(W["two_sided"](bpy.data.materials[x[:-3]]) if x.endswith(" 2s") else bpy.data.materials[x]) if x else None
            for k in("owner","level","mats"): del m[k]
            full=o.get("lod full") or o.data; assert ".LOD" not in full.name,full.name; o["lod full"]=full; old=o.get("lod %d"%L); o["lod %d"%L]=m
            if old: 
                if o.data==old: o.data=m
                bpy.data.meshes.remove(old)
            m.name=full.name+".LOD%d"%L; m.use_fake_user=False; n+=1
    for l in list(bpy.data.libraries): bpy.data.libraries.remove(l)
    return n
