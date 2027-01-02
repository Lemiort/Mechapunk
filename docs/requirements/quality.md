# Quality

How good the game must be apart from what it does: how much of its code the tests run, how smooth its picture is and how fast its city lives. Each limit is a number, a script measures it, and the script fails when the limit is broken.

REQ coverage: REQ-298..REQ-301.

What and why: a figure measured once and written down does not stop the next change from spoiling it. The limits stand in one file, `scripts/quality_limits.json`, and in the rules below, and a test keeps the two the same. They hold on the development PC (Ryzen 5 7600, RTX 5070 Ti) with nothing else running. ctest never checks a time or a share of lines, so rules marked `[measured]` are checked by running their script. A floor or a limit may be made stricter with the change that earns it; making one looser is the user's decision.

## Implemented rules

- REQ-298 | [measured] The tests run at least 94% of the lines of `sim/` and at least 57% of the lines of `app/`: the unit tests and the start of a game in a hidden window, without the functional claims. main.cpp and the tools are in no test program and are not counted. `python scripts/coverage.py` builds, runs, prints the files that miss the most and checks. | scripts/coverage.py, scripts/quality_limits.json
- REQ-299 | [measured] The picture is smooth at 1600x900, at noon and at night, seen whole, from a district, low and from the street: at most 16.7 ms a picture (60 fps) in the new cities of seeds 1, 3, 4 and 6 with 10000 robots at 08:00 of day 2 (the street view of these looks down a long street, of seeds 2 and 5 at a wall), and at most 33.3 ms (30 fps) in a grown city of about 1000 buildings, whose save is not in the repository. `python scripts/speed_check.py --grown FILE` checks both, without it the new city alone. | scripts/speed_check.py, scripts/quality_limits.json, tools/building_trial/main.cpp
- REQ-300 | [measured] A new city of seed 1 lives fast enough without its window: 10000 robots for 3 days at 1000 game minutes a second or more, no minute over 100 ms, made in at most 3 s, in at most 64 MB; 30000 robots for 1 day at 140 a second or more, no minute over 800 ms, made in at most 30 s, in at most 160 MB. `python scripts/speed_check.py` checks it. | scripts/speed_check.py, scripts/quality_limits.json, tools/sim_runner/SpeedReport.cpp
- REQ-301 | The scripts that check quality find every broken limit and none that holds, take the best of three runs, refuse a report with figures missing, and the limits in `scripts/quality_limits.json` are those the rules above name. | scripts/coverage.py, scripts/speed_check.py, tests/quality_scripts_test.py

## Measured

On the development PC on 2026-12-29, with the civic centre (REQ-302 to REQ-317), the best of three runs where time is measured.

- Lines run: `sim/` 94.9% (17856 of 18825), `app/` 62.5% (14763 of 23608). What misses in `app/` is mostly what only draws or shows text: the statistics and inspector pages, robots and interiors drawn, the menus.

| View | New city: noon | New city: night | Big city: noon | Big city: night |
| --- | ---: | ---: | ---: | ---: |
| Whole city | 10.0 ms | 8.7 ms | 30.1 ms | 24.6 ms |
| District | 14.7 ms | 9.5 ms | 30.7 ms | 20.8 ms |
| Low | 14.0 ms | 9.2 ms | 28.1 ms | 18.9 ms |
| Street | 13.3 ms | 8.2 ms | 30.9 ms | 20.0 ms |

| New city | Minutes a second | Worst minute | Made in | Peak memory |
| --- | ---: | ---: | ---: | ---: |
| 10000 robots, 3 days | 1314 | 59 ms | 1.4 s | 54 MB |
| 30000 robots, 1 day | 161 | 595 ms | 17.2 s | 135 MB |

- On 2026-12-31 the street at noon took 21.0, 20.4, 19.1 and 19.6 ms in the new cities of seeds 1, 3, 4 and 6, half of it the shadows of robots. The city of seed 1 had shown a wall there before REQ-330 changed its layout. Since the engine culls all groups of robots together (NEE pull requests 110 and 111) it takes 15 to 16.8 ms by what else the machine does: the closest of the views to its limit.
- The big city stands in for the grown city measured on 2026-12-28 (18.0, 21.3, 18.8 and 17.8 ms at noon), whose save no longer loads: `mechapunk-sim --seed 1 --robots 50000 --minutes 1920 --save FILE`, 1014 buildings. It is heavier than a grown one; before the centre the same command gave 28 to 32 ms at noon. A town of 1000 days (seed 1, 263 buildings, 2982 robots) takes 8.9 to 21.4 ms.
- Another program that holds the graphics card, even an idle one with 11 GB of its memory, makes the pictures 10 to 20% slower: close it before measuring.
- The first views timed after a start take up to twice as long (20 ms instead of 9), so the check draws a round of all views before it times.
- Peak memory was 40 MB and 86 MB when REQ-276 was measured (`simulation-speed.md`); what took the rest since has not been looked into.

## Open and paused steps

#### REQ-363 (Open): A smooth picture in the rush hour

- Status: Open (specs/021-crowds-in-place)
- Module(s): app/StepWays.cpp, app/RobotPace.cpp, app/CityView.cpp, scripts/speed_check.py
- Save change: no
- A city of 23,000 robots at 06:30 takes at most 33.3 ms a picture in every view of the speed check at 1600x900.
- Met so far: placing the robots (walks kept while a step lasts, far ones placed every few pictures, hidden ones not at all). Not met: on the user's city the district, low and street views take 43-48 ms, as the sun's shadows of the whole city take about 20 ms of it (specs/021-crowds-in-place/research.md, R3a).
