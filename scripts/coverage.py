#!/usr/bin/env python3
# REQ-298 REQ-301
"""Measures which lines of the game's code the tests run.

Builds the tests with clang's coverage counters in build/coverage (apart from
the usual build), runs them and prints the share of lines run in sim/ and
app/, with the files that miss the most. main.cpp and the tools are in no test
program and are not counted. The floors stand in scripts/quality_limits.json:
below one of them the script ends with 1.

Run it from the repository root, after the usual build (it uses its Conan files):
    python scripts/coverage.py           # build, run, print, check the floors
    python scripts/coverage.py --no-gl   # without a graphics card: no check
    python scripts/coverage.py --files   # every file, not only the worst
    python scripts/coverage.py --html    # also build/coverage/html/index.html

A line that ran is not a line that was checked: use the list to find code no
test touches, not to prove that code is right.
"""

import argparse
import json
import os
import pathlib
import re
import shutil
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
USUAL = ROOT / "build/build/Release"
BUILD = ROOT / "build/coverage"
LIMITS = ROOT / "scripts/quality_limits.json"
SHARDS = 8
WORST = 20
PARTS = ("sim", "app")


def by_part(export: dict, root: pathlib.Path) -> dict:
    """{part: {file: (lines run, lines)}} of llvm-cov's summary."""
    parts = {part: {} for part in PARTS}
    base = root.as_posix().lower() + "/"
    for entry in export["data"][0]["files"]:
        path = entry["filename"].replace("\\", "/")
        if not path.lower().startswith(base):
            continue
        name = path[len(base):]
        part = name.split("/", 1)[0]
        lines = entry["summary"]["lines"]
        if part in parts and lines["count"]:
            parts[part][name] = (lines["covered"], lines["count"])
    return parts


def percent(files: dict) -> float:
    whole = sum(count for _, count in files.values())
    return 100.0 * sum(run for run, _ in files.values()) / whole if whole else 0.0


def below(parts: dict, floors: dict) -> list:
    """What to print for every part under its floor."""
    return [f"{part}: {percent(parts[part]):.1f}% of the lines run, at least {floor}% must"
            for part, floor in floors.items() if percent(parts[part]) < floor]


def table(parts: dict, everything: bool) -> str:
    lines = []
    for part, files in parts.items():
        run = sum(r for r, _ in files.values())
        whole = sum(c for _, c in files.values())
        lines.append(f"{part}: {percent(files):.1f}% ({run} of {whole} lines, {len(files)} files)")
    every = [(count - run, name, run, count) for files in parts.values() for name, (run, count) in files.items()]
    every.sort(key=lambda entry: (-entry[0], entry[1]))
    shown = every if everything else [entry for entry in every if entry[0]][:WORST]
    lines.append("\nMost lines never run:")
    lines += [f"  {missed:5} of {count:5}  {100.0 * run / count:5.1f}%  {name}" for missed, name, run, count in shown]
    return "\n".join(lines)


def run(*command, **more) -> subprocess.CompletedProcess:
    done = subprocess.run([str(part) for part in command], cwd=ROOT, capture_output=True, text=True,
                          encoding="utf-8", errors="replace", **more)
    if done.returncode != 0:
        sys.exit(f"{command[0]} failed:\n{(done.stdout + done.stderr)[-4000:]}")
    return done


def compiler() -> pathlib.Path:
    cache = USUAL / "CMakeCache.txt"
    found = re.search(r"^CMAKE_CXX_COMPILER:\w+=(.+)$", cache.read_text(), re.M) if cache.exists() else None
    if not found:
        sys.exit(f"no usual build in {USUAL}: make it first (guide, section 2)")
    path = pathlib.Path(found.group(1))
    if "clang" not in path.name:
        sys.exit(f"coverage needs clang, the usual build uses {path}")
    return path


def tool(clang: pathlib.Path, name: str) -> pathlib.Path:
    path = clang.with_name(name + clang.suffix)
    if not path.exists():
        sys.exit(f"{path} is missing")
    return path


