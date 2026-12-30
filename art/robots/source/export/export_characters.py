
import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from explib import *
import explib
TMP,OUT,REF,LIST,I0,N=sys.argv[-6:]; exec(open(LIST,encoding="utf-8").read()); I0,N=int(I0),int(N); explib.tint_=globals().get("tint",explib.tint_)
SK,XS=clean_skeleton(); explib.XS=XS; setup_cycles(); print("## scheme nodes",scheme_from_mesh(),"bones",len(SK.data.bones)); A=clips(REF)
def pose(a,f): return lambda: play(a,f)
def posed(): relaxed()
P=[lambda: play(None,1),posed,pose(A["walk"],4),pose(A["walk"],18),pose(A["run"],5),pose(A["run"],15),pose(A["samba"],120),pose(A["samba"],300),pose(A["samba"],450)]
import tempfile
def queue(items,lock,done):
    """several processes share one list: take the next one nobody has started"""
    os.makedirs(lock,exist_ok=True)
    for c in items:
        if done(c): continue
        try: os.mkdir(f"{lock}/{c['name'] if c else 'Common'}")
        except FileExistsError: continue
        yield c
for ch in queue(CH,TMP+"/lock",lambda c: os.path.exists(f"{OUT}/{c['name']}.glb")):
    t0=time.time(); nm=ch["name"]; wear(ch); objs=[]; info=[]; td=f"{TMP}/{nm}"; os.makedirs(td,exist_ok=True)
    for L in range(6):
        t1=time.time(); q=gather(L,f"{nm}_LOD{L}"); cv=covered(q); d,n=drop_hidden(q,P if L<4 else P[:3]); t2=time.time(); fill=unwrap(q,TEX[L]); t3=time.time(); im=bake(q,L,q.name,td); two=any(m.name.endswith(" 2s") for m in q.data.materials); tr=finish(q,body_mat(f"{nm}_LOD{L}",im,two))
        q.parent=SK; q.modifiers.new("Armature","ARMATURE").object=SK; objs.append(q); info.append(tr); print("##  ",q.name,"tris",tr,"covered",cv,"hidden",d,"of",n,"atlas",round(fill,2),"mats",[m.name for m in q.data.materials],"t",round(t2-t1,1),round(t3-t2,1),round(time.time()-t3,1),flush=True)
    export_glb(f"{TMP}/{nm}/{nm}.glb",[SK]+objs); os.replace(f"{TMP}/{nm}/{nm}.glb",f"{OUT}/{nm}.glb"); json.dump(dict(name=nm,tris=info),open(f"{TMP}/{nm}.json","w"))
    for q in objs:
        m=q.data; mt=[x for x in m.materials if x.name.startswith(nm)]; bpy.data.objects.remove(q); bpy.data.meshes.remove(m)
        for x in mt:
            ims=[n.image for n in x.node_tree.nodes if n.type=="TEX_IMAGE"]; bpy.data.materials.remove(x)
            for i in ims: bpy.data.images.remove(i)
    WD["show_lod"](-1); print("## exported",nm,round(os.path.getsize(f"{OUT}/{nm}.glb")/1e6,1),"MB",round(time.time()-t0,1),"s",flush=True)
print("## done")
