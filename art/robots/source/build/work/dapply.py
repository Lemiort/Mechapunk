
import bpy,os,pickle,numpy as np
W0=os.path.dirname(os.path.abspath(__file__))
SK={"torso":("Spine","Spine1","Spine2","Neck","Head"),"hips":("Hips",),"legs":("LeftUpLeg","RightUpLeg","LeftLeg","RightLeg","LeftFoot","RightFoot","LeftToeBase","RightToeBase")}
def share(P,W):
    """how much of each vertex belongs to each body slot"""
    n=len(P); s={k:sum((W[b] for b in v if b in W),np.zeros(n)) for k,v in SK.items()}; a=sum((w for b,w in W.items() if any(x in b for x in("Shoulder","Arm","Hand"))),np.zeros(n)); t=np.clip((np.abs(P[:,0])-.25)/.05,0,1); s["shoulders"]=a*(1-t); s["arms"]=a*t; T=sum(s.values())+1e-9; return {k:v/T for k,v in s.items()}
def new_shape(g,d):
    """g: garment record, d: {build: displacement}. returns new V list and K list"""
    V,K=[],[]; o=0; dA=d["A"]
    for v,k,w in zip(g["V"],g["K"],g["W"]):
        n=len(v); q=slice(o,o+n); o+=n; sh=share(v,w); nk={a:b.copy() for a,b in k.items()}
        for b in "BCF":
            r=d[b][q]-dA[q]
            for s,x in sh.items():
                y=x[:,None]*r
                if (s,b) in nk: nk[(s,b)]=nk[(s,b)]+y
                elif np.abs(y).max()>4e-4: nk[(s,b)]=y
        V.append(v+dA[q]); K.append(nk)
    return V,K
def load(lab):
    f=lambda b:W0+"/drape/"+lab.replace(" ","_")+"_"+b+".npy"; return {b:np.load(f(b)).astype(float) for b in "ABCF"} if all(os.path.exists(f(b)) for b in "ABCF") else None
def set_obj(o,V,K):
    P=np.vstack(V); o.shape_key_clear() if o.data.shape_keys else None; o.data.vertices.foreach_set("co",P.ravel()); o.data.update(); names=sorted({k for d in K for k in d}); o.shape_key_add(name="Basis",from_mix=False)
    for k in names: s=o.shape_key_add(name=f"{k[0]} {dict(B='Heavy',C='Light',F='Feminine')[k[1]]}",from_mix=False); s.data.foreach_set("co",(P+np.vstack([d.get(k,np.zeros_like(v)) for v,d in zip(V,K)])).ravel())
    # weighted normals, baked again for the new folds
    me=o.data; a=[(m,m.show_viewport) for m in o.modifiers]
    for m,_ in a: m.show_viewport=False
    w=o.modifiers.new("WN","WEIGHTED_NORMAL"); w.keep_sharp=True; me.normals_split_custom_set([(0,0,0)]*len(me.loops)); return w
