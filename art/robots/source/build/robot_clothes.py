
# Clothing system. Runs after robot_body.py in the same namespace.
import numpy as np
from mathutils.bvhtree import BVHTree
from mathutils import noise as MN
ss=lambda x,a,b:(lambda t:t*t*(3-2*t))(np.clip((np.asarray(x,float)-a)/(b-a),0,1))
for o in [o for o in bpy.data.objects if o.name.startswith(PFX+"Wear_")]: bpy.data.objects.remove(o)
for c in [c for c in bpy.data.collections if c.name.startswith((PFX+"Wear",PFX+"Clothes"))]: bpy.data.collections.remove(c)
for m in [m for m in bpy.data.meshes if m.name.startswith(PFX+"Wear_") and not m.users]: bpy.data.meshes.remove(m)
# ---------- body envelopes ----------
byname={o.name[len(PFX):]:o for o in OB}
def samples(objs):
    out=[np.zeros((0,3))]
    for o in objs:
        me=o.data; co=np.empty(len(me.vertices)*3); me.vertices.foreach_get("co",co); co=co.reshape(-1,3)+np.array(o.location)
        e=np.empty(len(me.edges)*2,int); me.edges.foreach_get("vertices",e); e=e.reshape(-1,2); out+=[co[e[:,0]]*(1-t)+co[e[:,1]]*t for t in(0,.25,.5,.75)]
    return np.concatenate(out)
pre=lambda *n:[o for k,o in byname.items() if k.startswith(n)]
inc=lambda slot,k:list(BODY[slot][k].objects)
left=lambda L:[o for o in L if o.name.endswith(".L")]
NT_=96; TH_=np.arange(NT_)*2*pi/NT_-pi; DR=np.stack([np.sin(TH_),-np.cos(TH_)],1); CC=np.cos(TH_[:,None]-TH_[None,:]); CC=np.where(CC>.09,CC,np.nan)
def support(P,rows,t,a,b,dt=.0065):
    """largest extent per row and direction; a,b = in-plane coordinates"""
    H=np.full((len(rows),NT_),-1.)
    for i,r in enumerate(rows):
        m=np.abs(t-r)<dt
        if m.any(): H[i]=(np.stack([a[m],b[m]],1)@DR.T).max(0)
    return H
def radial(H):
    """taut-cloth radius (convex hull) from the extents, gaps filled, smoothed"""
    ok=(H>0).all(1); R=np.full(H.shape,np.nan)
    for i in np.where(ok)[0]: R[i]=np.nanmin(H[i][None,:]/CC,1)
    ix=np.arange(len(H)); gi=np.where(ok)[0]
    for j in range(NT_): R[:,j]=np.interp(ix,gi,R[gi,j])
    for _ in range(2): R=np.maximum(R,np.maximum(np.vstack([R[1:],R[-1:]]),np.vstack([R[:1],R[:-1]])))
    R=np.maximum(R,np.maximum(np.roll(R,1,1),np.roll(R,-1,1)))
    for ax_,sg in((0,1.8),(1,1.6)):
        k=np.exp(-.5*(np.arange(-6,7)/sg)**2); k/=k.sum()
        R=np.apply_along_axis(lambda v:np.convolve(np.pad(v,6,mode='wrap' if ax_ else 'edge'),k,'valid'),ax_,R)
    return R
ZR=np.arange(.06,1.4551,.01); XR=np.arange(.10,.7551,.01); CT=(0.,.01); CA=(.014,1.395); CLG=(.098,.004)
_tr=lambda P:support(P,ZR,P[:,2],P[:,0]-CT[0],P[:,1]-CT[1])
_ar=lambda P:support(P,XR,P[:,0],-(P[:,1]-CA[0]),-(P[:,2]-CA[1]))     # angle 0 = up, + = front
_lg=lambda P:support(P,ZR,P[:,2],P[:,0]-CLG[0],P[:,1]-CLG[1])
HT=dict(base=_tr(samples(pre("ChestCore","Clavicle","WaistCore","PelvisCore"))),leg=_tr(samples(pre("ThighCore","ShinCore","HipDisc"))))
for k in "ABCF":
    HT["T"+k]=_tr(samples(inc("Torso",k))); HT["H"+k]=_tr(samples(inc("Hips",k))); HT["L"+k]=_tr(samples(inc("Leg",k)))