def build(clang: pathlib.Path) -> None:
    flags = "-fprofile-instr-generate -fcoverage-mapping"
    run("cmake", "-S", ROOT, "-B", BUILD, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release",
        f"-DCMAKE_TOOLCHAIN_FILE={(USUAL / 'generators/conan_toolchain.cmake').as_posix()}",
        f"-DCMAKE_CXX_COMPILER={clang.as_posix()}", f"-DCMAKE_CXX_FLAGS=-m64 -stdlib=libc++ {flags}",
        "-DCMAKE_EXE_LINKER_FLAGS=-fprofile-instr-generate")
    run("cmake", "--build", BUILD, "--target", "sim_tests", "layout_tests", "gl_tests")


def run_tests(programs: dict, profiles: pathlib.Path, with_gl: bool) -> None:
    """Runs the unit tests in shares side by side, then the start of a game."""
    shutil.rmtree(profiles, ignore_errors=True)
    profiles.mkdir(parents=True)

    def start(name: str, folder: pathlib.Path, shard: int = 0, shards: int = 1):
        env = dict(os.environ, LLVM_PROFILE_FILE=str(profiles / f"{name}-{shard}.profraw"),
                   GTEST_TOTAL_SHARDS=str(shards), GTEST_SHARD_INDEX=str(shard))
        log = (profiles / f"{name}-{shard}.log").open("w+", encoding="utf-8", errors="replace")
        return name, log, subprocess.Popen([str(programs[name]), "--gtest_brief=1"], cwd=folder, env=env,
                                           stdout=log, stderr=subprocess.STDOUT)

    def finish(started: list) -> None:
        failed = []
        for name, log, process in started:
            code = process.wait()
            log.seek(0)
            if code != 0:
                failed.append(f"{name} ended with {code}:\n{log.read()[-3000:]}")
            log.close()
        if failed:
            sys.exit("tests failed, so nothing was measured:\n" + "\n".join(failed))

    for name in ("sim_tests", "layout_tests"):
        finish([start(name, BUILD / "tests", shard, SHARDS) for shard in range(SHARDS)])
    if with_gl:
        finish([start("gl_tests", BUILD)])


def main() -> int:
    parser = argparse.ArgumentParser(description="Which lines the tests run.")
    parser.add_argument("--no-gl", action="store_true", help="skip the test that needs a graphics card, and the floors")
    parser.add_argument("--files", action="store_true", help="list every file")
    parser.add_argument("--html", action="store_true", help="write the marked source to build/coverage/html")
    args = parser.parse_args()
    clang = compiler()
    build(clang)
    end = clang.suffix
    programs = {"sim_tests": BUILD / f"tests/sim_tests{end}", "layout_tests": BUILD / f"tests/layout_tests{end}",
                "gl_tests": BUILD / f"gl_tests{end}"}
    profiles = BUILD / "profiles"
    run_tests(programs, profiles, not args.no_gl)
    merged = profiles / "all.profdata"
    run(tool(clang, "llvm-profdata"), "merge", "-sparse", *sorted(profiles.glob("*.profraw")), "-o", merged)
    # Every program is named, so code of a skipped one still counts as not run.
    first, *others = programs.values()
    objects = [first, *(part for other in others for part in ("-object", other)), f"-instr-profile={merged}"]
    parts = by_part(json.loads(run(tool(clang, "llvm-cov"), "export", "-summary-only", *objects).stdout), ROOT)
    print(table(parts, args.files))
    if args.html:
        run(tool(clang, "llvm-cov"), "show", "-format=html", f"-output-dir={BUILD / 'html'}", *objects,
            *(ROOT / part for part in PARTS))
        print(f"\nMarked source: {BUILD / 'html/index.html'}")
    if args.no_gl:
        print("\nWithout the start of a game the floors are not checked.")
        return 0
    problems = below(parts, json.loads(LIMITS.read_text(encoding="utf-8"))["coveragePercent"])
    print("\n" + ("\n".join("PROBLEM " + problem for problem in problems) or "Every floor holds."))
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
