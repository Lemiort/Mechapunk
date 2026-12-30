
# drapes garments with Blender's cloth simulation on the three body builds; writes how far every vertex moves in the T-pose
import bpy,sys,pickle,time,json,traceback
import numpy as np
from mathutils import Vector,Matrix,Quaternion
from mathutils.bvhtree import BVHTree
from math import radians
A=sys.argv[sys.argv.index("--")+1:]; W0=A[0]; JOBS=[j.split("@") for j in A[1].split(";")]; TUNE=json.loads(A[2]) if len(A)>2 else {}
GD=pickle.load(open(W0+"/garm.pkl","rb")); sc=bpy.data.scenes["Robot"]; bpy.context.window.scene=sc; rig=bpy.data.objects["MP_Rig"]; vl=bpy.context.view_layer
SLOTS=("torso","shoulders","arms","hips","legs"); BN=lambda n:"mixamorig:"+n
# mass, tension, bending, ease (extra cloth, + = roomier), pins
PRE=dict(silk=dict(mass=.15,ten=15,bend=.08),cotton=dict(mass=.25,ten=20,bend=.35),knit=dict(mass=.35,ten=15,bend=.9),wool=dict(mass=.45,ten=35,bend=2.),stiff=dict(mass=.4,ten=45,bend=5.),vinyl=dict(mass=.3,ten=30,bend=1.2))
CFG={"Detective shirt":("cotton",.032,"collar cuffs waist"),"Detective waistcoat":("wool",.01,"collar"),"Detective trousers":("wool",.035,"waist"),"Detective trench coat":("stiff",.004,"collar cuffs chest hold=.12"),"Street hoodie":("knit",.06,"collar cuffs hem"),"Street joggers":("knit",.055,"waist ankles"),
"Monk wrap":("cotton",.03,"collar waist"),"Monk cowl":("wool",.05,"collar"),"Monk skirt":("wool",.0,"waist hold=.14"),"Halter crop top":("knit",-.01,"collar"),"Pleated mini skirt":("cotton",0.,"waist hold=.22"),"Neon qipao":("silk",.004,"collar"),"Evening gown":("cotton",.0,"bodice hold=.22"),
"Neon bomber jacket":("vinyl",.05,"collar cuffs hem"),"Clear raincoat":("vinyl",.010,"collar cuffs hold=.10"),"Techwear trousers":("cotton",.05,"waist ankles"),"Diva pleated skirt":("cotton",0.,"waist hold=.22"),"Diva petal overskirt":("stiff",0.,"waist hold=.22"),"Diva bodice":("stiff",-.012,"collar belt hold=.30")}
SELFC=("Detective trench coat","Clear raincoat","Monk cowl","Neon bomber jacket")
ss=lambda x,a,b:(lambda t:t*t*(3-2*t))(np.clip((x-a)/(b-a),0,1))
def vnorm(P,F):
    n=np.zeros_like(P)
    for m in(3,4,5,6):
        f=np.array([x for x in F if len(x)==m])
        if not len(f): continue
        c=np.cross(P[f[:,m-2]]-P[f[:,0]],P[f[:,m-1]]-P[f[:,1 if m>=4 else 0]])
        for i in range(m): np.add.at(n,f[:,i],c)
    return n/np.maximum(np.linalg.norm(n,axis=1),1e-12)[:,None]
def pose(deg):
    for b in rig.pose.bones: b.matrix_basis.identity()
    for s in("Left","Right"):
        b=rig.pose.bones[BN(s+"Arm")]; b.rotation_mode="QUATERNION"; b.rotation_quaternion=Quaternion((0,0,1),radians(deg))
    vl.update()
def skin(W,n):
    M=np.zeros((n,4,4)); T=np.zeros(n)
    for k,w in W.items():
        b=rig.pose.bones[BN(k)]; m=np.array(b.matrix@b.bone.matrix_local.inverted()); M+=w[:,None,None]*m; T+=w
    bad=T<1e-6; M[~bad]/=T[~bad,None,None]; M[bad]=np.eye(4); return M
def mesh_obj(n,P,F):
    m=bpy.data.meshes.new(n); m.from_pydata([tuple(p) for p in P],[],F); m.update(); o=bpy.data.objects.new(n,m); sc.collection.objects.link(o); return o
