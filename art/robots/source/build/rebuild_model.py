"""Builds the robot model from the scripts alone and saves it as <omnics>/robot_rebuilt.blend. It never writes to robot_rigged.blend.

    python rebuild_model.py                use the stored cloth simulation results (work/drape)
    python rebuild_model.py --drape        simulate the cloth again (needed after changing a body or a soft garment)
"""
import argparse, glob, os, subprocess, sys, time
S = os.path.dirname(os.path.abspath(__file__)).replace("\\", "/"); W = S + "/work"; ROOT = os.path.dirname(os.path.dirname(S))
a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
a.add_argument("--blender", default="C:/Program Files (x86)/Steam/steamapps/common/Blender/blender.exe"); a.add_argument("--out", default=ROOT + "/robot_rebuilt.blend"); a.add_argument("--processes", type=int, default=8); a.add_argument("--drape", action="store_true"); a = a.parse_args()
os.makedirs(W + "/lod", exist_ok=True); os.makedirs(W + "/log", exist_ok=True)
def start(script, *args, log, model=None):
    cmd = [a.blender, "-b"] + ([model] if model else []) + ["--factory-startup", "--python-exit-code", "3", "--python", f"{W}/{script}", "--"] + [str(x) for x in args]
    return subprocess.Popen(cmd, cwd=W, stdout=open(f"{W}/log/{log}.txt", "w", encoding="utf-8"), stderr=subprocess.STDOUT), log
def wait(jobs):
    bad = [l for p, l in jobs if p.wait() or "## FAIL" in open(f"{W}/log/{l}.txt", encoding="utf-8", errors="replace").read()]
    if bad: sys.exit("failed, see " + ", ".join(f"{W}/log/{l}.txt" for l in bad))
def step(name, jobs): t = time.time(); print(name, "...", flush=True); wait(jobs); print("   %.0f s" % (time.time() - t), flush=True)
step("1 body, clothes, skeleton", [start("dump.py", "quick", S, log="1_build")])
if a.drape:
    todo = sorted({os.path.basename(f)[:-6].replace("_", " ") for f in glob.glob(W + "/drape/*_?.npy")}); todo = [f"{g}@{b}" for g in todo for b in "ABCF"]; n = a.processes
    step("2 cloth simulation", [start("drape.py", W, ";".join(todo[i::n]), log=f"2_drape_{i}", model=W + "/fit_rig.blend") for i in range(n)])
step("3 fit the clothes to every body", [start("bgfit.py", "quick", S, log="3_fit")])
for f in glob.glob(W + "/lod/lods_*"): os.remove(f)
step("4 levels of detail", [start("lodwork.py", S, W + "/lod", i, a.processes, "-", log=f"4_lods_{i}", model=W + "/draped_rig.blend") for i in range(a.processes)])
step("5 assemble", [start("assemble.py", S, W + "/assembled.blend", log="5_assemble", model=W + "/draped_rig.blend")])
step("6 shirt under coat", [start("fix_shirt.py", S, W + "/shirt.blend", log="6_shirt", model=W + "/assembled.blend")])
step("7 shirt under waistcoat", [start("fix_waist.py", S, os.path.abspath(a.out).replace("\\", "/"), log="7_waistcoat", model=W + "/shirt.blend")])
print("done:", a.out)
