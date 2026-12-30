
import bpy,sys
S=sys.argv[-1]; sys.path.insert(0,S+"/work"); src=open(S+"/work/bgdiva.py",encoding="utf-8").read().replace('G["seat_pin"](G)','G["seat_pin"](G); FITALL()').replace('/work/diva_rig.blend','/work/draped_rig.blend')
def FITALL():
    import dapply,pickle,time; t=time.time()
    G=bpy.app.driver_namespace["robot"]; np=G["np"]; GM=G["GARMENTS"]; BV=G["BVHTree"]; vn=G["vnorm"]; REC=pickle.load(open(S+"/work/garm.pkl","rb")); ws=[]; DD={}
    for g in GM:
        d=dapply.load(g.label)
        if d is None: continue
        r=REC[g.label]; assert len(np.vstack(g.V))==len(d["A"]),g.label
        DD[g.label]=d; V,K=dapply.new_shape(dict(V=g.V,K=g.K,W=g.W),d); g.V,g.K=V,K; e,N,f=r["sheets"][0]
        if hasattr(g,"S0") and len(g.S0[0])==N: g.S0=(V[e][:N].copy(),g.S0[1],g.S0[2]); g.D0={k:x[:N].copy() for k,x in K[e].items()}
        else: print("## no sheet",g.label)
    # small things that sit on a garment ride along with it
    for lab,host in(("Diva brooch","Diva bodice"),("Detective tie","Detective shirt")):
        g=next(x for x in GM if x.label==lab); r=REC[host]; e,N,_=r["sheets"][0]; o=sum(len(v) for v in r["V"][:e]); H=r["V"][e][:N]; P=np.vstack(g.V); top=P[P[:,2]>np.percentile(P[:,2],70)].mean(0); near=np.argsort(np.linalg.norm(H-top,axis=1))[:60]; d={b:np.tile(DD[host][b][o:o+N][near].mean(0),(len(P),1)) for b in "ABCF"}
        print("##",lab,{b:[round(float(x)*1000) for x in v[0]] for b,v in d.items()}); g.V,g.K=dapply.new_shape(dict(V=g.V,K=g.K,W=g.W),d)
    # TIE: lies on the front of the draped shirt, on every build
    tie,sh=(next(x for x in GM if x.label==l) for l in("Detective tie","Detective shirt")); sp,sf,_=sh.S0; T=np.vstack(tie.V); tie_d={}
    for b in "ABCF":
        q=sp+sum((v for k,v in sh.D0.items() if k[1]==b),np.zeros_like(sp)); tr=BV.FromPolygons([tuple(p) for p in q],sf); P=T+np.vstack([sum((v for k,v in K.items() if k[1]==b),np.zeros_like(u)) for u,K in zip(tie.V,tie.K)]); zz=np.round(P[:,2]/.006).astype(int); dy=np.zeros(len(P)); rows={}
        for i,(x,y,z) in enumerate(P):
            h=tr.ray_cast(G["V"]((x,-.5,z)),G["V"]((0,1,0)))
            if h[0] is not None and h[0].y<-.03: rows.setdefault(zz[i],[]).append((h[0].y,y))
        ks=sorted(rows); front=np.array([min(a for a,_ in rows[k]) for k in ks]); back=np.array([max(c for _,c in rows[k]) for k in ks]); s=front-.0015-back; s=np.convolve(np.pad(s,4,mode="edge"),np.ones(9)/9,"valid"); s=np.clip(np.minimum(s,front-.0008-back),-.05,.012); dy=np.interp(zz,ks,s); d=np.zeros_like(P); d[:,1]=dy; tie_d[b]=d; print("## tie",b,round(float(dy.min())*1000),round(float(dy.max())*1000))
    tie.V,tie.K=dapply.new_shape(dict(V=tie.V,K=tie.K,W=tie.W),tie_d)
    for g in GM:
        if g.label in DD or g.label in("Diva brooch","Detective tie"):
            o=g.ob; m=o.modifiers.get("WN"); dapply.set_obj(o,g.V,g.K); o.modifiers.remove(o.modifiers["WN"])
            for x in o.modifiers: x.show_viewport=True
        g.T0={}
    G["PAIRS"][:]=[(a,b) for b in GM if hasattr(b,"S0") for a in GM if a.layer<b.layer and not set(a.slots)&set(b.slots)]; G["ULOG"].clear(); print("## all pairs",len(G["PAIRS"]))
    while G["under_step"](30): pass
    print("## under done",len(G["ULOG"]),round(time.time()-t),"s; big:",[u for u in G["ULOG"] if u[2]>.06]); out={}
    for g in GM:
        o=g.ob; sk=o.data.shape_keys; n=len(o.data.vertices); R={}
        def co(x): q=np.empty(n*3,np.float32); x.foreach_get("co",q); return q.reshape(-1,3)
        R["Basis"]=co(o.data.vertices)
        if sk:
            for k in sk.key_blocks[1:]: R[k.name]=co(k.data)
        out[g.label]=R
    pickle.dump(dict(new=out,old={k:np.vstack(v["V"]) for k,v in REC.items()}),open(S+"/work/draped.pkl","wb"))
exec(compile(src,"bgdiva","exec"))