def collider():
    dg=bpy.context.evaluated_depsgraph_get(); V_=[];F_=[]
    for o in sc.objects:
        if o.type!="MESH" or not o.name.startswith("MP_") or "label" in o or o.get("zone")=="hair" or any(x in o.name for x in("Skull","Cranium","Face_","Jaw_","Ears","Palm","Finger","Thumb","Index","Middle","Ring","Pinky","HandB","Studio","Floor")) or ("part_slot" in o and rig[o["part_slot"]]!=o["part_index"]): continue
        h=o.hide_viewport; e=o.evaluated_get(dg); m=e.to_mesh(); b=len(V_); V_+=[tuple(o.matrix_world@v.co) for v in m.vertices]; F_+=[tuple(b+i for i in p.vertices) for p in m.polygons]; e.to_mesh_clear()
    o=mesh_obj("COL",V_,F_); r=o.modifiers.new("r","REMESH"); r.mode="VOXEL"; r.voxel_size=.0075; s=o.modifiers.new("s","SMOOTH"); s.factor=.5; s.iterations=3; vl.update()
    m=bpy.data.meshes.new_from_object(o.evaluated_get(bpy.context.evaluated_depsgraph_get())); o.modifiers.clear(); o.data=m; c=o.modifiers.new("c","COLLISION"); o.collision.thickness_outer=.001; o.collision.thickness_inner=.02; o.collision.cloth_friction=8.; o.collision.damping=.8; return o
RIGID=("Detective trench coat",)
c_hem={"Street hoodie":.12}
OVER={"Detective waistcoat":["Detective shirt"],"Street hoodie":["Street joggers"],"Monk cowl":["Monk wrap"],"Detective trench coat":["Detective shirt","Detective waistcoat"],"Neon bomber jacket":["Netrunner bodysuit"]}
def under_col(lab,b):
    """the garment that is worn below, already draped, as a second thing to rest on"""
    g=GD[lab]; e,N,F=g["sheets"][0]; o0=sum(len(v) for v in g["V"][:e]); fn=W0+"/drape/"+lab.replace(" ","_")+"_"+b+".npy"; d=np.load(fn)[o0:o0+N] if __import__("os").path.exists(fn) else 0.; P=g["V"][e][:N]+sum((x[:N] for k,x in g["K"][e].items() if k[1]==b),np.zeros((N,3)))+d; M=skin({k:w[:N] for k,w in g["W"][e].items()},N)
    o=mesh_obj("COL2",np.einsum("nij,nj->ni",M[:,:3,:3],P)+M[:,:3,3],F); o.modifiers.new("c","COLLISION"); o.collision.thickness_outer=.0015; o.collision.thickness_inner=.012; o.collision.cloth_friction=5.; return o
def bind(P,F,Q):
    """each point of Q on the sheet P,F: nearest corner weights, so it can follow the sheet"""
    T=BVHTree.FromPolygons([tuple(p) for p in P],F); I=np.zeros((len(Q),4),int); B=np.zeros((len(Q),4))
    for i,q in enumerate(Q):
        h,_,fi,_=T.find_nearest(Vector(q)); f=sorted(F[fi],key=lambda j:np.linalg.norm(P[j]-np.array(h)))[:4]; w=np.array([1/(np.linalg.norm(P[j]-np.array(h))+1e-5) for j in f]); w/=w.sum(); f+=[f[0]]*(4-len(f)); I[i]=f; B[i,:len(w)]=w[:4]
    return I,B
def rotmin(a,b):
    v=np.cross(a,b); c=(a*b).sum(1); K=np.zeros((len(a),3,3)); K[:,0,1]=-v[:,2];K[:,0,2]=v[:,1];K[:,1,0]=v[:,2];K[:,1,2]=-v[:,0];K[:,2,0]=-v[:,1];K[:,2,1]=v[:,0]; return np.eye(3)+K+(K@K)/np.maximum(1+c,.2)[:,None,None]