HA=dict(base=_ar(samples(left(pre("UpperArmCore","ForearmCore","Wrist"))))); HL=dict(base=_lg(samples(left(pre("ThighCore","ShinCore","HipDisc")))))
for k in "ABCF": HA["S"+k]=_ar(samples(left(inc("Shoulder",k)))); HA["R"+k]=_ar(samples(left(inc("Arm",k)))); HL["L"+k]=_lg(samples(left(inc("Leg",k))))
from functools import lru_cache
@lru_cache(None)
def ET(t,h,l,legs): return radial(np.maximum.reduce([HT["base"],HT["T"+t],HT["H"+h]]+([HT["leg"],HT["L"+l]] if legs else [])))
@lru_cache(None)
def EA(s,r): return radial(np.maximum.reduce([HA["base"],HA["S"+s],HA["R"+r]]))
@lru_cache(None)
def EL(l): return radial(np.maximum(HL["base"],HL["L"+l]))
def samp(G_,rows,th,t):
    a=(np.asarray(th)+pi)/(2*pi)*NT_; j=np.floor(a).astype(int); f=a-j; b=np.clip((np.asarray(t)-rows[0])/(rows[1]-rows[0]),0,len(rows)-1.001); i=b.astype(int); g_=b-i
    A=G_[i,j%NT_]*(1-f)+G_[i,(j+1)%NT_]*f; B_=G_[i+1,j%NT_]*(1-f)+G_[i+1,(j+1)%NT_]*f; return A*(1-g_)+B_*g_
SLOTK=dict(torso="Torso",shoulders="Shoulder",arms="Arm",hips="Hips",legs="Leg")
class Fit:
    """garment fit: clearance + style on top of the measured body, for any body build"""
    def __init__(s,kind,trunk=None,arm=None,leg=None,legs=True): s.kind,s.t,s.a,s.l,s.legs=kind,trunk,arm,leg,legs
    def T(s,b="AAAAA"): return s.t(ET(b[0],b[3],b[4],s.legs).copy())
    def A(s,b="AAAAA"): return s.a(EA(b[1],b[2]).copy())
    def L(s,b="AAAAA"): return s.l(EL(b[4]).copy())
    def D(s,P):
        """displacement of any point for each body build"""
        out={}; P=np.asarray(P,float).reshape(-1,3); x,y,z=P.T; ax=np.abs(x); sg=np.where(x<0,-1.,1.)
        wa=ss(ax,.135,.205)*ss(z,1.24,1.31) if s.a else np.zeros(len(P)); wl=ss(-z,-.93,-.86) if s.l else np.zeros(len(P)); wt=(1-wa)*(1-wl)
        if s.t: tx,ty=x-CT[0],y-CT[1]; th=np.arctan2(tx,-ty); rt=np.hypot(tx,ty)+1e-9; fade=1-ss(z,1.455,1.50)
        if s.a: ay,az_=-(y-CA[0]),z-CA[1]; ph=np.arctan2(ay,az_); ra=np.hypot(ay,az_)+1e-9
        if s.l: lx,ly=ax-CLG[0],y-CLG[1]; tl=np.arctan2(lx,-ly); rl=np.hypot(lx,ly)+1e-9
        for i,slot in enumerate(SLOTK):
            for k in "BCF":
                b="A"*i+k+"A"*(4-i); d=np.zeros_like(P)
                if s.t and slot in("torso","hips","legs"):
                    q=samp(s.T(b)-s.T(),ZR,th,z)*wt*fade; d[:,0]+=q*tx/rt; d[:,1]+=q*ty/rt
                if s.a and slot in("shoulders","arms"):
                    q=samp(s.A(b)-s.A(),XR,ph,ax)*(ss(ax,.095,.150)*ss(z,1.24,1.31) if slot=="shoulders" else wa); d[:,1]-=q*ay/ra; d[:,2]+=q*az_/ra
                if s.l and slot=="legs":
                    q=samp(s.L(b)-s.L(),ZR,tl,z)*wl; dx=q*lx/rl; dx=np.where(ax+dx<.0015,np.minimum(.0015-ax,0),dx); d[:,0]+=dx*sg; d[:,1]+=q*ly/rl
                if np.abs(d).max()>2e-4: out[(slot,k)]=d
        return out
