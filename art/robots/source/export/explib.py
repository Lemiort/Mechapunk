
# export of complete robots: one mesh per level of detail, baked textures, clean skeleton
import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); from wearlib import *
import numpy as np, math, time
from slim import skirt_hem,slim,leg_weight
from mathutils import Matrix
OUTF=json.loads(rig["outfits"]); tint_=lambda s: None
TEX=(2048,1024,512,256,128,64); EMAX=7.
def clean_skeleton():
    """copy of the skeleton with only the bones that move something, no constraints or drivers"""
    d=rig.data.copy(); d.name="RobotSkeleton"; d.animation_data_clear(); a=bpy.data.objects.new("RobotSkeleton",d)
    for k in list(d.keys()): del d[k]
    s=bpy.data.scenes.new("export"); s.collection.objects.link(a); bpy.context.window.scene=s; bpy.context.view_layer.objects.active=a; a.select_set(True)
    d.pose_position='POSE'
    for c in d.collections_all: c.is_visible=True
    bpy.ops.object.mode_set(mode='EDIT')
    for b in list(d.edit_bones):
        if not b.use_deform and b.name!="root": d.edit_bones.remove(b)
    bpy.ops.object.mode_set(mode='OBJECT'); bpy.context.window.scene=sc
    for c in list(d.collections): d.collections.remove(c)
    return a,s
def wear(ch):
    for s,x in zip(SL,ch["body"]): rig[s]=bidx(s,x)
    for k in("face","jaw","hair","ears","scheme"): rig[k]=ch[k]
    rig["mood"]=0; rig["voice"]=0.
    for o in WD["lod_objects"](): o["part_scheme"]=0
    for n,v in ch.get("parts",{}).items(): bpy.data.objects[n]["part_scheme"]=v
    tint_(ch.get("tint",{})); WD["wear_only"](ch["wear"]); vl.update(); got={o["label"] for o in WD["garments"]() if WD["worn"](o)}; assert got==set(ch["wear"]),(ch["name"],set(ch["wear"])-got)
def gather(L,name):
    """the visible parts at one level of detail as a single mesh in the rest pose"""
    global SRC; SRC=[]; WD["show_lod"](L); play(None,1); hm=skirt_hem(WD,rig,vl,bpy); sk={o.name for o in WD["swing_garments"]()}; rig.data.pose_position='REST'; vl.update(); dg=bpy.context.evaluated_depsgraph_get(); new=[]
    for o in WD["lod_objects"]():
        if not o.visible_get() or not len(o.data.polygons): continue
        e=o.evaluated_get(dg); m=bpy.data.meshes.new_from_object(e,preserve_all_data_layers=True,depsgraph=dg)
        if not len(m.polygons): bpy.data.meshes.remove(m); continue
        m.transform(rig.matrix_world.inverted()@e.matrix_world)
        if hm and o.name not in sk:
            lw=leg_weight(o)
            if lw is not None and lw.max()>.3 and len(lw)==len(m.vertices): P=np.empty(len(lw)*3); m.vertices.foreach_get("co",P); m.vertices.foreach_set("co",slim(P.reshape(-1,3),lw,*hm).ravel()); m.update()
        at=m.attributes.new("part_scheme",'INT','FACE'); at.data.foreach_set("value",np.full(len(m.polygons),int(o.get("part_scheme",0)),np.int32))
        lab=o.get("label") if o.name.startswith("MP_Wear") else None; at=m.attributes.new("src",'INT','FACE'); at.data.foreach_set("value",np.full(len(m.polygons),len(SRC),np.int32)); SRC.append(("swing" if o.name in sk else "cloth" if lab else "body",o.name))
        for a_ in [u for u in m.uv_layers if u.name!="UVMap"]: m.uv_layers.remove(a_)
        q=bpy.data.objects.new(name,m); XS.collection.objects.link(q)
        for g in o.vertex_groups: q.vertex_groups.new(name=g.name)
        if False:                       # short skirts follow the shared cloth movement a little less
            hip=q.vertex_groups["mixamorig:Hips"].index if "mixamorig:Hips" in q.vertex_groups else q.vertex_groups.new(name="mixamorig:Hips").index; sg={g.index for g in q.vertex_groups if g.name.startswith("SWG_")}
            for vx in m.vertices:
                t_=0.
                for g in vx.groups:
                    if g.group in sg: t_+=g.weight*.4; g.weight*=.6
                if t_: q.vertex_groups[hip].add([vx.index],t_,'ADD')
        new.append(q)
    rig.data.pose_position='POSE'
    bpy.context.window.scene=XS; bpy.ops.object.select_all(action='DESELECT')
    for q in new: q.select_set(True)
    XS.view_layers[0].objects.active=new[0]; bpy.ops.object.join(); q=bpy.context.view_layer.objects.active; q.name=name; q.data.name=name
    bpy.context.window.scene=sc; return q
