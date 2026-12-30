
import bpy,sys,os
from mathutils import Vector
from mathutils.bvhtree import BVHTree
sc=bpy.data.scenes["Robot"]; bpy.context.window.scene=sc; rig=bpy.data.objects["MP_Rig"]; vl=sc.view_layers[0]
ns={"__name__":"mx"}; exec(compile(bpy.data.texts["mixamo_import.py"].as_string(),"mx","exec"),ns)
SL=("torso","shoulders","arms","hips","legs")
WD={"__name__":"wd"}; exec(compile(bpy.data.texts["robot_wardrobe.py"].as_string(),"wd","exec"),WD); import json
FIT=json.loads(rig["outfits"]); FIT["Naked"]=[]; FIT["Diva bare"]=[]; FIT["Detective suit"]=[n for n in FIT["Detective"] if "trench coat" not in n and "fedora" not in n]
# face, jaw, scheme, mood, hair, ears, body
LOOK={"Detective":(0,1,2,1,0,1,"AAAAA"),"Detective suit":(0,1,2,1,0,1,"AAAAA"),"Street":(2,0,0,2,0,0,"AAAAA"),"Monk":(0,1,3,0,0,0,"AAAAA"),"Naked":(0,0,0,0,0,0,"AAAAA"),"Neon qipao":(0,1,3,0,3,0,"CCCCC"),"Arcade":(0,0,0,2,3,0,"CCCCC"),"Gala":(0,1,1,0,1,0,"CCCCC"),"Netrunner":(2,0,4,4,1,0,"CCCCC"),"Rain runner":(1,2,2,5,0,0,"CCCCC"),"Corset punk":(1,0,2,5,2,1,"CCCCC"),"Diva":(3,3,8,0,4,0,"CDDCD"),"Diva bare":(3,3,8,0,4,0,"CDDCD")}
def G_(n): return next(o for o in WD["garments"]() if o["label"]==n)
def bidx(s,x): return ({"torso":3,"hips":3}.get(s,4) if x=="F" else "ABCD".index(x))
def dress(name,body=None,look=None,items=None,**kw):
    f,j,c,m,h,e,b=look or LOOK.get(name,LOOK["Naked"]); body=body or b
    for s,x in zip(SL,body): rig[s]=bidx(s,x)
    rig["face"],rig["jaw"],rig["scheme"],rig["mood"],rig["hair"],rig["ears"]=f,j,c,m,h,e
    for k,v in kw.items(): rig[k]=v
    hu=name.startswith("Detective"); bpy.data.objects["MP_Jaw_B_Tusk"]["part_scheme"]=bpy.data.objects["MP_Ears_B_Blade"]["part_scheme"]=4 if hu else 0
    WD["wear_only"](items or FIT[name]); vl.update()
def relaxed():
    from mathutils import Quaternion
    from math import radians
    play(None,1)
    def rot(n,ax,d): b=rig.pose.bones["mixamorig:"+n]; b.rotation_mode='QUATERNION'; b.rotation_quaternion=b.rotation_quaternion@Quaternion({"X":(1,0,0),"Y":(0,1,0),"Z":(0,0,1)}[ax],radians(d))
    for s,g in(("Left",-1),("Right",1)):
        rot(s+"Arm","Z",62); rot(s+"ForeArm","X",22*g)
        for f in("Index","Middle","Ring","Pinky"):
            for i in(1,2,3): rot(f"{s}Hand{f}{i}","Z",16)
FR=(1.9,-5.0,1.35); BK=(-1.9,5.0,1.5)
def clips(REF):
    out={}; ns["import_clip"](REF+"/samba.fbx",rig); out["samba"]=rig.animation_data.action
    for fn,want in(("xbot.glb",("walk","run")),):
        old=set(bpy.data.objects); acts=set(bpy.data.actions); bpy.ops.import_scene.gltf(filepath=REF+"/"+fn); new=[o for o in bpy.data.objects if o not in old]; src=next(o for o in new if o.type=="ARMATURE")
        for a in [a for a in bpy.data.actions if a not in acts]:
            if a.name.split("_")[0].split(".")[0] in want:
                src.animation_data_create(); 
                for t in list(src.animation_data.nla_tracks): src.animation_data.nla_tracks.remove(t)
                src.animation_data.action=a; src.animation_data.action_slot=a.slots[0]; n=a.name; r=ns["retarget"](src,rig,"clip_"+n); out[n]=rig.animation_data.action
        for o in new: bpy.data.objects.remove(o)
    return out
def play(a,f):
    rig.animation_data_create(); rig.animation_data.action=a
    if a is None:
        for b in rig.pose.bones: b.matrix_basis.identity()
    elif rig.animation_data.action_slot is None: rig.animation_data.action_slot=a.slots[0]
    sc.frame_set(int(f)); vl.update()
def cam(loc,tgt,lens,w,h,fn,samples=24):
    c=sc.camera; c.data.lens=lens; c.location=loc; c.rotation_euler=(Vector(tgt)-Vector(loc)).to_track_quat('-Z','Y').to_euler(); r=sc.render; r.resolution_x,r.resolution_y,r.resolution_percentage=w,h,100; r.image_settings.file_format='PNG'; r.filepath=fn
    try: sc.eevee.taa_render_samples=samples
    except Exception: pass
    bpy.ops.render.render(write_still=True)
def hips(): return rig.pose.bones["mixamorig:Hips"].head.copy()