NOFIT=Fit("none")
# ---------- weights ----------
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
def W_pants(P):
    x,y,z=np.asarray(P,float).reshape(-1,3).T; d=zramp(z,KZ); wl=ss(-z,-.945,-.850); s_=ss(x,-.022,.022); kn=ss(-z,-.548,-.472); d={k:v*(1-wl) for k,v in d.items()}
    for n,m in(("Left",s_),("Right",1-s_)): d[n+"UpLeg"]=wl*(1-kn)*m; d[n+"Leg"]=wl*kn*m
    return d
def W_foot(P):
    x,y,z=np.asarray(P,float).reshape(-1,3).T; t=ss(-y,.060,.100)*(z<.07); l=.6*ss(z,.095,.135); d={}
    for n,m in(("Left",x>=0),("Right",x<0)): d[n+"ToeBase"]=t*m; d[n+"Leg"]=l*(1-t)*m; d[n+"Foot"]=(1-t)*(1-l)*m
    return d
def one(wf): return lambda p:{k:float(v[0]) for k,v in wf([tuple(p)]).items() if v[0]>1e-3}
# ---------- cloth ----------
def remesh(blobs,vox,it=8):
    me=bpy.data.meshes.new("tmp"); V_=[];F_=[]
    for v,f in blobs: b=len(V_); V_+=[tuple(p) for p in v]; F_+=[tuple(b+i for i in q) for q in f]
    me.from_pydata(V_,[],F_); bm=bmesh.new(); bm.from_mesh(me); bmesh.ops.recalc_face_normals(bm,faces=bm.faces); bm.to_mesh(me); bm.free()
    o=bpy.data.objects.new("tmp",me); sc.collection.objects.link(o); m=o.modifiers.new("r","REMESH"); m.mode='VOXEL'; m.voxel_size=vox; m.adaptivity=0; bpy.context.view_layer.update()
    r=bpy.data.meshes.new_from_object(o.evaluated_get(bpy.context.evaluated_depsgraph_get())); P=np.empty(len(r.vertices)*3); r.vertices.foreach_get("co",P); P=P.reshape(-1,3); F=[tuple(p.vertices) for p in r.polygons]; E=np.empty(len(r.edges)*2,int); r.edges.foreach_get("vertices",E); E=E.reshape(-1,2)
    bpy.data.objects.remove(o); bpy.data.meshes.remove(me); bpy.data.meshes.remove(r); return relax(P,E,it),F
def relax(P,E,it,lam=.5,mask=None):
    n=np.bincount(E.ravel(),minlength=len(P))[:,None].clip(1)
    for _ in range(it):
        S_=np.zeros_like(P); np.add.at(S_,E[:,0],P[E[:,1]]); np.add.at(S_,E[:,1],P[E[:,0]]); d=lam*(S_/n-P); P=P+(d if mask is None else d*mask[:,None])
    return P
def vnorm(P,F):
    N=np.zeros_like(P)
    for k in {len(f) for f in F}:
        q=np.array([f for f in F if len(f)==k]); c=np.zeros((len(q),3))
        for i in range(1,k-1): c+=np.cross(P[q[:,i]]-P[q[:,0]],P[q[:,i+1]]-P[q[:,0]])
        for i in range(k): np.add.at(N,q[:,i],c)
    return N/(np.linalg.norm(N,axis=1,keepdims=True)+1e-12)
