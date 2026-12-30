
import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); from wearlib import *
import numpy as np
SD,OUT=sys.argv[-2:]; exec(compile(open(SD+"/robot_wardrobe.py",encoding="utf-8").read(),"w","exec"),WD); WD["show_lod"](-1)
sh=G_("Detective shirt"); co=G_("Detective trench coat"); me=sh.data; n=len(me.vertices); K=me.shape_keys.key_blocks["under Detective trench coat"]
E=np.empty(len(me.edges)*2,int); me.edges.foreach_get("vertices",E); E=E.reshape(-1,2); deg=np.bincount(E.ravel(),minlength=n)
co0=np.empty(n*3); me.vertices.foreach_get("co",co0); co0=co0.reshape(-1,3); zone=(np.abs(co0[:,0])<.29)&(co0[:,2]>1.22)
from mathutils.kdtree import KDTree
NB=np.empty(n*3); me.vertices.foreach_get("normal",NB); NB=NB.reshape(-1,3)
rad=np.zeros((n,3)); arm=np.abs(co0[:,0])>.185
sz=np.array([rig.data.bones["mixamorig:LeftArm"].head_local.y,rig.data.bones["mixamorig:LeftArm"].head_local.z]); ty=co0[(np.abs(co0[:,0])<.15)&(co0[:,2]<1.4)&(co0[:,2]>1.25)][:,1]; ty=(ty.min()+ty.max())/2
rad[~arm]=np.c_[co0[~arm,0],co0[~arm,1]-ty,np.maximum(0,co0[~arm,2]-1.40)*2]; rad[arm]=np.c_[np.zeros(arm.sum()),co0[arm,1]-sz[0],co0[arm,2]-sz[1]]
sg=np.where((NB*rad).sum(1)>=0,1.,-1.); outer=sg>0; DIR=NB*sg[:,None]; print("## outer/inner",outer.sum(),(~outer).sum())
kd=KDTree(int(outer.sum())); oi=np.flatnonzero(outer)
for i in oi: kd.insert(co0[i],int(i))
kd.balance(); mate=np.array([i if outer[i] else kd.find(co0[i])[1] for i in range(n)]); mated=np.array([np.linalg.norm(co0[i]-co0[mate[i]]) for i in range(n)])<.012
zone&=outer&(co0[:,2]<1.500)
def tpose(): play(None,1)
def measure():
    need=np.zeros(n); rep={}
    for b in "ABCF":
        for pn,pf in(("T",tpose),("relaxed",relaxed)):
            pf(); dress("Detective",b*5); dg=bpy.context.evaluated_depsgraph_get(); ec=co.evaluated_get(dg); mc=ec.to_mesh(); T=BVHTree.FromPolygons([v.co.copy() for v in mc.vertices],[tuple(p.vertices) for p in mc.polygons]); ec.to_mesh_clear()
            es=sh.evaluated_get(dg); ms=es.to_mesh(); assert len(ms.vertices)==n; c=0
            for i in np.flatnonzero(zone):
                v=ms.vertices[i]; nn=v.normal
                if T.ray_cast(v.co+nn*.0002,nn,.035)[0] is not None: continue
                h=T.ray_cast(v.co-nn*.0002,-nn,.012)
                if h[0] is not None: need[i]=max(need[i],h[3]+.0055); c+=1
            es.to_mesh_clear(); rep[b+" "+pn]=c
    return need,rep
for it in range(4):
    need,rep=measure(); print("## poking points",rep)
    if it==3 or not need.any(): break
    if need.max()>.03: raise SystemExit("too far")
    d=need.copy()
    for _ in range(3): m=np.zeros(n); np.maximum.at(m,E[:,0],d[E[:,1]]); np.maximum.at(m,E[:,1],d[E[:,0]]); d=np.maximum(d,m*.8)
    for _ in range(3): a=np.zeros(n); np.add.at(a,E[:,0],d[E[:,1]]); np.add.at(a,E[:,1],d[E[:,0]]); d=np.maximum(need,.5*d+.5*a/np.maximum(deg,1))
    d=np.where(mated,np.maximum(d,d[mate]),d); print("## moved",int((d>.0005).sum()),"max mm",round(d.max()*1000,1))
    q=np.empty(n*3); K.data.foreach_get("co",q); N=DIR; K.data.foreach_set("co",(q.reshape(-1,3)-N.reshape(-1,3)*d[:,None]).ravel()); me.update(); sh.update_tag(); vl.update()
play(None,1); print("## shirt lods",WD["make_lods"](sh)); dress("Diva","FFFFF",(3,3,8,0,4,0,"FFFFF")); rig["voice"]=0.
bpy.ops.wm.save_as_mainfile(filepath=OUT,check_existing=False); print("## saved")
