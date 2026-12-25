# Implementation Plan: Animated Robots

**Branch**: `004-animated-robots` (work is committed to `master`, constitution) | **Date**: 2026-12-25 | **Spec**: [spec.md](./spec.md)

## Summary

Give every robot body parts and clothes as saved items, and draw it from them. Each part in each fit becomes one crowd in the engine. All parts of a robot share the same clips, bounding sphere and level errors, so the engine gives them the same level of detail without any change to NEE ([research.md](./research.md) R2). Movements come from two CC0 packs.

Delivered in eight steps, each its own REQ and at least one commit, each leaving a game that builds and plays. The box figures stay until step AR6.

| REQ | Step | Story | Spec requirements |
| --- | --- | --- | --- |
| REQ-277 | AR1. The trial: a few packed parts, the four clips, 10,000 robots measured against the box figures | US4 | FR-014, FR-021, FR-024; SC-002 |
| REQ-278 | AR2. The wardrobe: designs, suits and outfits; items can be body parts and garments and be on a robot | US2 | FR-001, FR-002, FR-004, FR-006 |
| REQ-279 | AR3. Every robot gets its items; saved and checked, save version 84 | US2 | FR-003, FR-005, FR-008, FR-030, FR-031 |
| REQ-280 | AR4. All parts packed and in the repository, with credits | US5 | FR-012, FR-022, FR-027, FR-028 |
| REQ-281 | AR5. Loading the parts, and the crowds that draw them | US1, US4 | FR-010, FR-011, FR-013, FR-021, FR-023..026, FR-029 |
| REQ-282 | AR6. The city shows them: streets, trains, floors, movement, selection | US1, US2, US3 | FR-007, FR-009, FR-015..020 |
| REQ-283 | AR7. Full-size pictures only for robots seen up close | US4 | FR-022; SC-004 |
| REQ-284 | AR8. The box figure goes; registry, tests and release brought up to date | US1 | FR-032 |

**AR1 has a stop rule.** If robots made of parts take longer to draw than box figures, the far levels are merged into one model for each look and the trial is repeated. AR4 commits assets only after AR1 has settled the format, because every version stays in the repository for good. AR2 and AR3 do not depend on AR1.

## Technical Context

**Language/Version**: C++23, LLVM-MinGW clang; Python for the asset scripts, run inside Blender

**Primary Dependencies**: none new; NEE at `1538ec6`, unchanged. If the trial shows that it needs a change, that is a pull request of its own for the user to merge

**Storage**: city save version 83 to 84; about 12 more items for each robot. New assets under `assets/robots/`

**Testing**: GoogleTest, ctest; comparison of logs and saves ([contracts/same-city.md](./contracts/same-city.md)); the trial tool, which opens no visible window

**Target Platform**: Windows 11; the simulation also builds on Linux

**Project Type**: desktop game with a headless simulation library and runner

**Performance Goals**: SC-002 to SC-004

**Constraints**: same city apart from items; file budget 10k tokens, module budget 25k. `World.hpp` is within about 30 tokens of its limit and must not grow. `rendering` stands at 23,815, so the robots get modules of their own

**Scale/Scope**: 10,000 robots of about 18 parts; about 250 crowds, drawn for the camera and 4 shadow cascades; 107 parts in 290 fits

## Constitution Check

