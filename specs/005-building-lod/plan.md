# Implementation Plan: Building Levels of Detail

**Branch**: `005-building-lod` (work is committed to `master`, constitution) | **Date**: 2026-12-26 | **Spec**: [spec.md](./spec.md)

## Summary

Draw each building at one of three levels, chosen by the game from its distance. Medium leaves out frames, trim and small clutter from the batches that exist. Simple is a few boxes made from the building's plan, with facade tiles shared by all buildings and merged by district. A small map says which window is lit, so every level shows the same lights. The facade tile test brought the four reference views from 57 to 203 ms down to 28 to 30 ms ([research.md](./research.md)).

| REQ | Step | Story | Spec requirements |
| --- | --- | --- | --- |
| REQ-285 | BL1. The trial: matching lit windows, the night view, the medium level, the flight across both switches, districts | US1, US3, US4 | FR-001, FR-003, FR-005, FR-010, FR-011; SC-001, SC-002, SC-004, SC-005 |
| REQ-286 | BL2. Batches kept by building, levels chosen, the medium level in the game | US1, US4 | FR-001..003, FR-005, FR-006 |
| REQ-287 | BL3. The bake tool, the tiles of all 18 styles, and the test for outdated ones | US2 | FR-004, FR-008, FR-019, FR-020 |
| REQ-288 | BL4. Simple forms and the window map | US2, US3 | FR-004, FR-007..010 |
| REQ-289 | BL5. Districts: the simple level in the game, changes to buildings, loading | US1, US3, US5 | FR-006, FR-011..015, FR-017 |
| REQ-290 | BL6. The viaduct from afar | US1, US2 | FR-016 |
| REQ-291 | BL7. Side-by-side pictures approved, limits measured, documents brought up to date | all | FR-018; SC-001..008 |

**BL1 has a stop rule.** Nothing else starts until the user has seen its pictures and numbers and agreed. The feature stops, or its design changes, if lit windows cannot be made to match, if the night view still glows, if a reference view stays over 33 ms at noon, or if the switches catch the eye.

After BL1, BL2 and BL6 stand alone and each already makes the city faster. BL3 and BL4 can go side by side; BL5 needs both and BL2.

## Technical Context

**Language/Version**: C++23, LLVM-MinGW clang; GLSL 4.60

**Primary Dependencies**: none new; NEE at `1538ec6`, unchanged (R10). If a change turns out to be needed, it is a pull request of its own for the user to merge

**Storage**: no change to saves. New assets in `assets/textures/facades/`, a few MB

**Testing**: GoogleTest, ctest; the trial tool, which opens no visible window; pictures judged by the user

**Target Platform**: Windows 11, OpenGL 4.6

**Project Type**: desktop game with a headless simulation library and runner

**Performance Goals**: SC-001, SC-002, SC-006, SC-008. Budgets inside them: at most 2 ms a picture for level changes, at most 300 draws for the simple buildings of the whole city in one pass

**Constraints**: no change to the simulation, saves or generation. File budget 10k tokens, module budget 25k: `CityView.hpp` is part of modules with only about 600 tokens left (`view-metro`, `route-walks`), so it gains one member and gives up the batch code

**Scale/Scope**: about 1,000 buildings, 14,000 walls, 421,000 panes, 18 styles, 35 kinds of wall in the reference city and more over all styles

## Constitution Check

| Principle / gate | Status |
| --- | --- |
| I. Determinism | Pass: view only. No draw from the simulation's generators; forms and lit windows follow from the building. |
| II. Money adds up | Not touched. |
| III. Saves load | Not touched: nothing is saved. |
| IV. No teleporting; validation | Not touched. |
| V. Small modules | Pass: new files and modules; `CityView.hpp` does not grow. |
| Gate 1 docs and graph | Graph consulted 2026-12-26, built at `935307fc`, before the robot work: no module boundary of today moves. Shared users to respect: `BatchStaticsFor` (streets, metro), `AddInfra` (depots), the window code (building lab). It is refreshed and checked again in the setup step. `MODULES.md`, the guide and `graphify-out/` refreshed with the step that changes them. |
| Gate 2 token budget | `python scripts/context_budget.py` at every step. |
| Gate 3 traceability | REQ-285..291 in a new `docs/requirements/building-levels.md`; REQ-116 to REQ-118 brought up to date; tags in code, tests and shaders. |
| Gate 4 verification | Build, ctest, budget and the `reviewer` agent before each tick. |
| Build and test tier | View work: build and ctest. No simulation run is needed. |

