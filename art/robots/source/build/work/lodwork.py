
import bpy,sys,json,time,traceback
SD,OUT,k,n,only=sys.argv[-5:]; k=int(k); n=int(n); W={"__name__":"w"}; exec(compile(open(SD+"/robot_wardrobe.py",encoding="utf-8").read(),"wd","exec"),W)
obs=sorted(W["lod_objects"](),key=lambda o:(-len(o.data.polygons),o.name))
if only!="-": obs=[o for o in obs if o.name in only.split(",")]
res={}; ms=set()
for i,o in enumerate(obs):
    if i%n!=k: continue
    t=time.time()
    try: fx=W["fix_inside_out"](o.data); fx and print("## turned",o.name,fx,"of",len(o.data.polygons)); res[o.name]=W["make_lods"](o)
    except Exception: print("## FAIL",o.name,traceback.format_exc()[-700:]); continue
    print("##",o.name,res[o.name],round(time.time()-t,1),flush=True)
    for L in range(len(W["LOD_LEVELS"])):
        m=o["lod %d"%L]; m["mats"]=json.dumps([x.name if x else None for x in m.materials]); m["owner"]=o.name; m["level"]=L
        for j in range(len(m.materials)): m.materials[j]=None
        ms.add(m)
bpy.data.libraries.write(OUT+f"/lods_{k}.blend",ms,fake_user=True,compress=False); json.dump(res,open(OUT+f"/lods_{k}.json","w")); print("## wrote",len(ms))