RAYS=None
def rays():
    global RAYS
    if RAYS is None:
        n=48; i=np.arange(n)+.5; z=1-i/n*.94; r=np.sqrt(1-z*z); p=np.pi*(1+5**.5)*i; RAYS=np.stack([r*np.cos(p),r*np.sin(p),z],1)
        RAYS=RAYS[np.argsort([(k*19)%n for k in range(n)])]
    return RAYS
CLEARM=("ClearPVC","VisorGlass","Fishnet")
def drop_hidden(q,poses):
    """removes faces that cannot be seen from outside in any of the poses"""
    m=q.data; me=[x.name if x else "" for x in m.materials]; n=len(m.polygons); mi=np.empty(n,int); m.polygons.foreach_get("material_index",mi)
    clear=np.array([any(c in x for c in CLEARM) for x in me])[mi]; two=np.array([x.endswith(" 2s") or any(c in x for c in CLEARM) for x in me])[mi]
    hid=np.ones(n,bool); hid[clear]=False; md=q.modifiers.new("Armature","ARMATURE"); md.object=rig; R=rays()
    lt=[tuple(p.vertices) for p in m.polygons]; occ=[lt[i] for i in np.flatnonzero(~clear)]
    sc.collection.objects.link(q)
    for ps in poses:
        ps(); vl.update(); dg=bpy.context.evaluated_depsgraph_get(); e=q.evaluated_get(dg); t=e.to_mesh(); V=np.empty(len(t.vertices)*3); t.vertices.foreach_get("co",V); V=V.reshape(-1,3); T=BVHTree.FromPolygons(V.tolist(),occ)
        C=np.empty(n*3); t.polygons.foreach_get("center",C); C=C.reshape(-1,3); N=np.empty(n*3); t.polygons.foreach_get("normal",N); N=N.reshape(-1,3); e.to_mesh_clear()
        cast=T.ray_cast
        for i in np.flatnonzero(hid):
            for sg in((1,-1) if two[i] else (1,)):
                w=Vector(N[i]*sg)
                if w.length<.5: continue
                u=w.orthogonal().normalized(); v=w.cross(u); c=Vector(C[i])+w*.0004
                for a,b,z in R:
                    if cast(c,u*a+v*b+w*z,1.5)[0] is None: hid[i]=False; break
                if not hid[i]: break
    play(None,1); sc.collection.objects.unlink(q); q.modifiers.clear()
    # keep a border of faces next to the visible ones
    keepv=np.zeros(len(m.vertices),bool)
    for i in np.flatnonzero(~hid): keepv[list(lt[i])]=True
    hid=np.array([h and not any(keepv[j] for j in f) for h,f in zip(hid,lt)])
    import bmesh; bm=bmesh.new(); bm.from_mesh(m); bm.faces.ensure_lookup_table(); bmesh.ops.delete(bm,geom=[bm.faces[i] for i in np.flatnonzero(hid)],context='FACES'); bm.to_mesh(m); bm.free(); return int(hid.sum()),n
