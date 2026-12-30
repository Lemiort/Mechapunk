
# last step of rebuild_model.py: adds the simpler levels to the draped robot, then two small fixes for the shirt are run on the result
import bpy,sys
S,OUT=sys.argv[-2:]; W={"__name__":"w"}; exec(compile(open(S+"/robot_wardrobe.py",encoding="utf-8").read(),"w","exec"),W); exec(open(S+"/lod_attach.py",encoding="utf-8").read())
sc=bpy.data.scenes["Robot"]; bpy.context.window.scene=sc
for o in W["lod_objects"](): W["fix_inside_out"](o.data)
print("## levels",lod_attach(S+"/work/lod",W)); W["show_lod"](-1); W["link"]()
bpy.ops.wm.save_as_mainfile(filepath=OUT,check_existing=False); print("## saved")