def cut(P,F,fn):
    """remove the part where fn>0, with a clean edge along fn=0"""
    bm=bmesh.new(); vs=[bm.verts.new(p) for p in P]
    for f in F: bm.faces.new([vs[i] for i in f])
    s=dict(zip(vs,(float(a) for a in fn(np.asarray(P))))); bm.edges.index_update(); done=set()
    for e in bm.edges:
        a,b=e.verts
        for u,w in((a,b),(b,a)):
            if s[u]*s[w]<0:
                t=s[u]/(s[u]-s[w])
                if t<.25 and u not in done: u.co=u.co.lerp(w.co,t); s[u]=0.; done.add(u)
    for e in [e for e in bm.edges if s[e.verts[0]]*s[e.verts[1]]<0]:
        a,b=e.verts; t=s[a]/(s[a]-s[b]); _,nv=bmesh.utils.edge_split(e,a,t); s[nv]=0.
    for f in list(bm.faces):
        z=[v for v in f.verts if s[v]==0.]
        if len(z)==2 and not any(z[1] in e.verts for e in z[0].link_edges if f in e.link_faces) and min(s[v] for v in f.verts)<0<max(s[v] for v in f.verts): bmesh.utils.face_split(f,z[0],z[1])
    bmesh.ops.delete(bm,geom=[f for f in bm.faces if sum(s[v] for v in f.verts)>0],context='FACES')
    bmesh.ops.delete(bm,geom=[v for v in bm.verts if not v.link_faces],context='VERTS'); bm.verts.index_update()
    P2=np.array([tuple(v.co) for v in bm.verts]); F2=[tuple(v.index for v in f.verts) for f in bm.faces]; bm.free(); return P2,F2
def noise3(P,fx,fy,fz,seed=0.): return np.array([MN.noise(V((p[0]*fx+seed,p[1]*fy-seed,p[2]*fz+seed*.5))) for p in P])
class CS:
    """cloth surface as a drawing plane for panels: (angle in degrees, height or arm length)"""
    def __init__(s,P,F,kind,R=.12): s.P,s.F,s.N,s.k,s.R=P,F,vnorm(P,F),kind,R; s.b=BVHTree.FromPolygons([tuple(p) for p in P],F)
    def uv(s,p): return (radians(p[0])*s.R,p[1])
    def at(s,u,v,off,disp=None):
        th=u/s.R; a,b=sin(th),cos(th)
        if s.k=="trunk": d=V((a,-b,0)); c=V((CT[0],CT[1],v)); L=.5
        elif s.k=="arm": d=V((0,-a,b)); c=V((v,CA[0],CA[1])); L=.2
        else: d=V((a,-b,0)); c=V((CLG[0],CLG[1],v)); L=min(.2,(CLG[0]-.0005)/-a) if a<0 else .2
        h,n,i,_=s.b.ray_cast(c+d*L,-d)
        if h is None or (h-c).dot(d)<0: h,n,i,_=s.b.find_nearest(c+d*.12)
        f=s.F[i]; w=[1/((V(s.P[j])-h).length+1e-5) for j in f]; m=sum((V(s.N[j])*k for j,k in zip(f,w)),V((0,0,0))).normalized()
        return h+m*(off+(disp(degrees(th),v) if disp else 0))
