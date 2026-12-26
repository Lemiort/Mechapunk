# Tasks: Building Levels of Detail

**Input**: [plan.md](./plan.md), [spec.md](./spec.md), [research.md](./research.md), [data-model.md](./data-model.md), [contracts/facade-tiles.md](./contracts/facade-tiles.md), [quickstart.md](./quickstart.md)

**Tests**: included (constitution, plan). Write a story's tests first and see them fail.

**Rules for every commit**

- Run quickstart.md "Every step (agent)": build, ctest, budget.
- `sim/`, saves and building generation do not change (FR-018). `app/CityView.hpp` does not grow.
- A new source or test file is listed in `CMakeLists.txt` or `tests/CMakeLists.txt` and in `scripts/context_budget.py` in the same task.
- Tag code, tests, shaders and scripts with their REQ; regenerate `docs/TRACE_REPORT.md` when a tag or registry file changes.
- Commit to `master` and push. NEE only by pull request. Never drive or screenshot the game window.
- The reference city is a copy of the user's save. It never enters the repository, and the user's own save is never written.
- Do not measure while another build, test or the game runs.

**"Close REQ-XXX"** means: run the `reviewer` agent; move the entry to Implemented rules in `docs/requirements/building-levels.md`; update `docs/REQUIREMENTS.md`, `docs/IMPLEMENTATION_GUIDE.md`, `ROADMAP.md`, `scripts/trace_report.py`, `docs/MODULES.md`, `docs/DECISIONS.md`, the trace report and `graphify-out/`; commit and push.

## Phase 1: Setup (registry, one commit)

- [X] T001 Create `docs/requirements/building-levels.md` with open entries REQ-285 to REQ-291, scope from the table in plan.md, in the registry's step format (Status, Module(s), Save change: no, Depends on, Do, Tests, Check, Open files); run `graphify update .` and repeat the check of plan.md "Gate 1" on the fresh graph
- [X] T002 [P] In `docs/REQUIREMENTS.md` add the feature row, the seven open rows, and the new ranges and counts in the intro
- [X] T003 [P] Add the seven steps to "Recommended next" in `ROADMAP.md` and section 8 of `docs/IMPLEMENTATION_GUIDE.md`, and to `RECOMMENDED_ORDER` in `scripts/trace_report.py`; extend the REQ ranges in both documents
- [X] T004 Regenerate `docs/TRACE_REPORT.md`, run ctest, commit with `specs/005-building-lod/` and `CLAUDE.md`, and push

## Phase 2: Foundational - the trial (REQ-285, blocks everything else)

**Purpose**: find out whether the design holds, before the game is touched. The game does not change in this phase. Files named under `app/` are written to stay; what is only in `tools/building_trial/` may be rough. The earlier test in `build/facade_test/` is the starting point.

- [X] T005 [P] Create `tests/BuildingLevelTests.cpp`: every row of the table in data-model.md "Level"; a distance that swings between two limits changes nothing; a jump goes from Full to Simple in one step; a new building takes its level without the margin; no simple form means never Simple
- [X] T006 [P] Create `tests/FacadeKindsTests.cpp`: over all 18 styles and several sizes and seeds, every pane lies in exactly one window cell or is a roof pane, the shed with its roof lights included (the kit has roof lights for the warehouse and the factory too, but does not build them today); no cell has more than four panes, and where a bay has more, each pane gets a cell of its own; and the same building gives the same walls and kinds twice
- [X] T007 Create `app/BuildingLevel.hpp` and `app/BuildingLevel.cpp`: the level of data-model.md `BuildingBatches.level` from the distance to data-model.md `BuildingBatches.box`; pure; module `building-levels`; tag `// REQ-285` (research.md R1)
- [X] T008 Create `app/FacadeKinds.hpp` and `app/FacadeKinds.cpp`: the walls of a building from its blocks and pieces, the kind of each as in data-model.md `Tile.kind`, its window cells and the panes in each; pure; module `facade-tiles`; tag `// REQ-285` (research.md R3, R4)
- [X] T009 Create `tools/building_trial/main.cpp` and the target `mechapunk-building-trial` in `CMakeLists.txt`: a hidden window, the options of quickstart.md "The trial", the four reference views at noon and night, times on processor and graphics card, draws and triangles, a picture for each view; first with the buildings as today, checked against the "real" columns of research.md; module `building-trial`
- [X] T010 In `tools/building_trial/` add the medium level: times with frames and clutter left out between 100 and 400 m, with other kinds that count as trim or small clutter (FR-003) left out one by one, and pictures at 100 m of each choice (research.md R2)
- [X] T011 In `tools/building_trial/` bake tiles as contracts/facade-tiles.md describes them, with the pane number and the room without its light, and put them into one picture with borders (research.md R3, R6)
- [X] T012 Create `assets/shaders/SimpleFacade.vsh` and `assets/shaders/SimpleFacade.fsh`: the tile from the vertex's tangent, the wall's colours filtered, the pane and its light read without filtering from the tile and the window map; tag `// REQ-285` (research.md R4, R5, R6)
- [X] T013 In `tools/building_trial/` build the simple buildings with a window map, merged in districts of 200, 400 and 800 m; print draws, times and how long one district takes to put together (research.md R6, R7)
- [X] T014 In `tools/building_trial/` compare the lit panes of a building of each style at every level, by number and colour, and count the panes whose colour differs through rounding (research.md R4 "Risk"; SC-005)
- [X] T015 In `tools/building_trial/` write the night view of the whole city, real and simple, at true size, with average brightness (SC-004), and the same from two camera places a little apart to compare how much the points twinkle (FR-011); add shadows in the district and street views at morning, noon and evening, real and simple, including those of buildings outside the picture (FR-012)
- [X] T016 In `tools/building_trial/` add the flight: a picture every few metres across both switches at noon and night, as film strips and as numbered pictures, and the difference between neighbouring pictures with and without levels
- [X] T017 In `tools/building_trial/` add generated buildings of the 8 styles the reference city lacks, real and simple side by side, noon and night
- [X] T018 Run everything with the final choice of district size and trim; write the numbers, and what the pictures show, into the REQ-285 entry of `docs/requirements/building-levels.md` and correct `specs/005-building-lod/research.md` and `specs/005-building-lod/data-model.md` where the trial changed something
- [X] T019 **STOP**: show the user the pictures and numbers against the stop rule of plan.md and wait for their decision. If the switches catch the eye, propose the fade of research.md R1. If NEE must change, prepare a pull request for the user to merge. Record the decision in `docs/requirements/building-levels.md`
- [X] T020 Close REQ-285 in `docs/requirements/building-levels.md`

