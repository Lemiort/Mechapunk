
import bpy,sys,traceback,time
S=sys.argv[-1]; G={"DIR":S,"__name__":"robot"}; t=time.time()
def run(f): exec(compile(open(S+"/"+f,encoding="utf-8").read(),f,"exec"),G)
try:
    run("robot_body.py"); bpy.app.driver_namespace["robot"]=G; run("robot_clothes.py"); G["PAIRS"].clear(); G["WD"]["link"](); print("## base",round(time.time()-t,1))
    ns={}; exec(open(S+"/swing_setup.py",encoding="utf-8").read(),ns); ns["swing_setup"](G["rig"],ns["W_skirt"])
    exec(open(S+"/diva_install.py",encoding="utf-8").read(),G); G["diva_install"](G,S)
    if "quick" not in sys.argv:
        while G["under_step"](30): pass
    print("## under",round(time.time()-t,1),len(G["ULOG"]),[u for u in G["ULOG"] if u[2]>.03]); G["PAIRS"].clear(); G["seat_pin"](G); G["diva_finish"](G,S)
    tx=bpy.data.texts.new("mixamo_import.py"); tx.write(open(S+"/mixamo_import.py",encoding="utf-8").read())
    exec(open(S+"/work/chk_mesh.py").read(),{"bpy":bpy}) if False else None
    bpy.context.window.scene=G["sc"]; bpy.ops.wm.save_as_mainfile(filepath=S+"/work/diva_rig.blend",check_existing=False)
    print("## saved",round(time.time()-t,1))
except Exception: print("## FAIL",traceback.format_exc()[-2500:].replace("\n","\n## "))