class Garment:
    def __init__(g_,name): g_.D0=None; g_.hood=g_.collar=False; g_.th=.003; g_.name=name; g_.V=[];g_.F=[];g_.M=[];g_.UV=[];g_.W=[];g_.K=[]; g_.n=0
    def raw(g_,P,F,M,UV_,W_,K_):
        g_.F+=[tuple(g_.n+i for i in f) for f in F]; g_.M+=M; g_.UV+=UV_; g_.V.append(P); g_.W.append(W_); g_.K.append(K_); g_.n+=len(P)
    def cloth(g_,P,F,fit,wf,mat,lining=None,th=.0026,hem=True,closed=False,uvf=None):
        if not hasattr(g_,"S0"): g_.S0=(P.copy(),list(F),fit); g_.th=th     # outer surface, for layering
        if closed:
            n=vnorm(P,F); uv=[]
            for f in F: c=np.abs(sum(n[i] for i in f)); u,v=((1,2),(0,2),(0,1))[int(np.argmax(c))]; uv.append([(P[i][u],P[i][v]) for i in f])
            g_.raw(P,list(F),[mat]*len(F),uv,wf(P),fit.D(P)); return
        N0=len(P); bd={}
        for f in F:
            for a,b in zip(f,f[1:]+f[:1]): bd[(a,b)]=1
        rim=[(a,b) for a,b in bd if (b,a) not in bd]; adj=[[] for _ in range(N0)]
        for a,b in bd: adj[a].append(b)
        ring=np.full(N0,99); cur={a for e in rim for a in e}; k=0
        for a in cur: ring[a]=0
        while k<4: cur={b for a in cur for b in adj[a] if ring[b]==99}; k+=1; ring[list(cur)]=k
        # straighten the rim along itself, then a stitched hem
        nb={}; [nb.setdefault(a,[]).append(b) or nb.setdefault(b,[]).append(a) for a,b in rim]
        for _ in range(3):
            Q=P.copy()
            for a,l in nb.items():
                if len(l)==2:
                    e1,e2=P[l[0]]-P[a],P[l[1]]-P[a]
                    if np.dot(e1,e2)<-.6*np.linalg.norm(e1)*np.linalg.norm(e2): Q[a]=.5*P[a]+.25*(P[l[0]]+P[l[1]])
            P=Q
        prof=np.zeros(N0)
        if hem: prof=np.select([ring==0,ring==1,ring==2,ring==3],[.0006,.0012,.0010,-.0010],0.)
        def shell(P_): n=vnorm(P_,F); return np.vstack([P_+n*prof[:,None],P_-n*th])
        full=shell(P); D=fit.D(P); keys={k:shell(P+d)-full for k,d in D.items()}
        F2=list(F)+[tuple(N0+i for i in reversed(f)) for f in F]+[(b,a,a+N0,b+N0) for a,b in rim]; M=[mat]*len(F)+[lining or mat]*len(F)+[mat]*len(rim)
        n=vnorm(P,F); uv=[]
        for f in F2:
            c=np.abs(sum(n[i%N0] for i in f)); a=int(np.argmax(c)); u,v=((1,2),(0,2),(0,1))[a]; uv.append([(full[i][u],full[i][v]) for i in f] if uvf is None else uvf([full[i] for i in f]))
        w=wf(full); g_.raw(full,F2,M,uv,w,keys)
    def part(g_,p,fit):
        P=np.array([tuple(v) for v in p.v]); names={k for d in p.W for k in d}; w={k:np.array([d.get(k,0.) for d in p.W]) for k in names}
        g_.raw(P,p.f,p.m,p.UV,w,fit.D(P))
def GP(wf,mir=False): p=Part("x","chest",None); p.wf=wf; p.mir=mir; return p
def grid_blob(R,rows,sel,place):
    idx=[i for i in range(len(rows)) if sel[0]-1e-6<=rows[i]<=sel[1]+1e-6]; v=[];f=[]
    for i in idx: v+=[place(TH_[j],rows[i],R[i,j]) for j in range(NT_)]
    return tubes(v,len(idx))
def tubes(v,m):
    n=len(v)//m; f=[(i*n+j,i*n+(j+1)%n,(i+1)*n+(j+1)%n,(i+1)*n+j) for i in range(m-1) for j in range(n)]; return v,f+[tuple(reversed(range(n))),tuple(range((m-1)*n,m*n))]