def covered(q):
    """faces of the robot and of inner clothes that lie under other, close fitting clothes in the rest pose; they can only ever poke through"""
    from mathutils.kdtree import KDTree
    m=q.data; n=len(m.polygons); src=np.empty(n,np.int32); m.attributes["src"].data.foreach_get("value",src); kind=np.array([k for k,_ in SRC])[src]; me=[x.name if x else "" for x in m.materials]; mi=np.empty(n,int); m.polygons.foreach_get("material_index",mi)
    clear=np.array([any(c in x for c in CLEARM) for x in me])[mi]; lt=[tuple(p.vertices) for p in m.polygons]; idx=np.flatnonzero(~clear&(kind!="swing")); T=BVHTree.FromPolygons([v.co[:] for v in m.vertices],[lt[i] for i in idx])
    C=np.empty(n*3); m.polygons.foreach_get("center",C); C=C.reshape(-1,3); N=np.empty(n*3); m.polygons.foreach_get("normal",N); N=N.reshape(-1,3); A=np.empty(n); m.polygons.foreach_get("area",A); R=rays(); cov=np.zeros(n,bool); seen=np.zeros(n,bool)
    for i in idx:
        w=Vector(N[i]); 
        if w.length<.5: continue
        u=w.orthogonal().normalized(); v=w.cross(u); c=Vector(C[i])+w*.0004; g=o_=0; op=False
        for a,b,z in R:
            h=T.ray_cast(c,u*a+v*b+w*z,1.5)[2]
            if h is None: o_+=1; op=o_>1
            else: k=idx[h]; g+=kind[k]=="cloth" and src[k]!=src[i]
            if op: break
        seen[i]=op; cov[i]=not op and g>=(8 if kind[i]=="body" else 20)
    # lining that ended up outside the cloth it belongs to: open space behind it, closed in front
    out_=np.zeros(n,bool); two=np.array([x.endswith(" 2s") for x in me])[mi]
    for i in idx:
        if kind[i]!="cloth" or two[i]: continue
        w=Vector(N[i])
        if w.length<.5 or T.ray_cast(Vector(C[i])-w*.0004,-w,1.5)[0] is not None: continue
        u=w.orthogonal().normalized(); v=w.cross(u); c=Vector(C[i])+w*.0004; out_[i]=sum(T.ray_cast(c,u*a+v*b+w*z,1.5)[0] is None for a,b,z in R)<=7
    # small joints that are nearly all covered go completely
    par=np.arange(len(m.vertices))
    def find(x):
        while par[x]!=x: par[x]=par[par[x]]; x=par[x]
        return x
    for f in lt:
        r=find(f[0])
        for k in f[1:]: par[find(k)]=r
    comp=np.array([find(f[0]) for f in lt]); body=kind=="body"; _,ci=np.unique(comp,return_inverse=True); tot=np.bincount(ci,A); vis=np.bincount(ci,A*seen); al=(vis/np.maximum(tot,1e-12)<.08)[ci]&body&(np.bincount(ci,A*cov)/np.maximum(tot,1e-12)>.35)[ci]; seen&=~al
    grp=np.where(body,-1,src)
    for g in np.unique(grp[cov]):
        s=np.flatnonzero(seen&(grp==g))
        if not len(s): continue
        kd=KDTree(len(s)); [kd.insert(C[i],j) for j,i in enumerate(s)]; kd.balance()
        for i in np.flatnonzero(cov&(grp==g)):
            if kd.find(C[i])[2]<.03: cov[i]=False
    cov|=al&(np.bincount(ci,A*seen)[ci]==0); cov|=out_
    import bmesh; bm=bmesh.new(); bm.from_mesh(m); bm.faces.ensure_lookup_table(); bmesh.ops.delete(bm,geom=[bm.faces[i] for i in np.flatnonzero(cov)],context='FACES'); bm.to_mesh(m); bm.free(); return int(cov.sum())
