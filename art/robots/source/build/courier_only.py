"""Run by robot_clothes.py for make_courier.py: makes only the courier jacket and backpack and writes them to ROBOT_COURIER."""
_new=open(DIR+"/clothes_new.py",encoding="utf-8").read(); exec(_new[:_new.index("# ================= CROP TOP")])
exec(open(DIR+"/clothes_courier.py",encoding="utf-8").read()); GARMENTS[:]=[g_ for g_ in GARMENTS if g_.label.startswith("Courier")]
_l=open(DIR+"/clothes_link.py",encoding="utf-8").read(); exec(_l[:_l.index("FIX=dict(torso=3")])
bpy.data.libraries.write(os.environ["ROBOT_COURIER"],{g_.ob for g_ in GARMENTS},fake_user=True); print("@@ made",[g_.label for g_ in GARMENTS],flush=True); os._exit(0)
