# Quickstart: validating simulation speed

## Prerequisites

A build in `build/build/Release`, and a copy of `mechapunk-sim.exe` from the commit before the step, with its `libc++.dll` and `libunwind.dll`, outside the repository. Nothing heavy else running on the PC.

## Every step (agent)

```powershell
cmake --build build/build/Release
ctest --test-dir build/build/Release -j 8 -LE functional
python scripts/context_budget.py
build/build/Release/mechapunk-sim.exe --seed 1 --robots 2000 --days 6 --quiet
```

Then the four comparisons of [contracts/same-city.md](./contracts/same-city.md), with the old and the new runner. `git diff` shows no change to `Save.hpp` or the save fixtures. REQ-273 adds `ctest --test-dir build/build/Release -L functional`: compare its failures with those of the commit before, as some are known gaps.

## Speed (agent, from REQ-270 on)

Old and new in turn, three times each; record the best of each in the step's registry entry ([contracts/speed-report.md](./contracts/speed-report.md)).

| Case | Command (add `--quiet --speed`) | Criteria |
| --- | --- | --- |
| City, days 1 to 3 | `--seed 1 --robots 10000 --days 3` | SC-003 |
| City, days 4 to 6 | `--load` a save of day 3, `--days 3` | SC-001, SC-003, SC-004 |
| Large city | `--seed 1 --robots 30000 --days 1` | SC-005, SC-007 |
| Town | `--load` a save of the town at day 1000, `--days 7` | SC-008 |

The saves are made once with `--save`; saves are identical between steps, so both builds load the same file. Growing the town to day 1000 takes about two minutes.

## In the game (user; agents do not drive the window), after REQ-275

1. **Keeping up**: make a whole city with the runner, `mechapunk-sim.exe --seed 1 --robots 10000 --minutes 1 --quiet --save speed-test.json` (the game's own `--robots` starts a town), and open it from the build folder with `mechapunk.exe --save speed-test.json`. Choose x10000 and time seven game days: at most 70 seconds.
2. **Pause**: at x10000 press Space. The clock, the view and the panels show one and the same minute and stay on it.
3. **Step**: step one minute while paused; the clock moves by one and the city with it.
4. **Slowing down**: go from x100000 to x1. The clock is right at once, not a minute later.
5. **Slow speeds**: at x1, x10 and x100 robots walk as smoothly as before.
6. **Histories**: after a fast week open a robot, the chronicle and the statistics; no day is missing.
7. **Follow** a robot at x10000 until it is scrapped or for a week; nothing breaks.