def unwrap(q,size):
    m=q.data; m.uv_layers["UVMap"].active_render=True; a=m.uv_layers.new(name="Atlas"); m.uv_layers.active=a; bpy.context.window.scene=XS; bpy.ops.object.select_all(action='DESELECT'); q.select_set(True); XS.view_layers[0].objects.active=q
    bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.mesh.quads_convert_to_tris(); bpy.ops.uv.smart_project(angle_limit=math.radians(66),island_margin=0,area_weight=0.,correct_aspect=True,scale_to_bounds=False); bpy.ops.uv.select_all(action='SELECT')
    bpy.ops.uv.average_islands_scale(); bpy.ops.uv.pack_islands(rotate=True,shape_method='CONCAVE' if size>128 else 'AABB',margin_method='FRACTION',margin={2048:.0012,1024:.002,512:.003}.get(size,.004)); bpy.ops.object.mode_set(mode='OBJECT'); bpy.context.window.scene=sc
    U=np.empty(len(m.loops)*2); m.uv_layers["Atlas"].uv.foreach_get("vector",U); U=U.reshape(-1,2); t=U.reshape(-1,3,2) if len(m.loops)==3*len(m.polygons) else None
    return float(np.abs(np.cross(t[:,1]-t[:,0],t[:,2]-t[:,0])).sum()/2) if t is not None else -1
PREP={}
def prep(m):
    """adds plain emission outputs for every texture we need"""
    if m.name in PREP: return PREP[m.name]
    nt=m.node_tree; b=next(n for n in nt.nodes if n.type=="BSDF_PRINCIPLED"); out=next(n for n in nt.nodes if n.type=="OUTPUT_MATERIAL" and n.is_active_output); E={}
    def src(n): i=b.inputs[n]; return i.links[0].from_socket if i.is_linked else None
    def em(k): e=nt.nodes.new("ShaderNodeEmission"); E[k]=e; return e
    e=em("base"); s=src("Base Color")
    if s: nt.links.new(s,e.inputs[0])
    else: e.inputs[0].default_value=b.inputs["Base Color"].default_value
    e=em("rm"); c=nt.nodes.new("ShaderNodeCombineColor"); c.inputs[0].default_value=1; nt.links.new(c.outputs[0],e.inputs[0])
    for n,i in(("Roughness",1),("Metallic",2)):
        s=src(n)
        if s: nt.links.new(s,c.inputs[i])
        else: c.inputs[i].default_value=b.inputs[n].default_value
    e=em("emit"); s=src("Emission Color"); e.inputs[1].default_value=b.inputs["Emission Strength"].default_value/EMAX
    if s: nt.links.new(s,e.inputs[0])
    else: e.inputs[0].default_value=b.inputs["Emission Color"].default_value
    t=nt.nodes.new("ShaderNodeTexImage"); PREP[m.name]=(nt,b,out,E,t); return PREP[m.name]
def scheme_from_mesh():
    n=0
    for g in bpy.data.node_groups:
        for nd in g.nodes:
            if nd.type=="ATTRIBUTE" and nd.attribute_name.strip('[]"')=="part_scheme": nd.attribute_name="part_scheme"; nd.attribute_type='GEOMETRY'; n+=1
    for m in bpy.data.materials:
        if m.node_tree:
            for nd in m.node_tree.nodes:
                if nd.type=="ATTRIBUTE" and nd.attribute_name.strip('[]"')=="part_scheme": nd.attribute_name="part_scheme"; nd.attribute_type='GEOMETRY'; n+=1
    return n
def setup_cycles():
    pr=bpy.context.preferences.addons["cycles"].preferences; pr.compute_device_type="OPTIX"; pr.get_devices()
    for d in pr.devices: d.use=d.type=="OPTIX"
    XS.render.engine="CYCLES"; XS.cycles.device="GPU"; XS.cycles.samples=1; XS.cycles.use_denoising=False; XS.cycles.use_adaptive_sampling=False; XS.world=bpy.data.worlds.new("w")
    XS.view_settings.view_transform='Standard'
