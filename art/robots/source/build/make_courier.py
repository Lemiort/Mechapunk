"""Makes the courier jacket and backpack (clothes_courier.py) again and puts them into a copy of the master model, in place of the ones it has.

    python make_courier.py                 about a minute, saves <robots>/robot_with_courier.blend

It never writes to robot_rigged.blend: look at the copy, then put it in the master's place yourself.
"""
import argparse, os, subprocess, sys
S = os.path.dirname(os.path.abspath(__file__)).replace("\\", "/"); ROOT = os.path.dirname(os.path.dirname(S))
a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
a.add_argument("--blender", default="C:/Program Files (x86)/Steam/steamapps/common/Blender/blender.exe"); a.add_argument("--model", default=ROOT + "/robot_rigged.blend"); a.add_argument("--out", default=ROOT + "/robot_with_courier.blend"); a = a.parse_args()
out = os.path.abspath(a.out).replace("\\", "/"); model = os.path.abspath(a.model).replace("\\", "/"); part = S + "/work/courier.blend"
if os.path.normcase(out) == os.path.normcase(model): sys.exit("--out must not be the model itself")
for f in (part, out):
    if os.path.exists(f): os.remove(f)
def run(*args):
    p = subprocess.run([a.blender, "-b", *args], cwd=S + "/work", env=dict(os.environ, ROBOT_COURIER=part), capture_output=True, text=True, encoding="utf-8", errors="replace")
    print("\n".join(l for l in p.stdout.splitlines() if l.startswith("@@")), flush=True); return p
p = run("--factory-startup", "--python-exit-code", "3", "--python", S + "/work/dump.py", "--", "quick", S)
if not os.path.exists(part): sys.exit("the garments were not made:\n" + (p.stdout + p.stderr)[-3000:])
p = run(model, "--factory-startup", "--python-exit-code", "3", "--python", S + "/attach_courier.py", "--", part, out)
if p.returncode or not os.path.exists(out): sys.exit("they were not put into the model:\n" + (p.stdout + p.stderr)[-3000:])
os.remove(part); print("done:", out)
