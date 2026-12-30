
# newer cloth swing for the exports: more room above a lifted thigh, less smoothing of fast moves
def patch_swing(WD,sd,room=.035,soft=1.):
    s=open(sd+"/swing_bake.py",encoding="utf-8").read(); s=s[:s.index("class MP_OT_swing_bake")]
    def rp(a,b):
        nonlocal s
        assert s.count(a)==1,(s.count(a),a); s=s.replace(a,b)
    rp('            out.append((d, n, rr))','            if i % 3 == 0: rr = rr + ROOM * min(1., 1.25 * float(np.hypot(D[0], D[1])) / max(1e-6, float(np.linalg.norm(D)))) * np.clip(t * 6, 0, 1)\n            out.append((d, n, rr))')
    rp('w = (.06, .24, .40, .24, .06)','w = SOFTW')
    a=.40+.6*(1-soft); r=(1-a)/2; WD["ROOM"]=room; WD["SOFTW"]=(r*.2,r*.8,a,r*.8,r*.2); exec(compile(s,"swing_new","exec"),WD)
HITBY={}
def poke(WD,sc,vl,rig,BVH,np,Vector,frames):
    """share of rays towards the hips that meet a leg before the skirt"""
    import bpy,math; tot=bad=0; worst=(0,0); per={}
    sw={WD["lod_full"](o).name if 0 else o.name for o in WD["swing_garments"]()}
    for f in frames:
        sc.frame_set(f); vl.update(); dg=bpy.context.evaluated_depsgraph_get(); cl=[];leg=[];ln=[]; nb=0
        for o in sc.objects:
            if o.type!="MESH" or not o.visible_get() or o.parent!=rig: continue
            isS=o.name in sw; 
            if not isS:
                nm={g.name for g in o.vertex_groups}
                if not any(n.endswith(("UpLeg","LeftLeg","RightLeg","Hips")) for n in nm) or any("Arm" in n or "Hand" in n for n in nm): continue
            e=o.evaluated_get(dg); m=e.to_mesh(); V=[e.matrix_world@v.co for v in m.vertices]; P=[tuple(p.vertices) for p in m.polygons]; e.to_mesh_clear()
            if P: (cl if isS else leg).append(BVH.FromPolygons(V,P)); (None if isS else ln.append(o.name))
        h=rig.matrix_world@rig.pose.bones["mixamorig:Hips"].head
        for z in np.arange(-.42,.06,.03):
            for a in np.arange(0,360,7.5):
                d=Vector((math.sin(math.radians(a)),-math.cos(math.radians(a)),0)); o=h+d*.9+Vector((0,0,z)); s=min((q[3] for q in (t.ray_cast(o,-d,.9) for t in cl) if q[0]),default=None)
                if s is None: continue
                l,wh=min(((q[3],i) for i,q in ((i,t.ray_cast(o,-d,.9)) for i,t in enumerate(leg)) if q[0]),default=(9,0)); tot+=1
                if l<s-.001 and s-l<.10: bad+=1; nb+=1; HITBY[ln[wh]]=HITBY.get(ln[wh],0)+1
        per[f]=nb
    return bad,tot,per
