# ================= OBJECTS, MORPHS, LINKS =================
cW=coll("Clothes",root)
def build(g_):
    P=np.vstack(g_.V); me=bpy.data.meshes.new(PFX+"Wear_"+g_.name); me.from_pydata([tuple(p) for p in P],[],g_.F); used=list(dict.fromkeys(g_.M))
    for m in used: me.materials.append(mats[m])
    me.polygons.foreach_set("material_index",[used.index(m) for m in g_.M]); me.uv_layers.new(name="UVMap").uv.foreach_set("vector",[c/TILE for f in g_.UV for q in f for c in q])
    me.color_attributes.new("Wear",'BYTE_COLOR','POINT').data.foreach_set("color",[0.,0.,0.,1.]*len(P))
    bm=bmesh.new(); bm.from_mesh(me)
    for f in bm.faces: f.smooth=True
    for e in bm.edges: e.smooth=not(len(e.link_faces)==2 and e.calc_face_angle(0)>radians(52))
    bm.to_mesh(me); bm.free(); o=bpy.data.objects.new(me.name,me); cW.objects.link(o)
    # weighted normals, baked
    w=o.modifiers.new("WN","WEIGHTED_NORMAL"); w.keep_sharp=True; bpy.context.view_layer.update(); ev=o.evaluated_get(bpy.context.evaluated_depsgraph_get()); em=ev.to_mesh(); cn=[tuple(c.vector) for c in em.corner_normals]; ev.to_mesh_clear(); o.modifiers.clear(); me.normals_split_custom_set(cn)
    base=0; groups={}
    for v,w_ in zip(g_.V,g_.W):
        tot=sum(w_.values())
        for k,a in w_.items():
            q=np.round(a/np.maximum(tot,1e-9)*100).astype(int)
            for u in np.unique(q):
                if u>0: groups.setdefault((k,int(u)),[]).extend((np.where(q==u)[0]+base).tolist())
        base+=len(v)
    for (k,u),idx in groups.items(): (o.vertex_groups.get(BN(k)) or o.vertex_groups.new(name=BN(k))).add(idx,u/100,'REPLACE')
    keys=sorted({k for K_ in g_.K for k in K_},key=lambda k:(list(SLOTK).index(k[0]),k[1]))
    if keys: o.shape_key_add(name="Basis",from_mix=False)
    for k in keys:
        d=np.vstack([K_.get(k,np.zeros_like(v)) for v,K_ in zip(g_.V,g_.K)]); s=o.shape_key_add(name=f"{k[0]} {dict(B='Heavy',C='Light',F='Feminine')[k[1]]}",from_mix=False); s.data.foreach_set("co",(P+d).ravel())
    o.parent=rig; a=o.modifiers.new("Armature","ARMATURE"); a.object=rig; return o
def enum(prop,items,default=0,desc=""):
    rig[prop]=default; rig.id_properties_ui(prop).update(items=[(n.upper().replace(" ","_"),n,"",i) for i,n in enumerate(items)],default=default,description=desc)
for k in [k for k in rig.keys() if k.startswith(("wear_","wear "))]: del rig[k]
for pr,ic in zip(SLOTK,("Torso build","Shoulder build","Arm build","Hip build","Leg build")): enum(pr,["Standard","Heavy","Light","Feminine"] if pr in("torso","hips") else ["Standard","Heavy","Light","Diva","Feminine"],0,ic+". Clothes adjust to it")
enum("face",["Calm","Raider","Lens"]); enum("jaw",["Grille","Tusk","Guard"]); enum("hair",["None","Slick","Cables","Panels"]); enum("ears",["Round","Blade"])
import json
WD={"__name__":"wardrobe"}; WTXT=open(DIR+"/robot_wardrobe.py",encoding="utf-8").read(); exec(compile(WTXT,"robot_wardrobe.py","exec"),WD)
for g_ in GARMENTS:
    o=build(g_); g_.ob=o; o["label"]=g_.label; o["slots"]=", ".join(g_.slots); o["covers"]=", ".join(g_.zones); o["replaces_body"]=bool(g_.rep and g_.zones); o["part_scheme"]=0
    o.id_properties_ui("slots").update(description="Slots it takes, separated by commas. Empty = accessory. Press Refresh links after editing"); o.id_properties_ui("covers").update(description="Body zones under it: "+", ".join(WD["ZONES"])); o.id_properties_ui("replaces_body").update(description="On: hides the robot parts under this garment. Off: worn over them")
    print(g_.label,"|",o["slots"],"| faces",len(o.data.polygons),"morphs",len(o.data.shape_keys.key_blocks)-1 if o.data.shape_keys else 0)
