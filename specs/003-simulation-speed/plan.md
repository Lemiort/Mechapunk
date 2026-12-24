# Implementation Plan: Simulation Speed

**Branch**: `003-simulation-speed` (work is committed to `master`, constitution) | **Date**: 2026-12-24 | **Spec**: [spec.md](./spec.md)

## Summary

Make the simulation several times faster without changing any city's future: search the timetable once per question instead of for every venue, stop working out timetables and home lists afresh every night, and prepare for display only what the screen can show. The speed-ups of SP2 to SP6 were tried in a throwaway copy, and all compared saves were byte for byte identical; the flush on pause (SP6) and SP7 were not tried ([research.md](./research.md)).

Delivered in seven steps, each its own REQ and at least one commit, each leaving a game that builds and plays:

| REQ | Step | Story | Spec requirements |
| --- | --- | --- | --- |
| REQ-270 | SP1. The speed report of the headless runner, and the baselines | US6 | FR-015, FR-017, FR-018 |
| REQ-271 | SP2. The next train by binary search | US1 | FR-004, FR-016 |
| REQ-272 | SP3. Remembered rides; an outing resolves its rooms once and skips closed venues early | US1 | FR-005..007, FR-016, FR-019 |
| REQ-273 | SP4. The metro's night: trains counted without a timetable, blocks with track marked once | US2 | FR-020 |
| REQ-274 | SP5. The robots' night: a sorted list of free homes, openings shared by robots of one shift slot | US2 (openings), US3 (homes) | FR-008 |
| REQ-275 | SP6. Frames published on demand | US4 | FR-010..014 |
| REQ-276 | SP7. Weighing a venue costs less | US5 | FR-009 |

FR-001..003 bind every step. SP1 comes first although US6 is P3, because every later step records its numbers with it.

**SP7 has a stop rule.** The 30,000 robot target it was written for is already met by SP2, SP3 and SP5. It is done only if a trial shortens the 30,000 robot day by at least a quarter; otherwise the step is closed with the numbers.

## Technical Context

**Language/Version**: C++23, LLVM-MinGW clang

**Primary Dependencies**: none new; NEE unchanged

**Storage**: city save unchanged, version 83; nothing new is saved

**Testing**: GoogleTest (`sim_tests`, `layout_tests`), ctest; byte comparison of logs and saves ([contracts/same-city.md](./contracts/same-city.md))

**Target Platform**: Windows 11; the simulation also builds on Linux

**Project Type**: desktop game with a headless simulation library and runner

**Performance Goals**: the spec's SC-001..SC-005 and SC-008

**Constraints**: identical futures; file budget 10k tokens, module budget 25k. `World.hpp` stands at 9,981 and is part of most simulation modules, some within 100 tokens of their limit, so it must not grow by a byte. `timetable` stands at 24,243

**Scale/Scope**: 10,000 and 30,000 robots; a town of about 3,000 robots, 824 buildings and 56 stations; about 15 source files

## Targets confirmed

Prototype against today, development PC. The PC ran up to a third slower in some sessions, so compare only numbers of one session (R1).

| Criterion | Target | Today | Prototype | Verdict | Result (2026-12-24) |
| --- | --- | --- | --- | --- | --- |
| SC-001 days 4 to 6, 10,000 | 8 s | 62.8 s | 5.3 to 6.8 s | confirmed | 2.55 s: met |
| SC-002 game day at x10000 | 10 s | not measured | 8.7 s | confirmed | 8.7 s, host without the window: met; in the game to be checked by the user |
| SC-003 slowdown in days 4 to 6 | 20% | 74% | 9%, with SP2 and SP3 only | confirmed | 2%: met |
| SC-004 longest minute / midnight, 10,000 | 0.3 / 0.15 s | 1.75 / 0.56 s | 0.17 / 0.07 s | confirmed | 0.06 / 0.04 s: met |
| SC-005 midnight / first day, 30,000 | 1 s / a quarter | 6.7 s / 59.2 s | 0.28 / 14.4 s at worst | confirmed | 0.22 / 6.5 s: met |
| SC-007 memory, 30,000 | +50 MB | - | 86 MB peak in all, table 2 MB | confirmed; loading is checked in SP3 | +3 MB, loading as before: met |
| SC-008 town week / midnight mean / worst | 2 / 0.1 / 0.4 s | 3.8 / 0.34 / 1.40 s | 2.2 / 0.15 / 0.39 s in a slow session | mean corrected to 0.15 s; week is tight | 1.54 / 0.11 / 0.33 s: met |

