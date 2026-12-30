
# adds the diva parts and clothes to a robot that is already built (G = its namespace)
import bpy, json
def add_scheme(G,ident,name,rows):
    """one more metal colour scheme: every scheme ramp gets one more step"""
    SCH,SCM,mats=G["SCH"],G["SCHEMES"],G["mats"]; SCM.append((ident,name)); n=len(SCM)
    for k,r in rows.items(): SCH[k].append(r)
    def fill(r,cols):
        e=r.color_ramp.elements
        while len(e)>1: e.remove(e[-1])
        e[0].position=0.; e[0].color=(*cols[0],1)
        for j,c in enumerate(cols[1:],1): e.new(j/n).color=(*c,1)
    for k,R in SCH.items():
        for nd in mats[k].node_tree.nodes:
            if nd.type!="VALTORGB": continue
            if nd.label=="scheme colour": fill(nd,[r[0] for r in R] if k!="cable" else R)
            elif nd.label=="worn edge": fill(nd,[r[1] for r in R])
            elif nd.label=="roughness, paint": fill(nd,[(r[2],r[3],0) for r in R])
    next(x for x in G["SG"].nodes if x.type=="MATH" and x.operation=="DIVIDE").inputs[1].default_value=float(n)
    G["rig"].id_properties_ui("scheme").update(items=[(i,t,"Metal colour scheme",j) for j,(i,t) in enumerate(SCM)])
    d="Metal colours of this part only. 0 = same as robot, "+", ".join(f"{j+1} = {t}" for j,(i,t) in enumerate(SCM))
    for o in G["OB"]: o.id_properties_ui("part_scheme").update(max=n,soft_max=n,description=d)
def diva_install(G,S):
    rd=lambda f:compile(open(S+"/"+f,encoding="utf-8").read(),f,"exec")
    rig=G["rig"]; vl=bpy.context.view_layer; bpy.context.window.scene=G["sc"]; keep={k:rig[k] for k in("face","jaw","hair","ears","torso","shoulders","arms","hips","legs")}
    lab={o["label"] for o in bpy.data.objects if "label" in o}
    if any(n.startswith("Diva") for n in lab): raise RuntimeError("already installed")
    s0=rig["scheme"]
    if not any(i=="ROSE" for i,_ in G["SCHEMES"]): add_scheme(G,"ROSE","Rose bronze",dict(shell=((.52,.25,.17),(.95,.66,.48),.24,0),shell2=((.155,.070,.085),(.66,.40,.32),.33,0),accent=((.88,.58,.22),(.98,.80,.46),.22,0),steel=((.60,.52,.52),(.82,.82,.81),.17,0),cable=(.30,.02,.09)))
    rig["scheme"]=s0
    n0=len(G["parts"]); NS=dict(G); exec(rd("diva_body.py"),NS); new=G["parts"][n0:]; obs=[]
    for q in new:
        obs.append(G["make"](q,False))
        if q.name.endswith(".L"): obs.append(G["make"](q,True))
    vl.update(); dg=vl.depsgraph; dg.update(); ms=[bpy.data.meshes.new_from_object(o.evaluated_get(dg),preserve_all_data_layers=True,depsgraph=dg) for o in obs]; P_=G["PFX"]; ref=G["OB"][0]
    slot={"Face":("face",3),"Jaw":("jaw",3),"Hair":("hair",4),"Shoulder":("shoulders",3),"UpperArm":("arms",3),"Forearm":("arms",3),"Thigh":("legs",3),"Shin":("legs",3),"Knee":("legs",3)}
    for o,m in zip(obs,ms):
        old=o.data; o.modifiers.clear(); o.data=m; nm=old.name; bpy.data.meshes.remove(old); m.name=nm; o.parent=rig; o.modifiers.new("Armature","ARMATURE").object=rig
        o["part_scheme"]=0; o.id_properties_ui("part_scheme").update_from(ref.id_properties_ui("part_scheme")); o["part_slot"],o["part_index"]=slot[o.name[len(P_):].split("_")[0]]
        z=next((z for z,pp in G["ZONE"] if o.name[len(P_):].startswith(pp)),None)
        if z: o["zone"]=z
    G["OB"]+=obs; print("## parts",len(obs),"tris",sum(sum(len(f.vertices)-2 for f in o.data.polygons) for o in obs))
    def enum(prop,items): rig.id_properties_ui(prop).update(items=[(n.upper().replace(" ","_"),n,"",i) for i,n in enumerate(items)])
    for k in("shoulders","arms","legs"): enum(k,["Standard","Heavy","Light","Diva","Feminine"])
    enum("face",["Calm","Raider","Lens","Diva"]); enum("jaw",["Grille","Tusk","Guard","Lips"]); enum("hair",["None","Slick","Cables","Panels","Waves"])
    for k,v in keep.items(): rig[k]=v
    # clothes
    GM=G["GARMENTS"]; m0=len(GM); NS=dict(G); NS["G_SC"],NS["G_OW"]=G["scalp"],G["ow"]; exec(rd("diva_clothes.py"),NS); add=GM[m0:]; np=G["np"]; uis=next(o for o in bpy.data.objects if o.get("label")=="Detective belt")
    for g_ in add:
        o=G["build"](g_); g_.ob=o; o["label"]=g_.label; o["slots"]=", ".join(g_.slots); o["covers"]=", ".join(g_.zones); o["replaces_body"]=bool(g_.rep and g_.zones); o["part_scheme"]=0
        for k in("slots","covers","replaces_body"): o.id_properties_ui(k).update_from(uis.id_properties_ui(k))
        print("## ",g_.label,"|",o["slots"],"| faces",len(o.data.polygons),"morphs",len(o.data.shape_keys.key_blocks)-1 if o.data.shape_keys else 0)
        g_.adj=np.array([(a,b) for f in g_.F for a,b in zip(f,f[1:]+f[:1])]); g_.T0={}
        if hasattr(g_,"S0"):
            bd={(a,b) for f in g_.S0[1] for a,b in zip(f,f[1:]+f[:1])}; g_.rim={a for a,b in bd if (b,a) not in bd}|{b for a,b in bd if (b,a) not in bd}; g_.rim2=g_.rim|{j for f in g_.S0[1] if any(i in g_.rim for i in f) for j in f}; g_.D0=g_.S0[2].D(g_.S0[0]) if g_.D0 is None else g_.D0
    d=json.loads(rig["outfits"]); d["Diva"]=NS["OUTFITS"]["Diva"]; rig["outfits"]=json.dumps(d)
    G["PAIRS"][:]=[(a,b) for b in GM if hasattr(b,"S0") for a in GM if (a in add or b in add) and a.layer<b.layer and not set(a.slots)&set(b.slots) and a.label!="Evening gown"]; G["ULOG"].clear(); print("## pairs",len(G["PAIRS"]))