def pins(P,mode,lab):
    """P: sheet in the T-pose. how firmly each point is held"""
    w=np.zeros(len(P)); z=P[:,2]; ax=np.abs(P[:,0]); trunk=ax<.16; zt=z[trunk].max(); zb=z[trunk].min(); m=mode.split()
    if "waist" in m and "collar" not in m: w=np.maximum(w,ss(z,z.max()-.045,z.max()-.022))
    elif "waist" in m: w=np.maximum(w,ss(-z,-zb-.030,-zb-.010)*trunk)
    if "collar" in m: w=np.maximum(w,ss(z,zt-.030,zt-.012)*(np.hypot(P[:,0],P[:,1]-.016)<.18))
    if "hem" in m: w=np.maximum(w,ss(-z,-zb-.045,-zb-.020)*trunk*c_hem.get(lab,.9))
    if "cuffs" in m and ax.max()>.3: w=np.maximum(w,ss(ax,ax.max()-.050,ax.max()-.025))
    if "ankles" in m: w=np.maximum(w,ss(-z,-z.min()-.045,-z.min()-.020))
    h=[float(x[5:]) for x in m if x.startswith("hold=")]
    if h: w=np.maximum(w,h[0]*ss(-z,-z.max()+.03,-z.max()+.12)*(1-.45*ss(-z,-z.max()+.2,-z.min())))
    if "chest" in m: w=np.maximum(w,.42*ss(z,1.20,1.30)*(ax<.21))
    if "belt" in m: w=np.maximum(w,ss(-z,-1.085,-1.045))
    if "bodice" in m: w=np.maximum(w,ss(z,.99,1.05))
    return w
def main_parts(idx,F):
    """leave out loose scraps: they follow the sheet instead of falling"""
    n=len(idx); p=list(range(n))
    def r(i):
        while p[i]!=i: p[i]=p[p[i]]; i=p[i]
        return i
    for f in F:
        a=r(f[0])
        for j in f[1:]: p[r(j)]=a
    R=np.array([r(i) for i in range(n)]); u,c=np.unique(R,return_counts=True); ok=np.isin(R,u[c>=max(400,.06*n)]); used=np.zeros(n,bool); used[[i for f in F for i in f]]=True; ok&=used; nw=np.cumsum(ok)-1
    return idx[ok],[tuple(int(nw[i]) for i in f) for f in F if ok[f[0]]]
