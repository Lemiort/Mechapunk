
import bpy,bmesh
from math import *
from mathutils import Vector as V, Matrix, Quaternion
from mathutils.geometry import delaunay_2d_cdt
PFX="MP_"
# ---------- interpolation / surfaces ----------
def pchip(xs,ys):
    n=len(xs); h=[xs[i+1]-xs[i] for i in range(n-1)]; d=[(ys[i+1]-ys[i])/h[i] for i in range(n-1)]
    m=[0]*n; m[0]=d[0]; m[-1]=d[-1]
    for i in range(1,n-1):
        if d[i-1]*d[i]<=0: m[i]=0
        else:
            a=2*h[i]+h[i-1]; b=h[i]+2*h[i-1]; m[i]=(a+b)/(a/d[i-1]+b/d[i])
    def f(x):
        x=min(max(x,xs[0]),xs[-1]); i=0
        while i<n-2 and x>xs[i+1]: i+=1
        t=(x-xs[i])/h[i]; t2=t*t; t3=t2*t
        return (2*t3-3*t2+1)*ys[i]+(t3-2*t2+t)*h[i]*m[i]+(-2*t3+3*t2)*ys[i+1]+(t3-t2)*h[i]*m[i+1]
    return f
class Loft:
    """sections (z,cx,cy,w,dfront,dback); theta 0 = front (-Y), + toward +X"""
    def __init__(s,secs,n=2.4,R=.06):
        secs=sorted(secs); z=[a[0] for a in secs]; s.z0,s.z1=z[0],z[-1]; s.n=n; s.R=R
        s.cx=pchip(z,[a[1] for a in secs]); s.cy=pchip(z,[a[2] for a in secs])
        s.w,s.f,s.b=[pchip(z,[a[k]**2 for a in secs]) for k in (3,4,5)]
    def rad(s,th,z):
        c=cos(th); w=sqrt(max(s.w(z),1e-9)); d=sqrt(max((s.f if c>0 else s.b)(z),1e-9))
        return (abs(sin(th)/w)**s.n+abs(c/d)**s.n)**(-1/s.n)
    def raw(s,th,z,o=0):
        r=s.rad(th,z)+o; return V((s.cx(z)+r*sin(th),s.cy(z)-r*cos(th),z))
    def uv(s,p): return (radians(p[0])*s.R,p[1])
    def n_(s,th,z):
        e=2e-4; zz=min(max(z,s.z0+e),s.z1-e)
        a=s.raw(th+.004,zz)-s.raw(th-.004,zz); b=s.raw(th,zz+e)-s.raw(th,zz-e); return a.cross(b).normalized()
    def at(s,u,v,off,disp=None):
        th=u/s.R; nn=s.n_(th,v); o=off+(disp(degrees(th),v) if disp else 0); return s.raw(th,v)+nn*o
    def inside(s,p):
        if p.z<=s.z0 or p.z>=s.z1: return False
        x=p.x-s.cx(p.z); y=p.y-s.cy(p.z); r=hypot(x,y)
        return r<1e-9 or r<s.rad(atan2(x,-y),p.z)
class Az:
    """azimuthal map around an axis; good for domes. shape: Loft or radius fn(dir)"""
    def __init__(s,c,axis,shape,R=.1):
        s.c=V(c); s.a=V(axis).normalized(); s.sh=shape; s.R=R
        h=V((1,0,0)) if abs(s.a.x)<.8 else V((0,1,0)); s.e2=s.a.cross(h).normalized(); s.e1=s.e2.cross(s.a)
    def dir(s,u,v):
        l=hypot(u,v); r=l/s.R
        return s.a.copy() if l<1e-9 else s.a*cos(r)+(s.e1*u+s.e2*v)*(sin(r)/l)
    def hit(s,d):
        if callable(s.sh): return s.c+d*s.sh(d)
        a,b=0,.4
        for _ in range(34):
            m=(a+b)/2
            if s.sh.inside(s.c+d*m): a=m
            else: b=m
        return s.c+d*a
    def uvp(s,p):
        d=(p-s.c).normalized(); r=acos(max(-1,min(1,d.dot(s.a)))); x,y=d.dot(s.e1),d.dot(s.e2); l=hypot(x,y) or 1
        return (x/l*r*s.R,y/l*r*s.R)
    def uv(s,p): return p
    def at(s,u,v,off,disp=None):
        e=6e-4; p=s.hit(s.dir(u,v)); n=(s.hit(s.dir(u+e,v))-s.hit(s.dir(u-e,v))).cross(s.hit(s.dir(u,v+e))-s.hit(s.dir(u,v-e))).normalized()
        if n.dot(p-s.c)<0: n=-n
        return p+n*(off+(disp(u,v) if disp else 0))
