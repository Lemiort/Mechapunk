
import sys,os,json,struct,math
OUT,ANIM,TMP,LIST=sys.argv[1:5]
def glb(p):
    b=open(p,"rb").read(); assert b[:4]==b"glTF" and struct.unpack("<I",b[8:12])[0]==len(b),"length"; n=struct.unpack("<I",b[12:16])[0]; return json.loads(b[20:20+n]),b[28+n:]
err=[]; man={"skeleton_bones":None,"units":"metres, Y up, facing +Z","frame_rate":30,"characters":[],"common_animations":[]}; ref=None; tot=0; tr=[[] for _ in range(6)]
def names(j): return sorted(x["name"] for x in j["nodes"] if "mesh" not in x)
for f in sorted(os.listdir(OUT)):
    n=f[:-4]; p=f"{OUT}/{f}"; j,b=glb(p); tot+=os.path.getsize(p); ms={x["name"]:j["meshes"][x["mesh"]] for x in j["nodes"] if "mesh" in x}; lod=[]
    if sorted(ms)!=[f"{n}_LOD{i}" for i in range(6)]: err.append((n,"meshes",sorted(ms)))
    if len(j["skins"])!=1 or len(j["skins"][0]["joints"])!=158: err.append((n,"skin",len(j["skins"]),len(j["skins"][0]["joints"])))
    if j.get("animations"): err.append((n,"has animation"))
    ref=ref or names(j)
    if names(j)!=ref: err.append((n,"bone names"))
    for i in range(6):
        m=ms[f"{n}_LOD{i}"]; t=sum(j["accessors"][q["indices"]]["count"]//3 for q in m["primitives"]); lod.append(t); tr[i].append(t); A=[j["accessors"][q["attributes"]["POSITION"]] for q in m["primitives"]]; lo=min(a["min"][1] for a in A); hi=max(a["max"][1] for a in A)
        if not((-.03 if i<4 else -.045)<lo<.04 and 1.7<hi<2.05): err.append((n,i,"height",round(lo,3),round(hi,3)))
        for q in m["primitives"]:
            if not all(k in q["attributes"] for k in("NORMAL","TANGENT","TEXCOORD_0","JOINTS_0","WEIGHTS_0")): err.append((n,i,"attributes",list(q["attributes"])))
        if f"{n}_LOD{i}" not in {j["materials"][q["material"]]["name"] for q in m["primitives"]}: err.append((n,i,"material"))
    if lod!=sorted(lod,reverse=True): err.append((n,"lod order",lod))
    man["characters"].append(dict(name=n,file=f"Characters/{f}",triangles={f"LOD{i}":t for i,t in enumerate(lod)},animations=[]))
def anim(p):
    j,b=glb(p); a=j["animations"]
    if len(a)!=1: err.append((p,"animations",len(a)))
    if "meshes" in j and j["meshes"]: err.append((p,"mesh"))
    if names(j)!=ref: err.append((p,"bones",len(names(j))))
    d=max(j["accessors"][s["input"]]["max"][0] for s in a[0]["samplers"]); return dict(clip=a[0]["name"],seconds=round(d,3)),len({c["target"]["node"] for c in a[0]["channels"]})
for f in sorted(os.listdir(ANIM)): i,c=anim(f"{ANIM}/{f}"); man["common_animations"].append(dict(i,file=f"Animations/{f}")); print("## common",i,c,"bones moved"); tot+=os.path.getsize(f"{ANIM}/{f}")
man["skeleton_bones"]=158; man["lod_screen_height_px"]={"LOD0":870,"LOD1":400,"LOD2":175,"LOD3":80,"LOD4":50,"LOD5":14}; man["materials"]="<name>_LODn is the baked body; Eyes and Voice are separate so the game can set mood colour and speech light"
man["animations"]=man.pop("common_animations")
for a in man["animations"]: a["loop"]=a["clip"]!="Dance"
for c in man["characters"]: c.pop("animations"); c["body"]=c["name"].split("_")[2]; c["outfit"]=c["name"].split("_")[3]
json.dump(man,open(TMP+"/characters.json","w"),indent=1)
print("## characters",len(man["characters"]),"total MB",round(tot/1e6)); print("## tris",[(min(t),sum(t)//len(t),max(t)) for t in tr if t]); print("## errors",len(err),err[:25])
