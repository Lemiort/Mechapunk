"""Exports all robots listed in characters_list.py and the shared animations from the master model.

    python export_all.py                         everything, into <omnics>/export_new
    python export_all.py --only 16,62            just these numbers
    python export_all.py --out D:/somewhere --processes 6 --blender "C:/.../blender.exe"

Needs Blender 5.3 and an NVIDIA RTX card (textures are baked with Cycles on OptiX; see setup_cycles in explib.py).
Finished files are skipped, so an interrupted run can simply be started again.
"""
import argparse, os, shutil, subprocess, sys
H = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(os.path.dirname(H)).replace("\\", "/"); H = H.replace("\\", "/")
a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
a.add_argument("--blender", default="C:/Program Files (x86)/Steam/steamapps/common/Blender/blender.exe"); a.add_argument("--model", default=ROOT + "/robot_rigged.blend"); a.add_argument("--out", default=ROOT + "/export_new")
a.add_argument("--clips", default=os.path.dirname(H) + "/clips"); a.add_argument("--processes", type=int, default=6); a.add_argument("--only", default=""); a.add_argument("--no-preview", action="store_true"); a = a.parse_args()
OUT = os.path.abspath(a.out).replace("\\", "/"); TMP = OUT + "/_temp"; env = dict(os.environ, ROBOT_ONLY=a.only)
for d in ("Characters", "Animations", "_temp", "_temp/preview"): os.makedirs(f"{OUT}/{d}", exist_ok=True)
shutil.rmtree(TMP + "/lock", ignore_errors=True)
def start(script, *args, log, model=True):
    cmd = [a.blender, "-b"] + ([a.model] if model else ["--factory-startup"]) + ["--python-exit-code", "3", "--python", f"{H}/{script}", "--"] + [str(x) for x in args]
    return subprocess.Popen(cmd, cwd=H, env=env, stdout=open(f"{TMP}/{log}.txt", "w", encoding="utf-8"), stderr=subprocess.STDOUT), log
def wait(jobs):
    bad = [l for p, l in jobs if p.wait()]
    if bad: sys.exit("failed, see " + ", ".join(f"{TMP}/{l}.txt" for l in bad))
L = H + "/characters_list.py"
print("animations"); wait([start("export_animations.py", OUT + "/Animations", a.clips, L, 0, 1, log="animations")])
print("characters (about 2 minutes each per process)"); wait([start("export_characters.py", TMP, OUT + "/Characters", a.clips, L, 0, 1, log=f"characters_{i}") for i in range(a.processes)])
r = subprocess.run([sys.executable, H + "/verify_exports.py", OUT + "/Characters", OUT + "/Animations", OUT, L], capture_output=True, text=True, env=env); print(r.stdout, r.stderr)
if not a.no_preview:
    print("preview pictures"); n = min(4, a.processes); wait([start("render_preview.py", OUT, TMP + "/preview", a.model, i, n, log=f"preview_{i}", model=False) for i in range(n)]); print("pictures are in", TMP + "/preview")
print("done:", OUT)