class Plane:
    """u,v in a plane, off along normal; M columns: u,v,normal"""
    def __init__(s,M=Matrix()): s.M=M
    def uv(s,p): return p
    def at(s,u,v,off,disp=None): return s.M@V((u,v,off))
def T(pos,z=(0,0,1),x=None):
    z=V(z).normalized(); h=V(x) if x else (V((1,0,0)) if abs(z.x)<.9 else V((0,1,0)))
    y=z.cross(h).normalized(); xx=y.cross(z); m=Matrix((xx,y,z)).transposed().to_4x4(); m.translation=V(pos); return m
# ---------- 2d ----------
def area(p): return sum(p[i-1][0]*p[i][1]-p[i][0]*p[i-1][1] for i in range(len(p)))/2
def rnd(pts,r,seg=3,closed=True,b=0):
    out=[]; n=len(pts); b0=b; b_n=lambda q:q.normalized()
    for i in range(n):
        p=V(pts[i][:2]); rr=pts[i][2] if len(pts[i])>2 else r
        if not closed and i in(0,n-1): out.append(tuple(p)); continue
        a=V(pts[i-1][:2])-p; b=V(pts[(i+1)%n][:2])-p; la,lb=a.length,b.length
        if la<1e-7 or lb<1e-7 : continue
        if a.normalized().dot(b.normalized())<-.995 or rr<=0: out.append(tuple(p)); continue
        h=acos(max(-1,min(1,a.normalized().dot(b_n(b)))))/2 if b0 else 1
        t=min(max(rr,2.2*b0/tan(h)) if b0 else rr,.45*la,.45*lb); A=p+a/la*t; B=p+b/lb*t
        for k in range(seg+1):
            q=k/seg; out.append(tuple(A*(1-q)**2+p*2*q*(1-q)+B*q*q))
    return out
def subd(p,step):
    o=[]
    for i in range(len(p)):
        a,b=p[i],p[(i+1)%len(p)]; k=max(1,ceil(hypot(b[0]-a[0],b[1]-a[1])/step-1e-6))
        o+=[(a[0]+(b[0]-a[0])*j/k,a[1]+(b[1]-a[1])*j/k) for j in range(k)]
    return o
def inset(p,b):
    o=[]; n=len(p)
    for i in range(n):
        a=V(p[i])-V(p[i-1]); c=V(p[(i+1)%n])-V(p[i]); a.normalize(); c.normalize()
        n1=V((-a.y,a.x)); n2=V((-c.y,c.x)); o.append(tuple(V(p[i])+(n1+n2)*(b/max(.35,1+n1.dot(n2)))))
    return o
def pip(q,p):
    x,y=q; r=False
    for i in range(len(p)):
        (x1,y1),(x2,y2)=p[i-1],p[i]
        if (y1>y)!=(y2>y) and x<(x2-x1)*(y-y1)/(y2-y1)+x1: r=not r
    return r
def dist(q,p):
    m=9
    for i in range(len(p)):
        (ax,ay),(bx,by)=p[i-1],p[i]; dx,dy=bx-ax,by-ay; l=dx*dx+dy*dy
        t=0 if l<1e-14 else max(0,min(1,((q[0]-ax)*dx+(q[1]-ay)*dy)/l)); m=min(m,hypot(q[0]-ax-t*dx,q[1]-ay-t*dy))
    return m
def sym(half):
    """mirror right-half outline (theta>=0, top to bottom) into a full loop"""
    return list(half)+[(-p[0],)+tuple(p[1:]) for p in reversed(half) if abs(p[0])>1e-9]