def diva_finish(G,S):
    ns={}; exec(compile(open(S+"/swing_setup.py",encoding="utf-8").read(),"swing_setup.py","exec"),ns); ns["swing_setup"](G["rig"],ns["W_skirt"]); G["SWING"]=ns
    src=open(S+"/robot_wardrobe.py",encoding="utf-8").read(); t=bpy.data.texts["robot_wardrobe.py"]; t.clear(); t.write(src); t.current_line_index=0
    try: G["WD"]["unregister"]()
    except Exception: pass
    W={"__name__":"robot_wardrobe"}; exec(compile(src,"robot_wardrobe.py","exec"),W); W["register"](); W["link"](); G["WD"]=W

def seat_pin(G):
    """rests the feather pin on the surface of each hairstyle (shape keys 'hair 0..4', switched by the hair setting)"""
    V,np,BVH=G["V"],G["np"],G["BVHTree"]; o=next(x for x in bpy.data.objects if x.get("label")=="Diva feather pin"); me=o.data; q=G["scalp"](52,43,.046); n=G["ow"](q); H=V((0,0,1.555)); q=q+H
    up=(V((.1,.16,1))-n*V((.1,.16,1)).dot(n)).normalized(); s=n.cross(up)
    if me.shape_keys: o.shape_key_clear()
    P=np.empty(len(me.vertices)*3); me.vertices.foreach_get("co",P); o.shape_key_add(name="Basis",from_mix=False); out={}
    for h in range(5):
        L=[bpy.data.objects["MP_Cranium"]]+[x for x in bpy.data.objects if x.get("part_slot")=="hair" and x.get("part_index")==h]; v=[];f=[]
        for x in L: b=len(v); v+=[tuple(p.co+x.location) for p in x.data.vertices]; f+=[tuple(b+i for i in p.vertices) for p in x.data.polygons]
        T=BVH.FromPolygons(v,f); d=[]
        for i in range(-2,3):
            for j in range(-2,3):
                r=T.ray_cast(q+up*(.0065*i)+s*(.0065*j)+n*.10,-n,.25)
                if r[0] is not None: d.append((r[0]-q).dot(n))
        m=float(np.percentile(d,75))-.0035; out[h]=round(m,4); k=o.shape_key_add(name="hair %d"%h,from_mix=False); k.data.foreach_set("co",(P.reshape(-1,3)+np.array(n)*m).ravel())
    print("## pin",out)
def remake_part(G,S,file,name):
    """rebuild one body part from its source file and swap the mesh in place"""
    n0=len(G["parts"]); keep={k:dict(G[k]) for k in("FACES","JW","HR","EARS")}; NS=dict(G); C=lambda n,c=None: bpy.data.collections.get(G["PFX"]+n); NS["coll"]=C; NS["bs"]=lambda s,k,l:C(f"{s}_{k}_{l}")
    exec(compile(open(S+"/"+file,encoding="utf-8").read(),file,"exec"),NS); q=next(p for p in G["parts"][n0:] if p.name==name); del G["parts"][n0:]
    for k,v in keep.items(): G[k].clear(); G[k].update(v)
    o=G["make"](q,False); vl=bpy.context.view_layer; vl.update(); dg=vl.depsgraph; dg.update(); t=bpy.data.objects[G["PFX"]+name]; hid=o.visible_get()
    m=bpy.data.meshes.new_from_object(o.evaluated_get(dg),preserve_all_data_layers=True,depsgraph=dg); tmp=o.data; bpy.data.objects.remove(o); bpy.data.meshes.remove(tmp); old=t.data; nm=old.name; t.data=m; bpy.data.meshes.remove(old); m.name=nm; print("## remade",t.name,len(m.vertices),"groups",[g.name for g in t.vertex_groups],"shown while evaluated",hid)