## Constitution Check

| Principle / gate | Status |
| --- | --- |
| I. Determinism | Pass, and the heart of the plan: no random draw moves, no unordered container is iterated to decide anything, byte comparison at every step. No new setting: table sizes change no outcome. |
| II. Money adds up | Pass: no payment changes. Homes still change hands through `Transfer` and `Withdraw`. |
| III. Saves load | Pass: no format change, no version bump. Remembered data is rebuilt, never saved. |
| IV. No teleporting | Pass: with fewer frames the drawn time is held to the frame shown (R7). Validation unchanged. |
| V. Small modules | Pass with a split of `Timetable.cpp` before SP2 and new files for new data; `World.hpp` ends no larger than it is. |
| Gate 1 docs and graph | `GRAPH_REPORT.md`, the guide and `MODULES.md` consulted. `docs/MODULES.md`, the guide's list of unsaved caches and `graphify-out/` are refreshed with the step that changes them. |
| Gate 2 token budget | `python scripts/context_budget.py` at every step. |
| Gate 3 traceability | REQ-270..276 in a new `docs/requirements/simulation-speed.md`, tags in code and tests. |
| Gate 4 verification | Build, ctest, budget and the `reviewer` agent before each tick. |
| Build and test tier | Simulation code: ctest, the quick run and the byte comparison. SP4 also runs `ctest -L functional`, as it touches metro growth. SP6 is view work: build and ctest. |

Re-checked after design: unchanged.

## Project Structure

### Documentation

```text
specs/003-simulation-speed/
├── spec.md, plan.md, research.md, data-model.md, quickstart.md
├── contracts/speed-report.md     # the runner's --speed
├── contracts/same-city.md        # what "identical" means and how it is checked
└── tasks.md                      # /speckit-tasks
```

### Source

```text
tools/sim_runner/
├── main.cpp                      # --speed (SP1)
└── SpeedReport.hpp/.cpp          # NEW (SP1)
sim/include/mechapunk/sim/
├── Timetable.hpp                 # peak arrivals (SP2); TrainsFor (SP4)
├── Trip.hpp                      # NEW: Trip and its helpers, moved out of World.hpp (SP3)
├── RideMemory.hpp                # NEW (SP3)
├── Metro.hpp                     # tells which timetable it answers from (SP3)
├── TrackLaying.hpp               # TrackMarks (SP4)
└── World.hpp                     # must not grow
sim/src/
├── TimetableQueries.cpp          # NEW: Ride and the other queries, moved (before SP2)
├── Timetable.cpp                 # builds peak arrivals (SP2); TrainsFor (SP4)
├── RideMemory.cpp                # NEW (SP3)
├── Transit.cpp, Outings.cpp      # PlanTrip by room, Decide (SP3, SP7)
├── DepotTrack.cpp, TrackPaths.cpp, NetworkPlan.cpp   # (SP4)
├── FreeHomes.hpp/.cpp            # NEW, private (SP5)
├── Openings.hpp/.cpp             # NEW, private (SP5)
└── CareersHomes.cpp, Careers.cpp # (SP5)
app/
├── PublishPolicy.hpp             # NEW: when a minute is published, pure (SP6)
└── SimulationHost.hpp/.cpp       # (SP6)
tests/
├── TimetableRideTests.cpp, RideMemoryTests.cpp, TrackMarksTests.cpp,
├── FreeHomesTests.cpp, OpeningsTests.cpp, PublishPolicyTests.cpp,
└── SimulationHostTests.cpp, SpeedReportTests.cpp   # NEW, one or two per step
```

Also `CMakeLists.txt` in the root, `sim/` and `tests/`, `scripts/context_budget.py`, `scripts/trace_report.py`, and in `docs/`: REQUIREMENTS, the new feature file, IMPLEMENTATION_GUIDE, MODULES, DECISIONS, TRACE_REPORT; and `ROADMAP.md`.

**Structure Decision**: keep the layout. New modules: `speed-report`, `timetable-queries`, `ride-memory`, `free-homes`, `openings`, `simulation-host` (taking `SimulationHost` out of `ui`).

## Complexity Tracking

No violations.