**Checkpoint**: the user has agreed to the look and the speed.

## Phase 3: US1 - A large city draws smoothly (P1)

**Goal**: the game draws the medium level and a simple viaduct. Every view is faster, and nothing depends on tiles yet. The limit of SC-001 is reached only with the simple level (US3).

**Independent test**: the trial tool on the game's own classes: every view faster than before at noon and night, and medium pictures at 100 m that match.

### REQ-286: batches by building, and the medium level

- [X] T021 [P] [US1] Create `tests/BuildingBatchesTests.cpp` for the parts that need no graphics card: which pieces go into data-model.md `BuildingBatches.always` and which into data-model.md `BuildingBatches.detail`; what is submitted at each level; an open building submits nothing
- [X] T022 [US1] Create `app/BuildingBatches.hpp` and `app/BuildingBatches.cpp`: the batches of each building under data-model.md `BuildingBatches.building`, split as T018 settled, with its box and level; tag `// REQ-286` (research.md R2)
- [X] T023 [US1] Use it in `app/CityStatic.cpp`, `app/CityView.cpp` and `app/CityView.hpp`: the batch code of buildings moves out (only that: `BatchStaticsFor` stays for streets and metro), building sites and everything that is not a finished building stay as they are, and the camera's place is handed to `Submit`
- [X] T024 [US1] Let `tools/building_trial/main.cpp` use `BuildingBatches` instead of its own medium level, repeat its times and pictures, compare close-up pictures from before and after, which must be equal (FR-002), and close REQ-286

### REQ-290: the viaduct from afar

- [X] T025 [P] [US1] In `tests/InfraLookTests.cpp` add: the far beam of a span has the same ends, width and height as the span's model and 12 triangles
- [X] T026 [US1] Add the far form of a span to `app/InfraLook.hpp` and `app/InfraLook.cpp`, and near and far batches for each cell as in data-model.md "Metro cells" to `app/CityMetro.cpp`, `app/CityTracks.cpp`, `app/CityStatic.cpp` and, where depots use spans, `app/CityDepots.cpp`; new track replaces both; tag `// REQ-290` (research.md R9)
- [X] T027 [US1] Compare the whole city and a line at 400 m with and without the far form in `tools/building_trial/main.cpp`, noon and night (FR-016), and close REQ-290

**Checkpoint**: the game is faster and looks the same. The user may play it.

## Phase 4: US2 - The city looks the same by day (P1)

**Goal**: tiles and simple forms for all 18 styles, seen in the trial tool. The game does not use them yet.

**Independent test**: side-by-side pictures of every style at 400 m at noon; the three tests of contracts/facade-tiles.md.

### REQ-287: the tiles