def trunk_blob(R,z0,neck=(.084,.080),z1=1.452,top=1.54):
    v,_=grid_blob(R,ZR,(z0,z1),lambda th,z,r:(CT[0]+r*sin(th),CT[1]-r*cos(th),z)); last=v[-NT_:]; 
    if neck:
        for z,t in((z1+.016,.34),(z1+.028,.72),(z1+.040,.95),(top,1.)):
            v+=[(last[j][0]*(1-t)+neck[0]*sin(TH_[j])*t,last[j][1]*(1-t)+(.016-neck[1]*cos(TH_[j]))*t,z) for j in range(NT_)]
    return tubes(v,len(v)//NT_)
def arm_blobs(R,x1,x0=.12):
    a=grid_blob(R,XR,(x0,x1),lambda th,x,r:(x,CA[0]-r*sin(th),CA[1]+r*cos(th))); return [a,([(-x,y,z) for x,y,z in a[0]],a[1])]
def leg_blobs(R,z0,z1=.90):
    a=grid_blob(R,ZR,(z0,z1),lambda th,z,r:(max(.002,CLG[0]+r*sin(th)),CLG[1]-r*cos(th),z)); return [a,([(-x,y,z) for x,y,z in a[0]],a[1])]
row=lambda rows,v:int(round((v-rows[0])/(rows[1]-rows[0])))
def drape(cl,k=0.,zc=1.27,z0=.97):
    """hang from the chest instead of hugging the waist"""
    def f(R):
        R=R+cl
        if k: m=(ZR<zc)&(ZR>z0-.1); R[m]=np.maximum(R[m],k*R[row(ZR,zc)][None])
        return R
    return f
# ---------- fabrics ----------
_u=np.arange(NT); _U,_Vv=np.meshgrid(_u,_u); _w=2*pi/16
weave=np.maximum(np.sin(_U*_w)*np.sign(np.sin(_Vv*_w/2)),np.sin(_Vv*_w)*-np.sign(np.sin(_U*_w/2)))
twill=np.sin((_U+_Vv)*_w)+.35*np.sin((_U-_Vv)*_w*2); knit=np.abs(np.sin(_U*_w/2))*1.4+.5*np.sin(_Vv*_w+2*np.abs(np.sin(_U*_w/2)))
hide=fnoise(21,5,5)*.7+fnoise(22,14,14)*.8
CLOTHN=dict(weave=normal("Cloth_Weave_Normal",weave*.5+fine*.15,.55),twill=normal("Cloth_Twill_Normal",twill*.5+fine*.15,.45),knit=normal("Cloth_Knit_Normal",knit*.6,.6),leather=normal("Cloth_Leather_Normal",hide,.22))
_mott=image("Cloth_Mottle",np.repeat((.5+.11*cloud+.05*fine)[...,None],3,-1),True)
def fabric(name,col,rough=.85,kind="weave",scale=3.,var=.5,sheen=.25,strength=.6,metal_=0.):
    m=bpy.data.materials.get(PFX+"Cloth_"+name) or bpy.data.materials.new(PFX+"Cloth_"+name)
    try: m.use_nodes=True
    except Exception: pass
    nt=m.node_tree; nt.nodes.clear(); N=nt.nodes.new; L=nt.links.new; out=N("ShaderNodeOutputMaterial"); p=N("ShaderNodeBsdfPrincipled"); L(p.outputs[0],out.inputs[0]); out.location=(500,0); p.location=(200,0)
    uv=N("ShaderNodeUVMap"); uv.uv_map="UVMap"; uv.location=(-900,0); mp=N("ShaderNodeMapping"); mp.location=(-700,-250); mp.inputs["Scale"].default_value=(scale,)*3; L(uv.outputs[0],mp.inputs[0])
    t=N("ShaderNodeTexImage"); t.image=CLOTHN[kind]; t.location=(-450,-300); L(mp.outputs[0],t.inputs[0]); nn=N("ShaderNodeNormalMap"); nn.inputs["Strength"].default_value=strength; nn.location=(-50,-300); L(t.outputs[0],nn.inputs["Color"]); L(nn.outputs[0],p.inputs["Normal"])
    c=N("ShaderNodeTexImage"); c.image=_mott; c.location=(-450,200); L(uv.outputs[0],c.inputs[0]); mr=N("ShaderNodeMapRange"); mr.location=(-250,200); mr.inputs["To Min"].default_value=1-var; mr.inputs["To Max"].default_value=1+var; L(c.outputs[0],mr.inputs["Value"])
    ml=N("ShaderNodeVectorMath"); ml.operation='SCALE'; ml.location=(-50,200); ml.inputs[0].default_value=col; L(mr.outputs[0],ml.inputs["Scale"]); L(ml.outputs[0],p.inputs["Base Color"])
    p.inputs["Roughness"].default_value=rough; p.inputs["Metallic"].default_value=metal_
    if "Sheen Weight" in p.inputs: p.inputs["Sheen Weight"].default_value=sheen; p.inputs["Sheen Roughness"].default_value=.45
    m.diffuse_color=(*col,1); m.roughness=rough; return m
mats.update(h_coat=fabric("DetectiveCoat",(.270,.105,.026),.82,"twill",sheen=.06),h_line=fabric("DetectiveLining",(.030,.028,.014),.75,sheen=.03),h_shirt=fabric("DetectiveShirt",(.62,.61,.58),.85,"weave",4.,.2,.05),h_vest=fabric("DetectiveVest",(.013,.014,.016),.80,"twill",4.,sheen=.04),
 h_pants=fabric("DetectiveTrousers",(.0085,.0095,.0115),.82,"twill",4.,sheen=.035),h_tie=fabric("DetectiveTie",(.26,.006,.008),.45,"twill",5.,.3,.05),h_leather=fabric("DetectiveLeather",(.060,.020,.008),.40,"leather",1.6,.5,0.,.5),h_band=fabric("DetectiveBand",(.012,.008,.006),.6,"weave",5.,sheen=.03),
 h_plate=fabric("DetectivePlate",(.310,.125,.030),.36,"leather",1.2,.35,0.,.18),h_sole=fabric("DetectiveSole",(.010,.008,.007),.55,"leather",2.,.3,0.),brass=fabric("Brass",(.80,.50,.17),.24,"leather",1.2,.25,0.,.08,1.),
 s_hood=fabric("StreetHoodie",(.012,.085,.095),.88,"knit",4.,.45,.08),s_rib=fabric("StreetRib",(.008,.050,.057),.88,"knit",6.,.3,.05,1.),s_neon=fabric("StreetNeon",(.90,.17,.015),.5,"weave",4.,.15,0.,.2),s_jog=fabric("StreetJoggers",(.014,.014,.017),.86,"knit",4.,.4,.05),
 s_white=fabric("StreetWhite",(.62,.62,.60),.5,"leather",1.5,.15,0.,.2),s_shoe=fabric("StreetShoe",(.018,.018,.022),.6,"weave",3.,.3,.03),
 m_robe=fabric("MonkRobe",(.36,.105,.007),.9,"weave",2.2,.5,.08,.8),m_under=fabric("MonkUnder",(.105,.011,.009),.88,"weave",2.4,.5,.06,.8),m_cowl=fabric("MonkCowl",(.050,.032,.019),.92,"weave",1.8,.5,.06,.9),m_trim=fabric("MonkTrim",(.52,.27,.045),.5,"twill",4.,.25,.05),m_rope=fabric("MonkRope",(.33,.22,.10),.85,"twill",7.,.4,.05,1.))
ZONE=[("chest",("TorsoCore","ChestFront","ChestBack","Sternum","Torso_","Clavicle")),("waist",("WaistCore","WaistPlates","Waist_")),("pelvis",("PelvisCore","PelvisPlates","Pelvis_")),("shoulders",("Shoulder_",)),("upperarms",("UpperArmCore_A","UpperArmShell","UpperArm_")),
 ("forearms",("ForearmCore_A","ForearmShell","Forearm_","Cuff")),("thighs",("ThighCore","ThighShell","ThighPiston","Thigh_","HipDisc")),("knees",("Knee_",)),("shins",("ShinShell","Shin_")),("feet",("FootCore","FootShell","Toes")),("hair",("Hair_",))]
GARMENTS=[]; OUTFITS={}
def add(label,slots,g,zones,layer,rep=True,hug_=(),hood=False,collar=False):
    """slots: the slots it takes (none, one or several). layer: inner garments tuck under outer ones. rep: hides the covered body parts by default"""
    g.label,g.slots,g.zones,g.layer,g.rep,g.hood,g.collar=label,slots,zones,layer,rep,hood,collar
    if hug_: hug(g,hug_)
    GARMENTS.append(g)
ZSLOT=dict(chest="torso",waist="torso",shoulders="shoulders",upperarms="arms",forearms="arms",pelvis="hips",thighs="legs",knees="legs",shins="legs")
_common=[o for o in OB if not any(o.name in c.objects for d in(FACES,JW,HR,EARS,*BODY.values()) for c in d.values())]
def bodytree(zones,slot=None,k=None):
    pp=tuple(n for z,ns in ZONE if z in zones for n in ns); L=[o for o in(BODY[SLOTK[slot]][k].objects if slot else _common) if o.name[len(PFX):].startswith(pp)]; v=[];f=[]
    for o in L: b=len(v); v+=[tuple(p.co+o.location) for p in o.data.vertices]; f+=[tuple(b+i for i in p.vertices) for p in o.data.polygons]
    return BVHTree.FromPolygons(v,f) if f else None
def hug(g,zones,gap=.0035,reach=.018):
    """push the cloth out where the robot's own parts would poke through, for every body build"""
    sp,sf,_=g.S0; T0=BVHTree.FromPolygons([tuple(p) for p in sp],sf); vn=vnorm(sp,sf); P=np.vstack(g.V); n=len(P); N=np.zeros_like(P); adj=np.array([(a,b) for f in g.F for a,b in zip(f,f[1:]+f[:1])])
    for i,p in enumerate(P):
        h,_,fi,_=T0.find_nearest(V(p)); f=sf[fi]; w=[1/((V(sp[j])-h).length+1e-5) for j in f]; N[i]=sum((V(vn[j])*k for j,k in zip(f,w)),V((0,0,0))).normalized()
    g0=gap+g.th
    def need(t,tr):
        q=np.zeros(n)
        for i in range(n):
            m=V(N[i]); h=tr.ray_cast(V(t[i])+m*reach,-m,reach+g0)
            if h[0] is not None: q[i]=reach+g0-h[3]
        for _ in range(4):
            a=np.zeros(n); c=np.zeros(n); np.add.at(a,adj[:,0],q[adj[:,1]]); np.add.at(c,adj[:,0],1); q=np.maximum(q,a/np.maximum(c,1))
        return N*q[:,None]
    base=np.zeros_like(P)
    for tr in [bodytree(zones)]+[bodytree(zones,s,"A") for s in SLOTK]:
        if tr: d=need(P+base,tr); base=base+d
    ofs=np.cumsum([0]+[len(v) for v in g.V]); g.V=[v+base[a:b] for v,a,b in zip(g.V,ofs,ofs[1:])]; n0=len(sp); D0=g.S0[2].D(sp); g.S0=(sp+base[:n0],sf,g.S0[2]); P=P+base
    for s in SLOTK:
        zz=[z for z in zones if ZSLOT.get(z)==s]
        if not zz: continue
        for k in "BCF":
            tr=bodytree(zz,s,k)
            if not tr: continue
            d=need(P+np.vstack([K_.get((s,k),np.zeros_like(v)) for v,K_ in zip(g.V,g.K)]),tr)
            if np.abs(d).max()<3e-4: continue
            for K_,v,a,b in zip(g.K,g.V,ofs,ofs[1:]): K_[(s,k)]=K_.get((s,k),np.zeros_like(v))+d[a:b]
            D0[(s,k)]=D0.get((s,k),np.zeros_like(sp))+d[:n0]
    g.D0=D0
exec(open(DIR+"/clothes_sets.py",encoding="utf-8").read())
import os
if os.environ.get("ROBOT_COURIER"): exec(open(DIR+"/courier_only.py",encoding="utf-8").read())     # make_courier.py: ends Blender here
exec(open(DIR+"/clothes_new.py",encoding="utf-8").read())
exec(open(DIR+"/clothes_link.py",encoding="utf-8").read())
