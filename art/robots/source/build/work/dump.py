
import bpy,sys,pickle
S=sys.argv[-1]; src=open(S+"/work/bgdiva.py",encoding="utf-8").read().replace('G["diva_finish"](G,S)','DUMP(); G["diva_finish"](G,S)').replace('/work/diva_rig.blend','/work/fit_rig.blend')
def DUMP():
    G=bpy.app.driver_namespace["robot"]; np=G["np"]; out={}
    for g in G["GARMENTS"]:
        sh=[]; off=np.cumsum([0]+[len(v) for v in g.V]); FE=[[] for _ in g.V]
        for f in g.F: FE[int(np.searchsorted(off,f[0],side="right"))-1].append(f)
        for e,(v,F) in enumerate(zip(g.V,FE)):
            n=len(v)
            if n%2 or not F: continue
            N0=n//2; o=off[e]; f0=tuple(F[0]); S_=set(tuple(f) for f in F)
            if max(f0)-o<N0 and tuple(N0+i for i in reversed(f0)) in S_: sh.append((e,N0,[tuple(i-o for i in f) for f in F if max(f)-o<N0]))
        out[g.label]=dict(V=[np.array(v) for v in g.V],K=[{k:np.array(x) for k,x in d.items()} for d in g.K],W=[{k:np.array(x) for k,x in d.items()} for d in g.W],F=list(g.F),S0=(np.array(g.S0[0]),list(g.S0[1])) if hasattr(g,"S0") else None,sheets=sh,layer=g.layer,slots=g.slots,zones=g.zones,th=g.th,ob=g.ob.name,nv=len(g.ob.data.vertices))
        P=np.vstack(g.V); print("##",g.label,"| layer",g.layer,"th",g.th,"verts",len(P),"sheets",[(N,[round(float(x),2) for x in (*v[:N].min(0),*v[:N].max(0))]) for (e,N,F) in sh for v in[g.V[e]]])
    pickle.dump(out,open(S+"/work/garm.pkl","wb"))
exec(compile(src,"bgdiva","exec"))