Re-checked after design: unchanged.

## Project Structure

### Documentation

```text
specs/005-building-lod/
├── spec.md, plan.md, research.md, data-model.md, quickstart.md
├── contracts/facade-tiles.md     # tile files, the bake tool, their tests
└── tasks.md                      # /speckit-tasks
```

### Source

```text
app/
├── BuildingLevel.hpp/.cpp        # NEW, pure: level from distance, with the margin (BL1, BL2)
├── BuildingBatches.hpp/.cpp      # NEW: batches by building, always and detail (BL2)
├── FacadeKinds.hpp/.cpp          # NEW, pure: walls of a building, their kind and window cells (BL1, BL3)
├── FacadeTiles.hpp/.cpp          # NEW: catalogue, fingerprints, the material (BL3)
├── SimpleBuilding.hpp/.cpp       # NEW, pure: a building's simple form and its windows (BL1, BL4)
├── WindowMap.hpp/.cpp            # NEW: places in the map, upload (BL4)
├── BuildingDistricts.hpp/.cpp    # NEW: merged meshes, what is stale, the time budget (BL5)
├── BootAssets.*                  # loads the tiles behind the loading screen (BL5)
├── CityView.*, CityStatic.cpp, CityMassing.cpp   # use the new classes; batch code moves out (BL2, BL5)
└── CityMetro.cpp, CityTracks.cpp, CityDepots.cpp, InfraLook.*    # the far viaduct (BL6)
assets/shaders/
├── SimpleFacade.vsh, SimpleFacade.fsh            # NEW (BL1, BL4)
assets/textures/facades/                          # NEW (BL3)
tools/
├── building_trial/main.cpp       # NEW (BL1): times, windows, night, flight, side-by-side pictures
└── facade_bake/main.cpp          # NEW (BL3)
tests/
├── BuildingLevelTests.cpp, FacadeKindsTests.cpp, FacadeTilesTests.cpp,
└── SimpleBuildingTests.cpp, WindowMapTests.cpp, BuildingDistrictsTests.cpp   # NEW
```

Also `CMakeLists.txt`, `scripts/context_budget.py`, and in `docs/`: REQUIREMENTS, the new feature file, buildings-and-kit (REQ-116 to REQ-118), IMPLEMENTATION_GUIDE, MODULES, DECISIONS, TRACE_REPORT; and `ROADMAP.md`.

**Structure Decision**: keep the layout. New modules: `building-levels`, `facade-tiles`, `simple-buildings`, `building-districts`, `building-trial`, `facade-bake`. Files marked pure need no graphics card and carry most of the tests.

## Risks

| Risk | Answer |
| --- | --- |
| Little time is left: the district view took 30.4 ms at noon with a limit of 33 | the medium level and the viaduct both take time off; BL1 measures them, and the simple level may start nearer |
| Districts bring draw calls back | one wall material (R6); BL1 measures three sizes |
| The switch is visible, above all at night | the same windows are lit (R4); a fade is kept in reserve (R1) |
| Styles the reference city lacks look wrong: sawtooth roofs, colonnades, glass halls | the trial tool draws all 18 from generated buildings; a style that fails stays at medium, if the user approves it |
| Points of light twinkle more than today | compared in motion in BL1 (R5) |
| Tiles are outdated after a style changes | the fingerprint test (R3) |
| Many buildings change in the same picture at high speed | joining stored forms is cheap (R7); measured in BL5 against SC-006 |

## Complexity Tracking

No violations.
