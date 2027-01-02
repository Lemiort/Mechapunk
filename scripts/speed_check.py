#!/usr/bin/env python3
# REQ-299 REQ-300 REQ-301
"""Checks the game's speed against the limits in scripts/quality_limits.json.

Pictures: makes cities of 10000 robots at 08:00 of day 2, one for each of the
seeds in the limits, and times them in a hidden window of 1600x900, seen whole,
from a district, low and from the street, at noon and at night. One city is not
enough: whether the street view looks down a long street or at a wall is its luck. Simulation: times new cities with
mechapunk-sim --speed. Each figure is the best of three runs, for other
programs only ever make a run slower. The limits are for the development PC
(Ryzen 5 7600, RTX 5070 Ti) with nothing else running, so this is not in ctest.

Run it from the repository root, after the usual build:
    python scripts/speed_check.py                # about four minutes
    python scripts/speed_check.py --grown FILE   # also a grown city's save (a copy), best taken at 06:30
    python scripts/speed_check.py --no-pictures  # without a graphics card
Ends with 1 when a limit is broken.
"""

import argparse
import json
import pathlib
import re
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
PROGRAMS = ROOT / "build/build/Release"
OUT = ROOT / "build/quality"
LIMITS = ROOT / "scripts/quality_limits.json"
RUNS = 3
VIEWS = 8  # Four places, noon and night.

VIEW_RE = re.compile(r"^\s*levels\s+(\w+)\s+(noon|night):\s+([\d.]+) ms", re.M)
SPEED_RE = re.compile(r"= (\d+) minutes/s")
RUSH_RE = re.compile(r"^\s*rush\s+(\w+):\s+([\d.]+) ms", re.M)
RUSH_VIEWS = 4
WORST_RE = re.compile(r"worst ([\d.]+) ms")
MADE_RE = re.compile(r"made or loaded in ([\d.]+) s; peak memory (\d+) MB")


def read_views(text: str) -> dict:
    """{view: milliseconds a picture} of the building trial's part l."""
    views = {f"{place} {time}": float(ms) for place, time, ms in VIEW_RE.findall(text)}
    if len(views) != VIEWS:
        raise ValueError(f"{len(views)} views were timed instead of {VIEWS}")
    return views


def read_rush(text: str) -> dict:
    """{view: milliseconds a picture} of the building trial's part u."""
    views = {f"{place} rush hour": float(ms) for place, ms in RUSH_RE.findall(text)}
    if len(views) != RUSH_VIEWS:
        raise ValueError(f"{len(views)} views were timed instead of {RUSH_VIEWS}")
    return views


def read_speed(text: str) -> dict:
    """The figures of mechapunk-sim --speed, named as in the limits."""
    speed, made, worst = SPEED_RE.search(text), MADE_RE.search(text), WORST_RE.findall(text)
    if not speed or not made or not worst:
        raise ValueError("mechapunk-sim reported no speed")
    return {"minutesPerSecond": float(speed.group(1)), "worstMinuteMs": max(float(ms) for ms in worst),
            "madeSeconds": float(made.group(1)), "peakMemoryMb": float(made.group(2))}


def best(runs: list) -> dict:
    """The best of several runs, figure by figure."""
    return {name: (max if name == "minutesPerSecond" else min)(run[name] for run in runs) for name in runs[0]}


def slow_views(views: dict, limit: float) -> list:
    return [f"{view}: {ms:.1f} ms a picture, at most {limit} allowed" for view, ms in views.items() if ms > limit]


def slow_simulation(figures: dict, limits: dict) -> list:
    problems = []
    for name, value in figures.items():
        limit = limits[name]
        if name == "minutesPerSecond":
            if value < limit:
                problems.append(f"{name}: {value:g}, at least {limit} needed")
        elif value > limit:
            problems.append(f"{name}: {value:g}, at most {limit} allowed")
    return problems


def run(program: str, *arguments) -> str:
    path = next((p for p in (PROGRAMS / (program + ".exe"), PROGRAMS / program) if p.exists()), None)
    if path is None:
        sys.exit(f"{program} is not built: see the guide, section 2")
    done = subprocess.run([str(path), *(str(a) for a in arguments)], cwd=ROOT, capture_output=True, text=True,
                          encoding="utf-8", errors="replace")
    if done.returncode != 0:
        sys.exit(f"{program} failed:\n{(done.stdout + done.stderr)[-3000:]}")
    return done.stdout + "\n" + done.stderr


def check_pictures(name: str, save: pathlib.Path, limit: float, part: str = "l", read=read_views) -> list:
    views = best([read(run("mechapunk-building-trial", "--save", save, "--out", OUT / "trial", "--parts", part))
                  for _ in range(RUNS)])
    print(f"{name}, at most {limit} ms a picture ({1000 / limit:.0f} fps):")
    for view, ms in views.items():
        print(f"  {view:15} {ms:5.1f} ms  {1000 / ms:4.0f} fps")
    return [f"{name}, {problem}" for problem in slow_views(views, limit)]


def main() -> int:
    parser = argparse.ArgumentParser(description="The game's speed against its limits.")
    parser.add_argument("--grown", type=pathlib.Path, metavar="FILE", help="also time the pictures of this save")
    parser.add_argument("--no-pictures", action="store_true", help="only the simulation")
    args = parser.parse_args()
    limits = json.loads(LIMITS.read_text(encoding="utf-8"))
    OUT.mkdir(parents=True, exist_ok=True)
    problems = []
    for case in limits["simulation"]:
        name = f"{case['robots']} robots, {case['days']} days"
        figures = best([read_speed(run("mechapunk-sim", "--seed", 1, "--robots", case["robots"], "--days",
                                       case["days"], "--quiet", "--speed")) for _ in range(RUNS)])
        print(f"{name}:")
        for figure, value in figures.items():
            print(f"  {figure:17} {value:7g}  (limit {case[figure]})")
        problems += [f"{name}, {problem}" for problem in slow_simulation(figures, case)]
    if not args.no_pictures:
        for seed in limits["pictureSeeds"]:
            city = OUT / f"city-{seed}.json"
            run("mechapunk-sim", "--seed", seed, "--robots", 10000, "--days", 1, "--hours", 8, "--quiet", "--save", city)
            problems += check_pictures(f"new city of seed {seed}", city, limits["pictureMs"]["new city"])
        if args.grown:
            problems += check_pictures("grown city", args.grown.resolve(), limits["pictureMs"]["grown city"])
            # The clock running, for a save taken at a rush hour. REQ-363
            problems += check_pictures("grown city, clock running", args.grown.resolve(), limits["pictureMs"]["rush hour"], "u", read_rush)
    print("\n" + ("\n".join("PROBLEM " + problem for problem in problems) or "Every limit holds."))
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