FIX=dict(torso=3,hips=3,shoulders=4,arms=4,legs=4)      # menu position of the feminine parts (3 is Diva for shoulders, arms, legs)
owner={}
for d_,pr in((FACES,"face"),(JW,"jaw")):
    for i,k in enumerate("ABC"):
        for o in d_[k].objects: owner[o.name]=(pr,i)
for o in EARS["B"].objects: owner[o.name]=("ears",1)
for i,k in enumerate("ABC"):
    for o in HR[k].objects: owner[o.name]=("hair",i+1)
    for pr,s in SLOTK.items():
        for o in BODY[s][k].objects: owner[o.name]=(pr,i)
for pr,s in SLOTK.items():
    for o in BODY[s]["F"].objects: owner[o.name]=(pr,FIX[pr])
for d_ in(FACES,JW,HR,EARS,*BODY.values()):
    for c in d_.values(): show(c,True)
for o in OB:
    for path in("hide_viewport","hide_render"): o.driver_remove(path)
    zn=next((z for z,pp in ZONE if o.name[len(PFX):].startswith(pp)),None)
    if zn: o["zone"]=zn
    if o.name in owner: o["part_slot"],o["part_index"]=owner[o.name]
for k in [k for k in rig.data.keys() if k.startswith("zone ")]: del rig.data[k]
rig["outfits"]=json.dumps(OUTFITS)
WD["link"]()
# ---------- layers: every garment tucks inside the ones worn over it ----------
TIGHT=("Netrunner bodysuit","Halter crop top","Thigh-high stockings","Fishnet stockings","Opera gloves","Platform boots","Street sneakers","Detective shoes")
def under(gi,go,quick=False):
    """how each point of gi must move to stay inside go, for the worst of the three full builds"""
    P=np.vstack(gi.V); cp,cf,cfit=go.S0; lo,hi=cp.min(0)-.05,cp.max(0)+.05; ix=np.where(((P>lo)&(P<hi)).all(1))[0]
    if quick: ix=ix[::7]
    if not len(ix): return None
    noarm=go.S0[2].a is None; aw=np.concatenate([sum((w.get(n,np.zeros(len(v))) for n in("LeftArm","RightArm","LeftForeArm","RightForeArm")),np.zeros(len(v))) for v,w in zip(gi.V,gi.W)]); cap=.07 if gi.hood or go.layer>=2 else .032
    if noarm: ix=ix[aw[ix]<.5]
    cd=go.D0; best=np.zeros_like(P); n0=len(P); gap=go.th+.0045; big=0
    for b in(None,"B","C","F"):
        q=cp+sum((v for k,v in cd.items() if k[1]==b),np.zeros_like(cp)); t=P+np.vstack([sum((v for k,v in K_.items() if k[1]==b),np.zeros_like(p_)) for p_,K_ in zip(gi.V,gi.K)])
        if (b,) not in go.T0: go.T0[(b,)]=(BVHTree.FromPolygons([tuple(p) for p in q],cf),vnorm(q,cf),q)
        T_,vn,q=go.T0[(b,)]; RIM=go.rim2; need=np.zeros(n0); nn=np.zeros_like(P)
        for i in ix:
            p=V(t[i]); h,_,fi,dist=T_.find_nearest(p,.07)
            if h is None: continue
            f=cf[fi]; w=[1/((V(q[j])-h).length+1e-5) for j in f]; m=sum((V(vn[j])*k for j,k in zip(f,w)),V((0,0,0))).normalized(); e=p-h; s_=e.dot(m)
            tg=(e-m*s_).length
            if tg<((.0015+.05*max(0,s_)) if any(j in RIM for j in f) else (.006+.55*abs(s_) if s_<.018 else .004+.22*s_)) and s_<cap: need[i]=max(0,s_+gap+(.007 if go.layer>=2 and .09<abs(p.x)<.25 and p.z>1.30 else 0.)); nn[i]=m
        big=max(big,need.max())
        if quick: continue
        d=-nn*need[:,None]; adj=gi.adj
        for _ in range(3):
            a=np.zeros_like(d); c=np.zeros(n0); np.add.at(a,adj[:,0],d[adj[:,1]]); np.add.at(c,adj[:,0],1); a/=np.maximum(c,1)[:,None]; k=(np.linalg.norm(a,axis=1)>np.linalg.norm(d,axis=1))[:,None]; d=np.where(k,a,d)
        # folds: look again from the new place and push the points that are still outside
        for _ in range(2):
            t2=t+d; e_=np.zeros_like(d)
            for i in ix:
                p=V(t2[i]); h,_n,fi,dist=T_.find_nearest(p,.05)
                if h is None: continue
                f=cf[fi]; m=sum((V(vn[j]) for j in f),V((0,0,0))).normalized(); s_=(p-h).dot(m)
                if s_>-gap*.75 and s_<.04 and not any(j in RIM for j in f): e_[i]=-m*(s_+gap)
            for _k in range(2):
                a=np.zeros_like(d); c=np.zeros(n0); np.add.at(a,adj[:,0],e_[adj[:,1]]); np.add.at(c,adj[:,0],1); a/=np.maximum(c,1)[:,None]; k=(np.linalg.norm(a,axis=1)>np.linalg.norm(e_,axis=1))[:,None]; e_=np.where(k,a,e_)
            d=d+e_
        k=(np.linalg.norm(d,axis=1)>np.linalg.norm(best,axis=1))[:,None]; best=np.where(k,d,best)
    if quick: return big
    if gi.label in TIGHT: l_=np.linalg.norm(best,axis=1); best=best*np.minimum(1,.010/np.maximum(l_,1e-9))[:,None]      # skin-tight: nowhere to go
    if gi.hood and go.collar:     # hoods and cowls fold down inside a standing collar
        x,y=P[:,0],P[:,1]-.016; r=np.hypot(x,y)+1e-9; l0=.080; r2=np.where(r>l0,l0+.012*(1-np.exp(-(r-l0)/.012)),r); k=ss(P[:,2],1.445,1.478)*(np.abs(x)<.16); q=((r2-r)*k)/r
        best=best*(1-k)[:,None]+np.stack([x*q,y*q,np.zeros(n0)],1)
    return best
