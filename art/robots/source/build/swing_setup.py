
# adds the swing bones to MP_Rig and moves the skirt / coat weights onto them (safe to run twice)
import bpy, numpy as np
from math import *
from mathutils import Vector
SW_N=12; SW_Z=(.975,.79,.64,.48,.30,.07); SW_LABELS=("Clear raincoat","Evening gown","Detective trench coat","Monk rope belt","Monk skirt","Neon qipao","Pleated mini skirt","Diva petal overskirt","Diva pleated skirt")
def swing_setup(rig,W_skirt):
    vl=bpy.context.view_layer; M="mixamorig:"
    if bpy.context.mode!="OBJECT": bpy.ops.object.mode_set(mode="OBJECT")
    act=vl.objects.active; sel=[o for o in vl.objects if o.select_get()]
    for o in sel: o.select_set(False)
    rig.select_set(True); vl.objects.active=rig; bpy.ops.object.mode_set(mode="EDIT"); eb=rig.data.edit_bones
    for b in [b for b in eb if b.name.startswith(("SWG_","SWT_"))]: eb.remove(b)
    at=lambda c,z:Vector((.150*sin(2*pi*c/SW_N),.010-.120*cos(2*pi*c/SW_N),z)); L=len(SW_Z)-1
    for c in range(SW_N):
        par=eb[M+"Hips"]
        for l in range(L):
            for k in("SWG","SWT"):
                b=eb.new(f"{k}_{c*360//SW_N:03d}_{l+1}"); b.head=at(c,SW_Z[l]); b.tail=at(c,SW_Z[l+1]); b.align_roll(Vector((sin(2*pi*c/SW_N),-cos(2*pi*c/SW_N),0)))
                if k=="SWG": b.parent=par; b.use_connect=l>0; par=b; b.use_deform=True
                else: b.use_deform=False
    bpy.ops.object.mode_set(mode="OBJECT"); ad=rig.data
    for nm,pre in(("Cloth swing","SWG_"),("Cloth swing targets","SWT_")):
        col=ad.collections.get(nm) or ad.collections.new(nm); col.is_visible=False
        for b in ad.bones:
            if b.name.startswith(pre):
                for x in list(b.collections): x.unassign(b)
                col.assign(b)
    if "swing" not in rig: rig["swing"]=0.0
    rig.id_properties_ui("swing").update(min=0.,max=1.,description="0 = skirts and coats follow the legs, 1 = they use the baked swing")
    for pb in rig.pose.bones:
        if not pb.name.startswith(("SWG_","SWT_")): continue
        pb.rotation_mode="QUATERNION"
        for c in list(pb.constraints): pb.constraints.remove(c)
        if pb.name[2]=="T":
            m=(pb.bone.head_local+pb.bone.tail_local)/2; w={k:float(np.asarray(v).reshape(-1)[0]) for k,v in W_skirt([tuple(m)]).items()}
            c=pb.constraints.new("ARMATURE")
            for n,x in w.items():
                if x>.01: t=c.targets.new(); t.target=rig; t.subtarget=M+n; t.weight=x
        else:
            c=pb.constraints.new("COPY_TRANSFORMS"); c.target=rig; c.subtarget="SWT"+pb.name[3:]
            d=c.driver_add("influence").driver; v=d.variables.new(); v.name="s"; v.targets[0].id=rig; v.targets[0].data_path='["swing"]'; d.expression="1-s"
    s3=lambda x:x*x*(3-2*x)
    for o in [o for o in bpy.data.objects if o.get("label") in SW_LABELS]:
        names=[g.name for g in o.vertex_groups]; leg={i for i,n in enumerate(names) if n.endswith(("UpLeg",":LeftLeg",":RightLeg"))}; hip={i for i,n in enumerate(names) if n.endswith(":Hips")}; old={i for i,n in enumerate(names) if n.startswith("SWG_")}
        if old or not leg: print("skip",o["label"]); continue
        vg={}
        def G_(n):
            if n not in vg: vg[n]=o.vertex_groups.get(n) or o.vertex_groups.new(name=n)
            return vg[n]
        hg=G_(M+"Hips"); cnt=0; todo=[]
        for v in o.data.vertices:
            x,y,z=v.co; gs={g.group:g.weight for g in v.groups}; t=sum(w for g,w in gs.items() if g in leg or g in hip); tot=sum(gs.values())
            if z>=.985 or t<=0: 
                if any(g in leg for g in gs): todo.append((v.index,t,0.,[]))
                continue
            t=max(t,tot-sum(w for g,w in gs.items() if "Arm" in names[g] or "Hand" in names[g])); k=s3(min(1.,(.985-z)/.080)); a=atan2(x/.150,-(y-.010)/.120)/(2*pi)*SW_N; c0=floor(a); fa=a-c0; l=0
            while l<L-1 and z<SW_Z[l+1]: l+=1
            lv={l:1.}                                                    # blend across the joint above and below
            for j,o_ in((l,l-1),(l+1,l+1)):
                if 0<o_+(j==l) and 0<=o_<L:
                    h=.42*min(SW_Z[l]-SW_Z[l+1],SW_Z[o_]-SW_Z[o_+1]); d=abs(z-SW_Z[j])
                    if d<h: q=.5*s3(1-d/h); lv[o_]=q; lv[l]-=q
            todo.append((v.index,t,k,[(f"SWG_{int((c0+i)%SW_N)*360//SW_N:03d}_{m+1}",fw*lw*k*t) for i,fw in((0,1-fa),(1,fa)) for m,lw in lv.items() if fw*lw>.002])); cnt+=1
        for i,t,k,ws in todo:
            for g in o.data.vertices[i].groups:
                if g.group in leg or (k>0 and "Spine" in names[g.group]): g.weight=0.
            hg.add([i],t*(1-k),"REPLACE")
            for n,w in ws: G_(n).add([i],w,"REPLACE")
        for i in sorted(leg,reverse=True): o.vertex_groups.remove(o.vertex_groups[names[i]])
        print("swing weights",o["label"],cnt)
    for o in [o for o in bpy.data.objects if o.get("label") in SW_LABELS]:                # a fold may push the lining through the cloth: do not draw it from outside
        for m in o.data.materials:
            if m and "PVC" not in m.name: m.use_backface_culling=True; m.use_backface_culling_shadow=True
    rig.select_set(False)
    for o in sel: o.select_set(True)
    vl.objects.active=act; vl.update()