def bake(q,L,name,tdir):
    size=TEX[L]; ms=[m for m in q.data.materials if m]; pre=[prep(m) for m in ms]; two_={m.node_tree:m.name.endswith(" 2s") for m in ms}; bpy.context.window.scene=XS; bpy.ops.object.select_all(action='DESELECT'); q.hide_render=False; q.select_set(True); XS.view_layers[0].objects.active=q
    others=[o for o in XS.objects if o!=q and o.type=="MESH"]
    for o in others: o.hide_render=True
    for nt,b,out,E,t in pre:
        if not b.inputs["Emission Color"].is_linked: E["emit"].inputs[0].default_value=b.inputs["Emission Color"].default_value
    B=XS.render.bake; B.margin=max(2,size//256); B.margin_type='EXTEND'; B.use_clear=True; B.use_selected_to_active=False; files={}
    def one(kind,key,srgb,samples=1):
        im=bpy.data.images.new(f"{name}_{key}",size,size,alpha=False,float_buffer=False); im.colorspace_settings.name="sRGB" if srgb else "Non-Color"
        for nt,b,out,E,t in pre:
            t.image=im; nt.nodes.active=t; nt.links.new((E[key] if kind=="EMIT" else b).outputs[0],out.inputs[0])
            if kind=="AO" and not two_[nt]:
                if "mx" not in E: E["mx"]=nt.nodes.new("ShaderNodeMixShader"); tr=nt.nodes.new("ShaderNodeBsdfTransparent"); ge=nt.nodes.new("ShaderNodeNewGeometry"); df=nt.nodes.new("ShaderNodeBsdfDiffuse"); nt.links.new(ge.outputs["Backfacing"],E["mx"].inputs[0]); nt.links.new(df.outputs[0],E["mx"].inputs[1]); nt.links.new(tr.outputs[0],E["mx"].inputs[2])
                nt.links.new(E["mx"].outputs[0],out.inputs[0])
        XS.cycles.samples=samples
        if kind=="NORMAL": bpy.ops.object.bake(type="NORMAL",normal_space="TANGENT")
        else: bpy.ops.object.bake(type=kind)
        return im
    im={"base":one("EMIT","base",True),"rm":one("EMIT","rm",False),"emit":one("EMIT","emit",True),"normal":one("NORMAL","normal",False,4)}
    ao=one("AO","ao",False,48) if L<3 else None
    px=np.empty(size*size*4,np.float32); im["rm"].pixels.foreach_get(px); 
    if ao is not None: a=np.empty(size*size*4,np.float32); ao.pixels.foreach_get(a); px[0::4]=np.clip(a[0::4]*1.15,.5,1); bpy.data.images.remove(ao)
    else: px[0::4]=1
    im["rm"].pixels.foreach_set(px); im["emit"].pixels.foreach_get(px); glow=float(px.reshape(-1,4)[:,:3].max())>.02
    if not glow: bpy.data.images.remove(im.pop("emit"))
    for k,i in list(im.items()):
        f=f"{tdir}/{name}_{ {'base':'BaseColor','rm':'ORM','emit':'Emissive','normal':'Normal'}[k] }.jpg"; i.filepath_raw=f; i.file_format='JPEG'; i.save(quality=93 if k=="normal" else 90); cs=i.colorspace_settings.name; bpy.data.images.remove(i); n=bpy.data.images.load(f); n.colorspace_settings.name=cs; files[k]=n
    for nt,b,out,E,t in pre: nt.links.new(b.outputs[0],out.inputs[0]); t.image=None
    for o in others: o.hide_render=False
    bpy.context.window.scene=sc; return files
def gltf_out():
    g=bpy.data.node_groups.get("glTF Material Output")
    if not g: g=bpy.data.node_groups.new("glTF Material Output","ShaderNodeTree"); g.interface.new_socket("Occlusion",in_out='INPUT',socket_type='NodeSocketFloat'); g.nodes.new("NodeGroupInput")
    return g
def body_mat(name,im,two):
    m=bpy.data.materials.new(name); m.use_nodes=True; nt=m.node_tree; b=next(n for n in nt.nodes if n.type=="BSDF_PRINCIPLED"); m.use_backface_culling=not two; T={}
    for k,i in im.items(): t=nt.nodes.new("ShaderNodeTexImage"); t.image=i; T[k]=t
    nt.links.new(T["base"].outputs[0],b.inputs["Base Color"]); s=nt.nodes.new("ShaderNodeSeparateColor"); nt.links.new(T["rm"].outputs[0],s.inputs[0]); nt.links.new(s.outputs[1],b.inputs["Roughness"]); nt.links.new(s.outputs[2],b.inputs["Metallic"])
    n=nt.nodes.new("ShaderNodeNormalMap"); nt.links.new(T["normal"].outputs[0],n.inputs["Color"]); nt.links.new(n.outputs[0],b.inputs["Normal"])
    o=nt.nodes.new("ShaderNodeGroup"); o.node_tree=gltf_out(); nt.links.new(s.outputs[0],o.inputs[0])
    if "emit" in T: nt.links.new(T["emit"].outputs[0],b.inputs["Emission Color"]); b.inputs["Emission Strength"].default_value=EMAX
    return m
def flat(name,col,rough,metal=0.,emit=None,strength=0.,alpha=1.):
    m=bpy.data.materials.get(name)
    if m: return m
    m=bpy.data.materials.new(name); m.use_nodes=True; b=next(n for n in m.node_tree.nodes if n.type=="BSDF_PRINCIPLED"); b.inputs["Base Color"].default_value=(*col,1); b.inputs["Roughness"].default_value=rough; b.inputs["Metallic"].default_value=metal; b.inputs["Alpha"].default_value=alpha
    if emit: b.inputs["Emission Color"].default_value=(*emit,1); b.inputs["Emission Strength"].default_value=strength
    m.use_backface_culling=alpha==1.
    if alpha<1: m.surface_render_method='BLENDED'
    return m
def finish(q,mat):
    """swaps the working materials for the exported ones"""
    m=q.data; old=[x.name if x else "" for x in m.materials]; mi=np.empty(len(m.polygons),np.int32); m.polygons.foreach_get("material_index",mi); new=[mat]; mp=[]
    for x in old:
        r=mat
        if x.startswith("MP_Eyes"): r=flat("Eyes",(.0,.05,.045),.3,0,(.0,.75,.62),3.2)
        elif x.startswith("MP_Voice"): r=flat("Voice",(.012,.013,.015),.35)
        elif "ClearPVC" in x: r=flat("ClearPlastic",(.50,.72,.80),.10,0,None,0,.17)
        elif "VisorGlass" in x: r=flat("VisorGlass",(.10,.55,.75),.10,0,(.05,.55,.85),1.1,.55)
        if r not in new: new.append(r)
        mp.append(new.index(r))
    mi=np.array(mp,np.int32)[mi]; m.materials.clear()
    for x in new: m.materials.append(x)
    m.polygons.foreach_set("material_index",mi); m.uv_layers.remove(m.uv_layers["UVMap"]); m.uv_layers["Atlas"].active_render=True; m.uv_layers["Atlas"].name="UVMap"
    for a in [a.name for a in m.attributes if a.name in("part_scheme","Wear","src")]: m.attributes.remove(m.attributes[a])
    used={g.group for v in m.vertices for g in v.groups if g.weight>0}
    for g in [g for g in q.vertex_groups if g.index not in used]: q.vertex_groups.remove(g)
    return len(m.polygons)
def export_glb(path,objs,anim=False,**k):
    bpy.context.window.scene=XS; bpy.ops.object.select_all(action='DESELECT')
    for o in objs: o.hide_set(False); o.select_set(True)
    XS.view_layers[0].objects.active=objs[0]
    bpy.ops.export_scene.gltf(filepath=path,export_format='GLB',use_selection=True,use_active_scene=True,export_yup=True,export_animations=anim,export_skins=True,export_morph=False,export_tangents=not anim,export_image_format='AUTO',export_extras=False,export_influence_nb=4,**k)
    bpy.context.window.scene=sc