- [X] T028 [P] [US2] Create `tests/FacadeTilesTests.cpp` with the three tests of contracts/facade-tiles.md "Tests"
- [X] T029 [US2] Create `app/FacadeTiles.hpp` and `app/FacadeTiles.cpp`: read and check the catalogue, find the tile of a kind of wall, work out data-model.md `Tile.fingerprint`, with data-model.md `Tile.place` and data-model.md `Tile.cells` as defined there; module `facade-tiles`; tag `// REQ-287`
- [X] T030 [US2] Create `tools/facade_bake/main.cpp` and the target `mechapunk-facade-bake` in `CMakeLists.txt`, from the baking of T011: `--out` and `--check` as in contracts/facade-tiles.md "The tool", example buildings generated for all 18 styles, only walls that stand free; module `facade-bake`; tag `// REQ-287` (research.md R3)
- [X] T031 [US2] Bake all tiles, look at every one for empty, mirrored or cut-off cells, and bake twice and compare the files; keep `assets/textures/facades/`, and the tests of T028 that need it, out of git until T035
- [X] T032 [US2] After T035: prove the fingerprint test as in quickstart.md "Tiles", write "When baking is needed" into `docs/IMPLEMENTATION_GUIDE.md`, and close REQ-287

### REQ-288, first half: simple forms

- [X] T033 [P] [US2] Create `tests/SimpleBuildingTests.cpp`: over all 18 styles, the form's outline matches the blocks of the plan, setbacks, towers and walkways included; neon and signs keep place and colour; the roof lights of the shed, the warehouse and the factory are there; the same building gives the same form; a wall without a tile gives no form (research.md R11)
- [X] T034 [US2] Create `app/SimpleBuilding.hpp` and `app/SimpleBuilding.cpp`: data-model.md `SimpleForm.walls`, data-model.md `SimpleForm.boxes`, data-model.md `SimpleForm.lights` and data-model.md `SimpleForm.loosePanes` from a building's pieces and blocks; pure; module `simple-buildings`; tag `// REQ-288`
- [X] T035 [US2] Let `tools/building_trial/main.cpp` use the real tiles and forms, make the pictures of all 18 styles at 400 m at noon, and correct what does not match; show them to the user (night follows in US3), and commit `assets/textures/facades/` with its tests only after they approve; a style that cannot be made to match stays at Medium if the user approves it, and is named in the REQ-288 entry of `docs/requirements/building-levels.md`

**Checkpoint**: every style has an accepted simple look by day.

## Phase 5: US3 - The city looks the same at night (P1)

**Goal**: the same windows are lit at every level, and the simple level goes into the game.

**Independent test**: the lit windows of a building of each style at every level are the same; night pictures of the reference views within 5% brightness.

### REQ-288, second half: the window map

- [X] T036 [P] [US3] Create `tests/WindowMapTests.cpp`: over all 18 styles, a pane is lit in data-model.md `SimpleForm.windows` or data-model.md `SimpleForm.loosePanes` exactly when `WindowLit` says so; places in the map never overlap; a demolished building's place is used again
- [X] T037 [US3] Create `app/WindowMap.hpp` and `app/WindowMap.cpp`: places for walls and the texels of data-model.md "Window map", uploaded only where they changed; fill data-model.md `SimpleForm.windows` in `app/SimpleBuilding.cpp` with lit panes and the colour of their light, and light `loosePanes` the same way; tag `// REQ-288` (research.md R4)
- [X] T038 [US3] If T014 found panes whose colour differs, let `assets/shaders/InteriorWindow.fsh` and `app/SimpleBuilding.cpp` take it from the same rounding; check the windows of the building lab too, which uses the same shader; repeat the comparison of T014 and the night pictures of T015 and T017 with the game's classes; close REQ-288

### REQ-289, first half: the simple level in the game

- [X] T039 [P] [US3] Create `tests/BuildingDistrictsTests.cpp` for the parts that need no graphics card: a building is in one district, that of data-model.md `BuildingBatches.district`; data-model.md `District.simple` stays in id order; a change marks only its own district in data-model.md `District.stale`; level changes keep to the time budget, nearest first, changes to buildings never wait, and a camera jump does everything at once
- [X] T040 [US3] Create `app/BuildingDistricts.hpp` and `app/BuildingDistricts.cpp`: data-model.md `District.square` with the size of T018, and data-model.md `District.meshes` joined from the forms of its simple buildings; keep data-model.md `BuildingBatches.district`, data-model.md `District.simple` and data-model.md `District.stale`; module `building-districts`; tag `// REQ-289` (research.md R6, R7)
- [X] T041 [US3] Load the tiles behind the loading screen in `app/BootAssets.hpp` and `app/BootAssets.cpp`, optional and logged when missing, and build their material in `app/GameRenderer.cpp` with the glow of the night that other windows get
- [X] T042 [US3] Use the districts in `app/BuildingBatches.cpp`, `app/CityView.cpp` and `app/CityMassing.cpp`: each finished building keeps its data-model.md `BuildingBatches.form`; it is drawn either by its batches or by its district, never both and never neither, also when it is added, removed, opened or closed
- [X] T043 [US3] Run the trial with the game's classes: SC-001, SC-002 and SC-004 in all four views, noon and night; repeat the shadow pictures of T015, and step the sun through neighbouring pictures to see that every shadow moves in each (FR-012, FR-013); look at a selected building and the minutes around dusk and dawn at each level; correct what misses its target; record the numbers in the REQ-289 entry of `docs/requirements/building-levels.md`