def ss(x,a=0.,b=1.):
    t=np.clip((np.asarray(x,float)-a)/(b-a),0,1); return t*t*(3-2*t)
def zramp(z,keys):
    d={}
    for i,(a,n) in enumerate(keys):
        w=np.ones_like(z)
        if i: w=np.clip((z-keys[i-1][0])/(a-keys[i-1][0]),0,1)
        if i+1<len(keys): w=w*(1-np.clip((z-a)/(keys[i+1][0]-a),0,1))
        d[n]=w
    return d
KZ=[(.985,"Hips"),(1.055,"Spine"),(1.130,"Spine1"),(1.185,"Spine2")]
def W_top(P,skirt=0.,part=.09,shin=0.):
    x,y,z=np.asarray(P,float).reshape(-1,3).T; ax=np.abs(x); d=zramp(z,KZ)
    wa=ss(ax,.135,.235)*ss(z,1.22,1.32); sh=ss(ax,.05,.15)*.55*ss(z,1.30,1.40)*(1-wa); fo=ss(ax,.445,.525); r=1-wa-sh; d={k:v*r for k,v in d.items()}
    for n,m in(("Left",x>=0),("Right",x<0)): d[n+"Shoulder"]=sh*m; d[n+"Arm"]=wa*(1-fo)*m; d[n+"ForeArm"]=wa*fo*m
    if skirt:
        k=skirt*ss(-z,-.965,-.815)*(1-wa); wd=.10-(.10-part)*ss(-y,0,.05); s_=ss(x/wd,-1,1)     # part = how far the front halves move together
        lo=shin*ss(-z,-.52,-.26)*ss(y,-.03,.07)                                                # the back hem gives way to a bending knee
        d={a:b*(1-k) for a,b in d.items()}
        for n,m in(("Left",s_),("Right",1-s_)): d[n+"UpLeg"]=k*m*(1-lo); d[n+"Leg"]=k*m*lo
    return d
W_skirt=lambda P:W_top(P,.97,.085,.75)

def trim_gown():
    """cut off the scraps of the closed bottom that were left inside the hem"""
    import bmesh
    o=next((o for o in bpy.data.objects if o.get("label")=="Evening gown"),None)
    if not o or min(v.co.z for v in o.data.vertices)>.085: return
    bm=bmesh.new(); bm.from_mesh(o.data); n=len(bm.verts); bmesh.ops.bisect_plane(bm,geom=bm.verts[:]+bm.edges[:]+bm.faces[:],dist=1e-5,plane_co=(0,0,.090),plane_no=(0,0,1),clear_inner=True)
    seen=set(); drop=[]; crumbs=[]                                                       # loose crumbs
    for v in bm.verts:
        if v in seen: continue
        st=[v]; seen.add(v); isl=[]
        while st:
            a=st.pop(); isl.append(a)
            for e in a.link_edges:
                b=e.other_vert(a)
                if b not in seen: seen.add(b); st.append(b)
        if max(x.co.z for x in isl)<.14 or len(isl)<40: drop+=isl; crumbs.append(len(isl))
    bmesh.ops.delete(bm,geom=drop,context="VERTS"); print("swing weights: gown trimmed",crumbs[:30],n,"->",len(bm.verts)); bm.to_mesh(o.data); bm.free(); o.data.update()
