# Quality

How good the game must be apart from what it does: how much of its code the tests run, how smooth its picture is and how fast its city lives. Each limit is a number, a script measures it, and the script fails when the limit is broken.

REQ coverage: REQ-298..REQ-301.

What and why: a figure measured once and written down does not stop the next change from spoiling it. The limits stand in one file, `scripts/quality_limits.json`, and in the rules below, and a test keeps the two the same. They hold on the development PC (Ryzen 5 7600, RTX 5070 Ti) with nothing else running. ctest never checks a time or a share of lines, so rules marked `[measured]` are checked by running their script. A floor or a limit may be made stricter with the change that earns it; making one looser is the user's decision.

## Implemented rules

- REQ-298 | [measured] The tests run at least 94% of the lines of `sim/` and at least 57% of the lines of `app/`: the unit tests and the start of a game in a hidden window, without the functional claims. main.cpp and the tools are in no test program and are not counted. `python scripts/coverage.py` builds, runs, prints the files that miss the most and checks. | scripts/coverage.py, scripts/quality_limits.json
- REQ-299 | [measured] The picture is smooth at 1600x900, at noon and at night, seen whole, from a district, low and from the street: at most 16.7 ms a picture (60 fps) in the new city of seed 1 with 10000 robots at 08:00 of day 2, and at most 33.3 ms (30 fps) in a grown city of about 1000 buildings, whose save is not in the repository. `python scripts/speed_check.py --grown FILE` checks both, without it the new city alone. | scripts/speed_check.py, scripts/quality_limits.json, tools/building_trial/main.cpp
- REQ-300 | [measured] A new city of seed 1 lives fast enough without its window: 10000 robots for 3 days at 1000 game minutes a second or more, no minute over 100 ms, made in at most 3 s, in at most 64 MB; 30000 robots for 1 day at 140 a second or more, no minute over 800 ms, made in at most 30 s, in at most 160 MB. `python scripts/speed_check.py` checks it. | scripts/speed_check.py, scripts/quality_limits.json, tools/sim_runner/SpeedReport.cpp
- REQ-301 | The scripts that check quality find every broken limit and none that holds, take the best of three runs, refuse a report with figures missing, and the limits in `scripts/quality_limits.json` are those the rules above name. | scripts/coverage.py, scripts/speed_check.py, tests/quality_scripts_test.py

## Measured

On the development PC on 2026-12-28, the best of three runs where time is measured.

- Lines run: `sim/` 94.2% (15946 of 16929), `app/` 57.5% (11515 of 20036). What misses in `app/` is mostly what only draws or shows text: the statistics and inspector pages, robots and interiors drawn, the menus.

| View | New city: noon | New city: night | Grown city: noon | Grown city: night |
| --- | ---: | ---: | ---: | ---: |
| Whole city | 9.1 ms | 8.3 ms | 18.0 ms | 12.9 ms |
| District | 13.0 ms | 9.0 ms | 21.3 ms | 10.8 ms |
| Low | 12.2 ms | 8.7 ms | 18.8 ms | 9.7 ms |
| Street | 10.8 ms | 6.8 ms | 17.8 ms | 9.1 ms |

| New city | Minutes a second | Worst minute | Made in | Peak memory |
| --- | ---: | ---: | ---: | ---: |
| 10000 robots, 3 days | 1713 | 53 ms | 1.6 s | 51 MB |
| 30000 robots, 1 day | 245 | 413 ms | 14.4 s | 123 MB |

- The first views timed after a start take up to twice as long (20 ms instead of 9), so the check draws a round of all views before it times.
- Peak memory was 40 MB and 86 MB when REQ-276 was measured (`simulation-speed.md`); what took the rest since has not been looked into.
