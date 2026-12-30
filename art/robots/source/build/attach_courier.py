"""Run by make_courier.py inside the model: takes the courier garments from a file and dresses the robot's wardrobe with them."""
import bpy,json,sys
PART,OUT=sys.argv[-2:]
sc=bpy.data.scenes["Robot"]; bpy.context.window.scene=sc; rig=bpy.data.objects["MP_Rig"]
W={"__name__":"w"}; exec(compile(bpy.data.texts["robot_wardrobe.py"].as_string(),"w","exec"),W)
# the ones it has go first, with their materials
for o in [o for o in bpy.data.objects if o.name.startswith("MP_Wear_Courier")]: bpy.data.objects.remove(o)
for me in [m for m in bpy.data.meshes if "Courier" in m.name]: bpy.data.meshes.remove(me)
for m in [m for m in bpy.data.materials if "Courier" in m.name]: bpy.data.materials.remove(m)
before=set(bpy.data.objects); oldmat={m.name for m in bpy.data.materials}; oldimg={i.name for i in bpy.data.images}
with bpy.data.libraries.load(PART,link=False) as (a,b): b.objects=[n for n in a.objects if n.startswith("MP_Wear_Courier")]
new=[o for o in b.objects]; print("@@ got",[o.name for o in new])
import re
def base(n): return re.sub(r"\.\d{3}$","",n)
for m in bpy.data.materials:
    if m.name not in oldmat and m.node_tree:
        for nd in m.node_tree.nodes:
            if nd.type=="TEX_IMAGE" and nd.image and nd.image.name not in oldimg and base(nd.image.name) in oldimg: nd.image=bpy.data.images[base(nd.image.name)]
for o in new:
    for s in o.material_slots:
        if s.material and s.material.name not in oldmat and base(s.material.name) in oldmat: s.material=bpy.data.materials[base(s.material.name)]
    o.parent=rig
    for m in o.modifiers:
        if m.type=="ARMATURE": m.object=rig
    for c in list(o.users_collection): c.objects.unlink(o)
    bpy.data.collections["MP_Clothes"].objects.link(o)
for o in [o for o in bpy.data.objects if o not in before and o not in new]: bpy.data.objects.remove(o)
W["link"]()
for o in new:
    n=W["fix_inside_out"](o.data); print("@@ turned",o.name,n,"keys",[k.name for k in o.data.shape_keys.key_blocks]); print("@@ lods",W["make_lods"](o),[m.name for m in o.data.materials],flush=True)
f=json.loads(rig["outfits"]); f["Courier uniform"]=["Courier jacket","Courier backpack","Street joggers","Street sneakers"]; rig["outfits"]=json.dumps(f)
W["show_lod"](-1); bpy.ops.wm.save_as_mainfile(filepath=OUT,check_existing=False); print("@@ saved")