for g_ in GARMENTS:
    g_.adj=np.array([(a,b) for f in g_.F for a,b in zip(f,f[1:]+f[:1])]); g_.T0={}
    if hasattr(g_,"S0"):
        bd={(a,b) for f in g_.S0[1] for a,b in zip(f,f[1:]+f[:1])}; g_.rim={a for a,b in bd if (b,a) not in bd}|{b for a,b in bd if (b,a) not in bd}
        g_.rim2=g_.rim|{j for f in g_.S0[1] if any(i in g_.rim for i in f) for j in f}
    if hasattr(g_,"S0"): g_.D0=g_.S0[2].D(g_.S0[0]) if g_.D0 is None else g_.D0
PAIRS=[(a,b) for b in GARMENTS if hasattr(b,"S0") for a in GARMENTS if a.layer<b.layer and not set(a.slots)&set(b.slots)]; NPAIR=len(PAIRS); ULOG=[]
def under_step(sec=25):
    """works through the garment pairs for some seconds; returns how many are left"""
    import time
    t=time.time()
    while PAIRS and time.time()-t<sec:
        a,b=PAIRS.pop(0); m=under(a,b,True)
        if m is None or (m<.0012 and not(a.hood and b.collar)): continue
        d=under(a,b); o=a.ob; P=np.vstack(a.V)
        if not o.data.shape_keys: o.shape_key_add(name="Basis",from_mix=False)
        s=o.shape_key_add(name="under "+b.label,from_mix=False); s.data.foreach_set("co",(P+d).ravel()); ULOG.append((a.label,b.label,round(float(np.linalg.norm(d,axis=1).max()),3)))
    if not PAIRS: WD["link"]()
    return len(PAIRS)
def pick(face="A",jaw="A",hair=None,body="AAAAA",ears=0):
    rig["ears"]=ears; rig["face"]="ABC".index(face); rig["jaw"]="ABC".index(jaw); rig["hair"]=0 if not hair else 1+"ABC".index(hair)
    for pr,b in zip(SLOTK,body): rig[pr]="ABC".index(b)
    WD["refresh"]()
def wear(*names): WD["wear_only"](names)
def outfit(n): WD["wear_only"](OUTFITS[n])
pick(); wear()
for n in("robot_add_clothes.py",):
    if bpy.data.texts.get(n): bpy.data.texts.remove(bpy.data.texts[n])
tx=bpy.data.texts.get("robot_wardrobe.py") or bpy.data.texts.new("robot_wardrobe.py"); tx.clear(); tx.write(WTXT); tx.use_module=True; tx.current_line_index=0
print("pairs",NPAIR)