# ---------- part ----------
class Part:
    def __init__(s,name,joint,coll): s.name,s.joint,s.coll=name,joint,coll; s.v=[];s.f=[];s.m=[]; s.mir=False
    def add(s,vs,fs,mat):
        for flip in ((False,True) if s.mir else (False,)):
            b=len(s.v); s.v+=[(-p[0],p[1],p[2]) if flip else tuple(p) for p in vs]
            s.f+=[tuple(b+i for i in (reversed(f) if flip else f)) for f in fs]; s.m+=[mat]*len(fs)
        return s
    def panel(s,surf,out,mat,holes=(),o0=0,o1=.006,b=.0016,r=.005,step=.011,disp=None,flat=False,cuts=()):
        def prep(p,cw):
            p=[tuple(surf.uv(q[:2]))+tuple(q[2:]) for q in p]
            if (area(p)<0)!=cw: p=p[::-1]
            return subd(rnd(p,r if not cw else min(r,.003),b=b),step)
        loops=[prep(out,False)]+[prep(h,True) for h in holes]
        top=[inset(l,b) for l in loops]; mid=[inset(l,.3*b) for l in loops]
        inner=[]; cl=[]
        for c in cuts:
            c=[tuple(surf.uv(q)) for q in c]; o=[]
            for a_,b_ in zip(c,c[1:]):
                k=max(1,ceil(hypot(b_[0]-a_[0],b_[1]-a_[1])/step)); o+=[(a_[0]+(b_[0]-a_[0])*j/k,a_[1]+(b_[1]-a_[1])*j/k) for j in range(k)]
            o.append(c[-1]); o=[q for q in o if pip(q,top[0]) and all(dist(q,l)>.35*step for l in top)]
            if len(o)>1: cl.append(o)
        if not flat:
            us=[p[0] for p in loops[0]]; vs=[p[1] for p in loops[0]]
            for i in range(floor(min(us)/step),ceil(max(us)/step)+1):
                for j in range(floor(min(vs)/step),ceil(max(vs)/step)+1):
                    q=(i*step,j*step)
                    if pip(q,top[0]) and not any(pip(q,h) for h in top[1:]) and all(dist(q,l)>.5*step for l in top) and not any(dist(q,c+c[-2:0:-1])<.45*step for c in cl): inner.append(q)
        pts=[p for l in top for p in l]; nl=len(pts); ed=[]; k=0
        for l in top: ed+=[(k+i,k+(i+1)%len(l)) for i in range(len(l))]; k+=len(l)
        ce=[]
        for c in cl: ce+=[(len(pts)+i,len(pts)+i+1) for i in range(len(c)-1)]; pts+=c
        inner=[q for c in cl for q in c]+inner; pts=pts[:nl]+inner; rv,_,rf,ov,_,_=delaunay_2d_cdt([V(p) for p in pts],ed+ce,[],0,1e-7)
        if len(rv)>len(pts) and b>1e-4: return s.panel(surf,out,mat,holes,o0,o1,b*.6,r,step,disp,flat,cuts)
        tri=[]
        for f in rf:
            c=(sum(rv[i].x for i in f)/3,sum(rv[i].y for i in f)/3)
            if pip(c,top[0]) and not any(pip(c,h) for h in top[1:]) and all(ov[i] for i in f):
                t=tuple(ov[i][0] for i in f)
                if len(set(t))==3: tri.append(t)
        at=lambda p,o: surf.at(p[0],p[1],o,disp)
        L=[p for l in loops for p in l]; Mi=[p for l in mid for p in l]
        vs=[at(p,o1) for p in pts]+[at(p,o0) for p in L]+[at(p,o0) for p in inner]
        N=len(pts); vs+=[at(p,o1-b) for p in L]+[at(p,o1-.3*b) for p in Mi]
        fs=list(tri)+[tuple(N+i for i in reversed(t)) for t in tri]
        A,B=2*N,2*N+nl
        for a,c in ed: fs+=[(N+a,N+c,A+c,A+a),(A+a,A+c,B+c,B+a),(B+a,B+c,c,a)]
        uvv=pts+[q for l in loops for q in inset(l,-(o1-o0))]+inner+L+Mi
        wr=([1.]*nl+[0.]*(N-nl)+[0.]*N+[.5]*nl+[1.]*nl) if len(inner)>3 else [0.]*len(vs)
        return s.add(vs,fs,mat,[[uvv[i] for i in f] for f in fs],wr)
    def prism(s,M,out,h,mat,b=.0016,r=.003,holes=()): return s.panel(Plane(M),out,mat,holes,0,h,b,r,step=9,flat=True)
    def rings(s,R,mat,caps=(True,True)):
        n=len(R[0]); vs=[p for r in R for p in r]; fs=[]
        for i in range(len(R)-1):
            for j in range(n): fs.append((i*n+j,i*n+(j+1)%n,(i+1)*n+(j+1)%n,(i+1)*n+j))
        cum=[0.]
        for i in range(len(R)-1): cum.append(cum[-1]+sum((R[i+1][j]-R[i][j]).length for j in range(n))/n)
        per=max(sum((r[j]-r[j-1]).length for j in range(n)) for r in R)
        uv=[[(j/n*per,cum[i]),((j+1)/n*per,cum[i]),((j+1)/n*per,cum[i+1]),(j/n*per,cum[i+1])] for i in range(len(R)-1) for j in range(n)]
        def capuv(r):
            c=sum(r,V((0,0,0)))/n; a=(r[0]-c).normalized(); b=(r[n//4]-c); b=(b-a*b.dot(a)).normalized(); return [((q-c).dot(a),(q-c).dot(b)) for q in r]
        if caps[0]: uv.append(list(reversed(capuv(R[0]))))
        if caps[1]: uv.append(capuv(R[-1]))
        if caps[0]: fs.append(tuple(reversed(range(n))))
        if caps[1]: fs.append(tuple(range((len(R)-1)*n,len(R)*n)))
        return s.add(vs,fs,mat,uv)
    def full(s,surf,z0,z1,mat,off=0,nz=14,nt=32,e=.004,disp=None):
        zs=[z0+(z1-z0)*i/nz for i in range(nz+1)]
        lev=[(z0,off-e)]+[(z0+.3*e,off-.3*e)]+[(z,off) for z in zs if z0+e*.99<z<z1-e*.99]+[(z1-.3*e,off-.3*e),(z1,off-e)]
        return s.rings([[surf.raw(2*pi*j/nt,z,o) for j in range(nt)] for z,o in lev],mat)
    def oct(s,M,secs,mat,ch=.3,e=.002):
        """chamfered box sweep; secs (z,cx,cy,hx,hy)"""
        def ring(z,cx,cy,hx,hy,d=0):
            hx-=d;hy-=d;c=ch*min(hx,hy); return [M@V((cx+x,cy+y,z)) for x,y in((hx,-hy+c),(hx,hy-c),(hx-c,hy),(-hx+c,hy),(-hx,hy-c),(-hx,-hy+c),(-hx+c,-hy),(hx-c,-hy))]
        a,b=secs[0],secs[-1]; sg=1 if b[0]>a[0] else -1
        R=[ring(*a,e)]+[ring(a[0]+sg*e,*a[1:])]+[ring(*q) for q in secs[1:-1]]+[ring(b[0]-sg*e,*b[1:]),ring(*b,e)]
        return s.rings(R,mat)
    def lathe(s,M,prof,mat,seg=28,r=.0014,loop=False):
        """profile (r,h). closed by poles (first/last r=0) or loop"""
        p=rnd(prof,r,2,closed=loop); n=len(p); vs=[];idx=[];fs=[];uv=[]; circ=2*pi*max(q[0] for q in p); cl=[0.]
        for i in range(n): cl.append(cl[-1]+hypot(p[(i+1)%n][0]-p[i][0],p[(i+1)%n][1]-p[i][1]))
        for a,h in p:
            if a<1e-6: idx.append([len(vs)]*seg); vs.append(M@V((0,0,h)))
            else: idx.append(list(range(len(vs),len(vs)+seg))); vs+=[M@V((a*cos(2*pi*j/seg),a*sin(2*pi*j/seg),h)) for j in range(seg)]
        for i in range(n if loop else n-1):
            A,B=idx[i],idx[(i+1)%n]
            for j in range(seg):
                k=(j+1)%seg; f=[A[j],A[k],B[k],B[j]]; g=[]; w=[]; t0,t1=j/seg*circ,(j+1)/seg*circ
                for x,q in zip(f,((cl[i],t0),(cl[i],t1),(cl[i+1],t1),(cl[i+1],t0))):
                    if x not in g: g.append(x); w.append(q)
                if len(g)>2: fs.append(tuple(g)); uv.append(w)
        return s.add(vs,fs,mat,uv)
    def cyl(s,p0,p1,r,mat,seg=20,b=.0014):
        p0,p1=V(p0),V(p1); l=(p1-p0).length; return s.lathe(T(p0,p1-p0),[(0,0),(r,0),(r,l),(0,l)],mat,seg,b)
    def ball(s,c,r,mat,seg=24):
        return s.lathe(T(c),[(r*sin(pi*i/14) if 0<i<14 else 0,-r*cos(pi*i/14)) for i in range(15)],mat,seg,0)
    def piston(s,p0,p1,r,m_sleeve,m_rod,frac=.55,m_end=None,er=1.25):
        p0,p1=V(p0),V(p1); q=p0.lerp(p1,frac); s.cyl(p0,p1,r*.58,m_rod,12); s.cyl(p0.lerp(p1,.04),q,r,m_sleeve,16)
        d=(p1-p0).normalized(); s.cyl(q-d*r*.9,q+d*r*.25,r*1.18,m_end or m_sleeve,16)
        for p in(p0,p1): s.ball(p,r*er,m_end or m_rod,14)
        return s
    def tube(s,pts,r,mat,seg=8,sub=5,nrm=None,flat=1.,smooth=True):
        """r: number or fn(t). nrm: fn(p)->outward dir for flat strands; flat=thickness/width"""
        P=[V(p) for p in pts]
        if smooth and len(P)>2:
            Q=[]; E=[P[0]*2-P[1]]+P+[P[-1]*2-P[-2]]
            for i in range(1,len(E)-2):
                a,b,c,d=E[i-1:i+3]
                for k in range(sub):
                    t=k/sub; Q.append(.5*((2*b)+(c-a)*t+(2*a-5*b+4*c-d)*t*t+(3*b-a-3*c+d)*t**3))
            P=Q+[P[-1]]
        n=len(P); R=[]; up=None
        for i,p in enumerate(P):
            t=(P[min(i+1,n-1)]-P[max(i-1,0)]).normalized()
            if nrm: up=nrm(p)
            elif up is None: up=t.orthogonal()
            up=(up-t*up.dot(t)).normalized(); sd=t.cross(up); q=r(i/(n-1)) if callable(r) else r
            R.append([p+sd*(q*cos(2*pi*j/seg))+up*(q*flat*sin(2*pi*j/seg)) for j in range(seg)])
        return s.rings(R,mat)
# ---------- scene ----------
def reset(scene="Robot"):
    old=(PFX,"OMN_")
    if bpy.data.scenes.get("Omnic") and not bpy.data.scenes.get(scene): bpy.data.scenes["Omnic"].name=scene
    for o in [o for o in bpy.data.objects if o.name.startswith(old)]: bpy.data.objects.remove(o)
    for c in [c for c in bpy.data.collections if c.name.startswith(old)]: bpy.data.collections.remove(c)
    for d in (bpy.data.meshes,bpy.data.lights,bpy.data.cameras,bpy.data.armatures):
        for x in [x for x in d if x.name.startswith(old) and not x.users]: d.remove(x)
    sc=bpy.data.scenes.get(scene) or bpy.data.scenes.new(scene)
    for d in (bpy.data.materials,bpy.data.worlds):
        for x in [x for x in d if x.name.startswith("OMN_")]: d.remove(x)
    bpy.data.window_managers[0].windows[0].scene=sc; return sc
def coll(name,parent):
    c=bpy.data.collections.new(PFX+name); parent.children.link(c); return c
def material(name,c,metal=0,rough=.4,emit=0):
    m=bpy.data.materials.get(PFX+name) or bpy.data.materials.new(PFX+name)
    try: m.use_nodes=True
    except Exception: pass
    b=next(n for n in m.node_tree.nodes if n.type=="BSDF_PRINCIPLED"); c=(*c,1)
    b.inputs["Base Color"].default_value=c; b.inputs["Metallic"].default_value=metal; b.inputs["Roughness"].default_value=rough
    if emit: b.inputs["Emission Color"].default_value=c; b.inputs["Emission Strength"].default_value=emit
    m.diffuse_color=c; m.metallic=metal; m.roughness=rough; return m
MX=Matrix.Diagonal((-1,1,1,1))
def realise(part,name,joint,JO,mats,flip=False):
    me=bpy.data.meshes.new(PFX+name); used=[]; [used.append(m) for m in part.m if m not in used]
    vs=[(-x,y,z) for x,y,z in part.v] if flip else part.v
    me.from_pydata(vs,[],part.f)
    for m in used: me.materials.append(mats[m])
    me.polygons.foreach_set("material_index",[used.index(m) for m in part.m])
    bm=bmesh.new(); bm.from_mesh(me)
    bmesh.ops.dissolve_degenerate(bm,dist=1e-6,edges=bm.edges)
    bmesh.ops.join_triangles(bm,faces=[f for f in bm.faces if len(f.verts)==3],angle_face_threshold=radians(14),angle_shape_threshold=radians(50))
    bmesh.ops.recalc_face_normals(bm,faces=bm.faces)
    for f in bm.faces: f.smooth=True
    for e in bm.edges: e.smooth=not(len(e.link_faces)==2 and e.calc_face_angle(0)>radians(50))
    bm.to_mesh(me); bm.free()
    o=bpy.data.objects.new(PFX+name,me); part.coll.objects.link(o); o.parent=JO[joint]
    g=o.vertex_groups.new(name=joint); g.add(range(len(me.vertices)),1,'REPLACE')
    w=o.modifiers.new("WeightedNormal","WEIGHTED_NORMAL"); w.keep_sharp=True; w.weight=60
    return o