| Principle / gate | Status |
| --- | --- |
| I. Determinism | Pass: looks come from a generator for each robot, seeded from the city's seed and the robot's id; no other draw moves (R12). No new tunable number in the simulation; the sets are tables, not knobs. |
| II. Money adds up | Pass: the items are given, not bought; no credits move. |
| III. Saves load | Version 84 with `kGameVersion` 0.84.0, a new fixture and its README row; no migration. Cities of version 83 can no longer be opened, as the project's rule allows. |
| IV. No teleporting; validation | Pass: positions and directions are decided as today. Validation gains the rules of [data-model.md](./data-model.md). |
| V. Small modules | Pass: new files for new data; `World.hpp` does not grow. |
| Gate 1 docs and graph | `MODULES.md`, the guide and `graphify-out/` refreshed with the step that changes them. |
| Gate 2 token budget | `python scripts/context_budget.py` at every step. |
| Gate 3 traceability | REQ-277..284 in a new `docs/requirements/animated-robots.md`, tags in code, tests and scripts. |
| Gate 4 verification | Build, ctest, budget and the `reviewer` agent before each tick. |
| Build and test tier | AR2 and AR3 are simulation: ctest, the quick run and the comparison. The rest is view work: build and ctest. |

Re-checked after design: unchanged.

## Project Structure

### Documentation

```text
specs/004-animated-robots/
├── spec.md, plan.md, research.md, data-model.md, quickstart.md
├── contracts/robot-assets.md     # the files under assets/robots
├── contracts/same-city.md        # what may differ from the city before
└── tasks.md                      # /speckit-tasks
```

### Source

```text
sim/include/mechapunk/sim/
├── Items.hpp                     # BodyPart, Garment, Fabric, Worn, design (AR2)
└── Wardrobe.hpp                  # NEW: designs, suits, outfits, choosing a look (AR2)
sim/src/
├── Wardrobe.cpp                  # NEW: the tables (AR2)
├── Dressing.cpp                  # NEW: gives robots their items (AR3)
├── ValidationItems.cpp           # NEW (AR3)
└── Items.cpp, Save.cpp, Generation.cpp, LifeCycle.cpp   # (AR2, AR3)
app/
├── RobotAssets.hpp/.cpp          # NEW: reads the catalogue and part files (AR1, AR5)
├── RobotCrowds.hpp/.cpp          # NEW: crowds, levels, dropped parts (AR1, AR5)
├── RobotLook.hpp/.cpp            # NEW: items to parts and fits (AR5)
├── RobotMotion.hpp/.cpp          # NEW, pure: clip and time in it (AR6)
├── RobotPictures.hpp/.cpp        # NEW: half and full size pictures (AR7)
├── BootAssets.*                  # loads them behind the loading screen (AR5)
├── SimulationHost.*              # the looks, shared between frames (AR6)
├── CityView.cpp, CityRobots.cpp  # submit robots to the crowds (AR6)
└── Props.*                       # RobotFigure removed (AR8)
tools/robot_trial/main.cpp        # NEW (AR1)
scripts/
├── pack_robot_parts.py, make_robot_clips.py   # NEW, run in Blender (AR1, AR4)
└── compare_saves.py              # NEW (AR3)
assets/robots/                    # NEW (AR4)
tests/
├── WardrobeTests.cpp, DressingTests.cpp, RobotAssetsTests.cpp,
└── RobotLookTests.cpp, RobotMotionTests.cpp   # NEW
```

Also the `CMakeLists.txt` files, `scripts/context_budget.py`, `scripts/trace_report.py`, the save fixture, and in `docs/`: REQUIREMENTS, the new feature file, robots-and-bodies (REQ-066, REQ-263), IMPLEMENTATION_GUIDE, MODULES, DECISIONS, TRACE_REPORT; and `ROADMAP.md`.

**Structure Decision**: keep the layout. New modules: `wardrobe`, `dressing`, `robot-assets`, `robot-crowds`, `robot-look`, `robot-motion`, `robot-trial`.

## Risks

| Risk | Answer |
| --- | --- |
| About 250 crowds in 5 passes cost too much processor time | AR1 measures it first; merged far models are the way out |
| Clips made for another skeleton look wrong when sitting, above all skirts | AR1 renders each clip on each body; a pose is made by hand if needed |
| Pictures bleed into each other at far levels | borders in the packing; looked for in AR1 |
| The repository grows by the size of the assets each time they change | commit them once, after the trial |

## Complexity Tracking

No violations.
