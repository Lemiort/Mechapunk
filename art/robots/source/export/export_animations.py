
import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from explib import *
import explib
from mathutils import Quaternion
OUT,REF,LIST,I0,N=sys.argv[-5:]; exec(open(LIST,encoding="utf-8").read()); I0,N=int(I0),int(N); explib.tint_=globals().get("tint",explib.tint_)
SK,XS=clean_skeleton(); explib.XS=XS; XS.render.fps=sc.render.fps
A=clips(REF)
def one(fn,want):
    old=set(bpy.data.objects); acts=set(bpy.data.actions); bpy.ops.import_scene.gltf(filepath=REF+"/"+fn); new=[o for o in bpy.data.objects if o not in old]; src=next(o for o in new if o.type=="ARMATURE")
    a=next(a for a in bpy.data.actions if a not in acts and a.name.split("_")[0].split(".")[0]==want); src.animation_data_create()
    for t in list(src.animation_data.nla_tracks): src.animation_data.nla_tracks.remove(t)
    src.animation_data.action=a; src.animation_data.action_slot=a.slots[0]; ns["retarget"](src,rig,"clip_"+want); r=rig.animation_data.action
    for o in new: bpy.data.objects.remove(o)
    return r
CLIPS={"Idle":one("xbot.glb","idle"),"Walk":A["walk"],"Run":A["run"],"Dance":A["samba"]}
B=[b.name for b in SK.data.bones]; B.sort(key=lambda n:len(SK.data.bones[n].parent_recursive)); PAR=[B.index(SK.data.bones[n].parent.name) if SK.data.bones[n].parent else -1 for n in B]
RL=[np.array(SK.data.bones[n].matrix_local) for n in B]; RI=[np.linalg.inv(RL[i] if p<0 else np.linalg.inv(RL[p])@RL[i]) for i,p in enumerate(PAR)]
def bake_clip(name,act,path,swing):
    f0,f1=(int(round(x)) for x in act.frame_range); play(act,f0); sc.frame_start,sc.frame_end=f0,f1; inf=None
    if swing: inf=WD["swing_bake"](.5)
    n=f1-f0+1; Q=np.zeros((n,len(B),4)); T=np.zeros((n,len(B),3)); last=[None]*len(B); mxs=0
    for k in range(n):
        sc.frame_set(f0+k); vl.update(); pb=rig.evaluated_get(bpy.context.evaluated_depsgraph_get()).pose.bones; M=[np.array(pb[b].matrix) for b in B]
        for i,p in enumerate(PAR):
            m=Matrix(RI[i]@(M[i] if p<0 else np.linalg.inv(M[p])@M[i])); l,q,s=m.decompose(); mxs=max(mxs,max(abs(x-1) for x in s) if swing or not B[i].startswith("SWG_") else 0)
            if last[i]: q.make_compatible(last[i])
            last[i]=q; Q[k,i]=q; T[k,i]=l
    if swing: WD["swing_clear"]()
    if swing and inf["loop"]:
        for i,b in enumerate(B):
            if not b.startswith("SWG_"): continue
            q0,q1=Quaternion(Q[0,i]),Quaternion(Q[-1,i]); fix=q1.inverted()@q0; fix.normalize()
            if fix.w<0: fix.negate()
            prev=None
            for k in range(n):
                t=min(1,max(0,(k/(n-1)-.35)/.65)); t=t*t*(3-2*t); q=Quaternion(Q[k,i])@Quaternion().slerp(fix,t)
                if prev: q.make_compatible(prev)
                Q[k,i]=prev=q
    out=bpy.data.actions.new(name); SK.animation_data_create(); SK.animation_data.action=out; fr=np.arange(n)
    for i,b in enumerate(B):
        if not swing and b.startswith("SWG_"): continue
        for prop,V,tol in(("rotation_quaternion",Q[:,i],2e-5),("location",T[:,i],2e-5)):
            rest=np.array([1,0,0,0]) if prop[0]=="r" else np.zeros(3); still=np.abs(V-V[0]).max()<tol
            if still and np.abs(V[0]-rest).max()<tol and b!="mixamorig:Hips": continue
            for c in range(V.shape[1]):
                fc=out.fcurve_ensure_for_datablock(SK,f'pose.bones["{b}"].{prop}',index=c,group_name=b); v=V[:1,c] if still else V[:,c]; fc.keyframe_points.add(len(v)); fc.keyframe_points.foreach_set("co",np.stack([fr[:len(v)],v],1).ravel())
                for kp in fc.keyframe_points: kp.interpolation='LINEAR'
                fc.update()
    if SK.animation_data.action_slot is None: SK.animation_data.action_slot=out.slots[0]
    XS.frame_start,XS.frame_end=0,n-1
    export_glb(path,[SK],True,export_animation_mode='ACTIVE_ACTIONS',export_force_sampling=True,export_optimize_animation_size=True,export_optimize_animation_keep_anim_armature=False,export_frame_range=True,export_anim_slide_to_zero=True,export_nla_strips_merged_animation_name=name)
    SK.animation_data.action=None; bpy.data.actions.remove(out); d=np.abs(Q[0]-Q[-1]).max(); print("##  ",os.path.basename(path),n,"frames",round((n-1)/sc.render.fps,2),"s",os.path.getsize(path)//1024,"KB scale err",round(mxs,4),"loop gap",round(float(d),3),"hips travel",[round(float(x),3) for x in T[-1,B.index("mixamorig:Hips")]-T[0,B.index("mixamorig:Hips")]],inf or "",flush=True)
from pokefix import patch_swing
patch_swing(WD,os.path.dirname(os.path.abspath(__file__)),.06,.5)
wear(next(c for c in ALL_CH if c["name"].endswith("Light_Qipao")))
for k,a in CLIPS.items(): bake_clip(k,a,f"{OUT}/Anim_{k}.glb",True)
print("## done")
