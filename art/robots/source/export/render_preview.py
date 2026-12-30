
import bpy,sys,os
from mathutils import Vector
ROOT,OUT,SRC,I0,N=sys.argv[-5:]; I0,N=int(I0),int(N)
with bpy.data.libraries.load(SRC,link=False) as (a,c): c.scenes=["Robot"]
sc=bpy.data.scenes["Robot"]; bpy.context.window.scene=sc
for o in list(sc.objects):
    if o.type in("MESH","ARMATURE"): bpy.data.objects.remove(o)
def cam(loc,tgt,lens,w,h,fn,s=16):
    c=sc.camera; c.data.lens=lens; c.location=loc; c.rotation_euler=(Vector(tgt)-Vector(loc)).to_track_quat('-Z','Y').to_euler(); r=sc.render; r.resolution_x,r.resolution_y,r.resolution_percentage=w,h,100; r.image_settings.file_format='PNG'; r.filepath=fn; sc.eevee.taa_render_samples=s; bpy.ops.render.render(write_still=True)
names=sorted(f[:-4] for f in os.listdir(ROOT+"/Characters") if f.endswith(".glb"))
for i,nm in list(enumerate(names))[I0::N]:
    bpy.ops.import_scene.gltf(filepath=f"{ROOT}/Characters/{nm}.glb"); new=[o for o in sc.objects if o.type in("MESH","ARMATURE")]; arm=next(o for o in new if o.type=="ARMATURE")
    pre=f"{ROOT}/Animations/"
    def play(k,f):
        old=set(bpy.data.objects); acts=set(bpy.data.actions); bpy.ops.import_scene.gltf(filepath=f"{pre}Anim_{k}.glb"); a=[a for a in bpy.data.actions if a not in acts][0]
        for o in [o for o in bpy.data.objects if o not in old]: bpy.data.objects.remove(o)
        arm.animation_data_create(); arm.animation_data.action=a; arm.animation_data.action_slot=a.slots[0]; sc.frame_set(f); bpy.context.view_layer.update()
    def lod(l):
        for o in new:
            if o.type=="MESH": o.hide_render=not o.name.endswith("LOD%d"%l)
    lod(0); play("Idle",20); cam((1.9,-5,1.35),(0,0,.95),95,480,760,f"{OUT}/{nm}_idle.png")
    lod(1); play("Walk",10); cam((-1.9,5,1.5),(0,0,.95),95,480,760,f"{OUT}/{nm}_walk.png")
    lod(2); play("Dance",330); cam((2.2,-4.8,1.35),(0,0,.95),88,480,760,f"{OUT}/{nm}_dance.png")
    for o in new: bpy.data.objects.remove(o)
    for b in(bpy.data.meshes,bpy.data.armatures,bpy.data.materials,bpy.data.images,bpy.data.actions):
        for x in [x for x in b if not x.users or b is bpy.data.actions]: b.remove(x)
print("## done")