def drape(lab,b,frames=60,keep=False):
    g=GD[lab]; pre,ease,pm=CFG[lab]; c=dict(PRE[pre]); c.update(TUNE.get(lab,{})); ease=c.pop("ease",ease); pm=c.pop("pins",pm)
    P0=np.vstack([v+sum((x for k,x in K.items() if k[1]==b),np.zeros_like(v)) for v,K in zip(g["V"],g["K"])]); off=np.cumsum([0]+[len(v) for v in g["V"]]); Mv=np.concatenate([skin(W,len(v)) for v,W in zip(g["V"],g["W"])])
    X0=np.einsum("nij,nj->ni",Mv[:,:3,:3],P0)+Mv[:,:3,3]; idx=[];F=[]; n=0
    for e,N,f in g["sheets"]:
        if N<900: continue
        idx+=list(range(off[e],off[e]+N)); F+=[tuple(i+n for i in q) for q in f]; n+=N
    idx,F=main_parts(np.array(idx),F); X=X0[idx]; o=mesh_obj("CL",X,F); vg=o.vertex_groups.new(name="pin"); pw=pins(P0[idx],pm,lab)
    for u in np.unique(np.round(pw,2)):
        if u>0: vg.add([int(i) for i in np.where(np.round(pw,2)==u)[0]],float(u),"REPLACE")
    m=o.modifiers.new("cloth","CLOTH"); s=m.settings; s.quality=c.get("q",7); s.mass=c["mass"]; s.air_damping=c.get("air",3.); s.tension_stiffness=s.compression_stiffness=c["ten"]; s.shear_stiffness=c["ten"]*.4; s.bending_model="ANGULAR"; s.bending_stiffness=c["bend"]; s.tension_damping=s.compression_damping=s.shear_damping=8; s.bending_damping=.8
    s.vertex_group_mass="pin"; s.pin_stiffness=2.; s.shrink_min=-ease; s.time_scale=1.
    q=m.collision_settings; q.collision_quality=c.get("cq",2); q.distance_min=g["th"]+.0022; q.friction=8; q.use_self_collision=c.get("selfc",lab in SELFC); q.self_distance_min=.0035; q.self_friction=4
    m.point_cache.frame_start=1; m.point_cache.frame_end=frames; sc.frame_start,sc.frame_end=1,frames; vl.update()
    for f in range(1,frames+1): sc.frame_set(f)
    e=o.evaluated_get(bpy.context.evaluated_depsgraph_get()); mm=e.to_mesh(); Y=np.empty(len(mm.vertices)*3); mm.vertices.foreach_get("co",Y); Y=Y.reshape(-1,3); e.to_mesh_clear()
    if not np.isfinite(Y).all() or np.abs(Y-X).max()>.6: print("## BLOWUP",lab,b,float(np.nanmax(np.abs(Y-X))))
    # light polish: removes single-vertex noise, keeps folds
    ad=np.array([(a,b_) for f in F for a,b_ in zip(f,f[1:]+f[:1])]); D=Y-X
    for _ in range(2):
        a=np.zeros_like(D); k=np.zeros(len(D)); np.add.at(a,ad[:,0],D[ad[:,1]]); np.add.at(k,ad[:,0],1); D=.6*D+.4*a/np.maximum(k,1)[:,None]
    Y=X+D; I,B=bind(X,F,X0); n0,n1=vnorm(X,F),vnorm(Y,F); mix=lambda Z:(Z[I]*B[...,None]).sum(1); nr=lambda v:v/np.maximum(np.linalg.norm(v,axis=1),1e-9)[:,None]
    base,base1=mix(X),mix(Y); R=rotmin(nr(mix(n0)),nr(mix(n1))); X1=base1+np.einsum("nij,nj->ni",R,X0-base); X1[idx]=Y
    if lab in RIGID:      # hard plates and pockets keep their shape and only move and turn with the cloth under them
        n=len(X0); p=np.arange(n); E=np.array([(a,b_) for f in g["F"] for a,b_ in zip(f,f[1:]+f[:1])])
        while True:
            q0=p.copy(); m_=np.minimum(p[E[:,0]],p[E[:,1]]); np.minimum.at(p,E[:,0],m_); np.minimum.at(p,E[:,1],m_)
            if (p==q0).all(): break
        inS=np.zeros(n,bool)
        for e_,N,_ in g["sheets"]:
            if N>900: inS[off[e_]:off[e_]+2*N]=True
        nm_=nr(mix(n1)); k_=0; big=[]
        for c_ in np.unique(p[~inS]):
            i=np.where((p==c_)&~inS)[0]; a=X0[i]; 
            if len(i)<8 or np.ptp(a,axis=0).max()>.20: continue
            big.append(i)
        # pieces that touch belong together (pocket, its rim, its studs)
        big.sort(key=lambda i:-np.ptp(X0[i],axis=0).max()); done=[]
        for i in big:
            c0=X0[i].mean(0); h=next((G_ for G_ in done if ((c0>G_[1]-.004)&(c0<G_[2]+.004)).all()),None)
            if h is None: done.append([[i],X0[i].min(0),X0[i].max(0)])
            else: h[0].append(i)
        for L_,_,_ in done:
            i=np.concatenate(L_); a,b_=X0[i],X1[i]; ca,cb=a.mean(0),b_.mean(0); U,_s,Vt=np.linalg.svd((a-ca).T@(b_-cb)); s_=np.sign(np.linalg.det(Vt.T@U.T)); R_=Vt.T@np.diag([1,1,s_])@U.T; mn=nr(nm_[i].mean(0)[None])[0]; X1[i]=(a-ca)@R_.T+cb+mn*.0035; k_+=1
        print("## rigid pieces",k_)
    d=np.einsum("nij,nj->ni",np.linalg.inv(Mv[:,:3,:3]),X1-X0); bpy.data.objects.remove(o); return d,float(np.linalg.norm(D,axis=1).mean()),float(np.linalg.norm(D,axis=1).max())
if __name__=="__main__":
    rig.animation_data and setattr(rig.animation_data,"action",None)
    for lab,bs in JOBS:
        for b in bs:
            t=time.time()
            try:
                for k in SLOTS: rig[k]=({"torso":3,"hips":3}.get(k,4) if b=="F" else "ABC".index(b))
                rig.update_tag(); sc.frame_set(1); pose(46); c=[collider()]+[under_col(l,b) for l in OVER.get(lab,())]; d,a,mx=drape(lab,b); [bpy.data.objects.remove(x) for x in c]
                np.save(W0+"/drape/"+lab.replace(" ","_")+"_"+b+".npy",d.astype(np.float32)); print("##",lab,b,"mean mm",round(a*1000,1),"max",round(mx*1000),"sec",round(time.time()-t,1))
            except Exception: print("## FAIL",lab,b,traceback.format_exc()[-1200:].replace("\n","\n## "))