**Checkpoint**: the simple level is in the game. Stutter and faults are not tested yet (US5).

## Phase 6: US4 - Level changes do not catch the eye (P2)

**Goal**: flying and zooming show no jumps.

**Independent test**: the flight of T016 with the game's classes, and the user's check in the game.

- [X] T044 [US4] Repeat the flight of T016 with the game's classes in `tools/building_trial/main.cpp`, also at the camera's highest speed and with small movements at 100 and 400 m; measure the slowest picture after a camera jump and propose a limit; adjust distances and margin in `app/BuildingLevel.hpp` within SC-001
- [ ] T045 [US4] (1 and 2 confirmed by the user on 2026-12-26; 5 and 6, metro and shadows, not reported yet) Hand the user quickstart.md "In the game" 1, 2, 5 and 6, and correct what they find in `app/BuildingLevel.cpp` or `assets/shaders/SimpleFacade.fsh` (SC-007)

## Phase 7: US5 - Changes to buildings show at once (P2)

**Goal**: a building that is opened, built, changed or demolished is right in the next picture, without a stutter.

**Independent test**: the changes of T046 near, at middle distance and far away, with their times.

### REQ-289, second half

- [X] T046 [US5] In `tools/building_trial/main.cpp` open, close, add, change and remove buildings at three distances, one alone and many in one picture, and print the slowest picture against the average (SC-006); check pictures before and after for the building and its neighbours
- [ ] T047 [US5] (done but for the depots, about 70 ms: see `docs/requirements/building-levels.md`) Correct what misses SC-006 in `app/BuildingDistricts.cpp`; measure the time to open the reference city against the build before (SC-008), and make the forms and first districts behind the loading screen in `app/CityView.cpp` with progress shown (FR-017)
- [ ] T048 [US5] (faults done, 3 and 4 confirmed by the user on 2026-12-26; REQ-289 waits for the depots of T047) Run quickstart.md "Faults (agent)" with a missing and with a cut-off catalogue and picture, each logged and drawn at Medium; record it in `docs/requirements/building-levels.md`; hand the user quickstart.md "In the game" 3 and 4; close REQ-289

**Checkpoint**: the MVP is complete.

## Phase 8: Polish (REQ-291)

- [ ] T049 Make the side-by-side pictures of all 18 styles at both distances, noon and night, with `tools/building_trial/main.cpp`, and show them to the user for approval (SC-003)
- [ ] T050 [P] Bring REQ-116, REQ-117 and REQ-118 in `docs/requirements/buildings-and-kit.md` up to date, and add the design decisions to `docs/DECISIONS.md`
- [ ] T051 [P] Build the release bundle locally with the target `scripts/release.ps1` uses, without publishing; check that it holds `textures/facades/` and both new shaders, and record its size in `docs/requirements/building-levels.md`
- [ ] T052 Run a last full measurement against SC-001 to SC-008, check that `git diff` shows no change in `sim/` since T004 (FR-018) and that a clean copy of the public repository builds and passes its tests (FR-019), close REQ-291 in `docs/requirements/building-levels.md`, tick `specs/005-building-lod/tasks.md`, and report the results to the user

## Dependencies and order

- T001-T004, then the trial T005-T020. **Nothing after T019 starts without the user's go-ahead.**
- US1: REQ-286 and REQ-290 do not depend on each other or on US2.
- US2 needs only the trial. It can run beside US1. T032 waits for T035, where the user approves the tiles.
- US3 needs US1 (REQ-286) and US2.
- US4 and US5 need US3 and can go in either order; the MVP needs US5.
- Polish needs all stories. T052 needs the user's checks of T035, T045, T048 and T049.

## Parallel opportunities

- Setup: T002 and T003.
- Trial: T005 and T006; then T007 and T008. T010 beside T011 once T009 stands, if they are in files of their own.
- US1: T021 and T025; the whole of REQ-290 beside REQ-286, except for `app/CityStatic.cpp`.
- US2: T028 and T033; all of US2 beside US1, in its own worktree.
- US3: T036 and T039. Polish: T050 and T051.

## Strategy

The trial comes first because it can stop the feature. US1 alone is a useful first delivery: faster, and no risk to the look. The MVP is US1, US2, US3 and US5 together (T048), because only the simple level reaches 33 ms, and it is not finished before changes to buildings and faults are tested. After every "Close REQ-XXX" the game builds and plays, so work can stop there.
