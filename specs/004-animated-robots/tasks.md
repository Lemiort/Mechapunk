# Tasks: Animated Robots

**Input**: [plan.md](./plan.md), [spec.md](./spec.md), [research.md](./research.md), [data-model.md](./data-model.md), [contracts/robot-assets.md](./contracts/robot-assets.md), [contracts/same-city.md](./contracts/same-city.md), [quickstart.md](./quickstart.md)

**Tests**: included (constitution, plan). Write a story's tests first and see them fail.

**Rules for every commit**

- Run quickstart.md "Every step (agent)": build, ctest, budget; for tasks in `sim/` also the quick run.
- `sim/include/mechapunk/sim/World.hpp` never grows: it has about 30 tokens left.
- A new source or test file is listed in `sim/CMakeLists.txt`, `CMakeLists.txt` or `tests/CMakeLists.txt` and in `scripts/context_budget.py` in the same task.
- Tag code, tests and scripts with their REQ; regenerate `docs/TRACE_REPORT.md` when a tag or registry file changes.
- Commit to `master` and push. NEE only by pull request. Never drive or screenshot the game window.
- No file from `export/Animations` or `source/clips` of the model folder (Mixamo) enters the repository. Nothing goes into `assets/robots/` before T036.
- Scripts only read the user's model folder and write elsewhere.

**"Close REQ-XXX"** means: run the `reviewer` agent; move the entry to Implemented rules in `docs/requirements/animated-robots.md`; update `docs/REQUIREMENTS.md`, `docs/IMPLEMENTATION_GUIDE.md`, `ROADMAP.md`, `scripts/trace_report.py`, `docs/MODULES.md`, `docs/DECISIONS.md`, the trace report and `graphify-out/`; commit and push.

## Phase 1: Setup (registry, one commit)

- [X] T001 Create `docs/requirements/animated-robots.md` with open entries REQ-277 to REQ-284, scope from the table in plan.md, in the registry's step format (Status, Module(s), Save change: yes for REQ-279 only, Depends on, Do, Tests, Check, Open files)
- [X] T002 [P] In `docs/REQUIREMENTS.md` add the feature row, the eight open rows, and the new ranges and counts in the intro
- [X] T003 [P] Add the eight steps to "Recommended next" in `ROADMAP.md` and section 8 of `docs/IMPLEMENTATION_GUIDE.md`, and to `RECOMMENDED_ORDER` in `scripts/trace_report.py`; extend the REQ ranges in both documents; note at REQ-259 to REQ-261 in `docs/requirements/building-lab.md` that the robot in the lab waits for REQ-284
- [X] T004 Regenerate `docs/TRACE_REPORT.md`, run ctest, commit with `specs/004-animated-robots/` and `CLAUDE.md`, and push

## Phase 2: Foundational (blocks the stories)

**Purpose**: know that robots made of parts can be drawn fast enough and move well (REQ-277), and give items the words for parts and clothes (REQ-278). The two halves do not depend on each other.

### REQ-277: the trial

- [X] T005 [P] Create `scripts/make_robot_clips.py`, run in Blender: put `Walk_Loop`, `Idle_Loop`, `Sitting_Idle_Loop` and the first frame of `LayToIdle` from the two CC0 packs onto the robots' skeleton, bake pistons and skirt bones with the model's own scripts, keep `Walk` in place and write its stride, and export `clips.glb` as contracts/robot-assets.md describes; tag `# REQ-277` (research.md R7)
- [X] T006 Render each clip of T005 on all 4 bodies in trousers, a skirt and the long coat, with a chair 0.45 m high and a bed; look at feet, shoulders and skirts, and correct `scripts/make_robot_clips.py` or make the pose by hand until they are acceptable
- [X] T007 [P] Create `scripts/pack_robot_parts.py`, plain Python with Pillow (no Blender needed): read the exported parts and `parts.json` and write `.mpart` files, packed pictures with borders, their half-size copies and `catalogue.json` as contracts/robot-assets.md describes, for all parts or for a list; tag `# REQ-277` (research.md R4, R6)
- [X] T008 [P] Create `tests/RobotAssetsTests.cpp` with a tiny part file written by the test: reading gives back its fits, levels, joints and weights; a wrong version, a cut-off file and an index or joint out of range are refused with a reason
- [X] T009 Create `app/RobotAssets.hpp` and `app/RobotAssets.cpp`: read the catalogue and part files into NEE's `ModelData`, one per fit, with joints matched by name to the skeleton of `clips.glb`; pure CPU work; module `robot-assets`; tag `// REQ-277`
- [X] T010 [P] Create `tests/RobotCrowdsTests.cpp` for the parts that need no graphics card: the level errors give the switching heights of research.md R2, and the dropped parts follow R3, with head, chest and legs kept until only the chest is left
- [X] T011 Create `app/RobotCrowds.hpp` and `app/RobotCrowds.cpp`: one crowd for each part and fit, all with one shared `BakedClips` built on the stand-in body and the same level errors; take robots as look, place, clip and time, leave out parts by height, refill the crowds each frame in the order of robot ids, and skip empty crowds; module `robot-crowds`; tag `// REQ-277` (research.md R2, R3, R8)
- [X] T012 Create `tools/robot_trial/main.cpp` and the target `mechapunk-robot-trial` in `CMakeLists.txt`: a hidden window, the options and the report of quickstart.md "The trial", box figures or parts, three fixed views with shadows, and a picture for each view; module `robot-trial`
- [X] T013 Pack a few outfits outside the repository, repeated under other names until there are about 250 crowds, run both figures of the trial, and write times, graphics memory and what the pictures show into the REQ-277 entry of `docs/requirements/animated-robots.md`. Check: all parts of a robot on one level, no bleeding between pictures, one dot for each far robot
- [X] T014 (not triggered: parts were faster in every view) Stop rule: if parts take longer than boxes in any view, merge levels 4 and 5 of each look into one model while loading, in `app/RobotCrowds.cpp`, and repeat T013. If that is not enough either, stop and bring the numbers to the user. If NEE must change, prepare a pull request for the user to merge
- [X] T015 Settle the numbers of research.md R2 and R3 and correct `specs/004-animated-robots/contracts/robot-assets.md` where the trial changed the format; close REQ-277

### REQ-278: the wardrobe

- [X] T016 [P] Create `tests/WardrobeTests.cpp`: every design has a name of its own; every suit and outfit names existing designs; there are 64 outfits and 60 for new robots; the clear raincoat's 4 are the ones left out; a look chosen for a robot is always a valid outfit of one style; the same seed and id always give the same look; over 1,000 robots every outfit for new robots appears; a suit that hides the hair comes without hair
- [X] T017 [P] In `tests/ItemTests.cpp` add: the names, prices and materials of body parts and garments; neither stacks; the item index finds what is on a robot
- [X] T018 In `sim/include/mechapunk/sim/Items.hpp` and `sim/src/Items.cpp` add the new values of data-model.md `Item.kind`, data-model.md `Item.material` and data-model.md `Item.place`, and the field data-model.md `Item.design`; tag `// REQ-278` (research.md R11)
- [X] T019 Create `sim/include/mechapunk/sim/Wardrobe.hpp` and `sim/src/Wardrobe.cpp`: the tables Design, Suit and Outfit of data-model.md "Tables in the simulation", filled from the export's `parts.json`; finding the outfit for a set of designs; choosing a look with a generator for each robot; module `wardrobe`; tag `// REQ-278` (research.md R12, R13)
- [X] T020 Close REQ-278 in `docs/requirements/animated-robots.md`

**Checkpoint**: the drawing is known to be fast enough, and a look can be chosen.

## Phase 3: US2 - What a robot is made of and wears are its items (P1)

**Goal**: every robot has its body parts and a suit on it, saved with the city, and nothing else in the city changes.

**Independent test**: generate, save and load a city and compare the items on each robot; contracts/same-city.md.

### REQ-279: robots get their items

- [X] T021 [US2] Keep a copy of the runner built before this phase outside the repository, and create `scripts/compare_saves.py` as contracts/same-city.md describes, tried on two equal saves and on one changed by hand; tag `# REQ-279`
- [X] T022 [P] [US2] Create `tests/DressingTests.cpp`: every robot of a new city and every newcomer has a full set and one suit, owned by it; a scrapped robot leaves none; items stay sorted by id; a robot's free hands do not change; items survive a save and a load
- [X] T023 [P] [US2] In `tests/ValidationTests.cpp` add one broken state for each of the five points of data-model.md "Rules checked on load", each refused with its own message
- [X] T024 [US2] Create `sim/src/Dressing.cpp`, declared in `sim/include/mechapunk/sim/Wardrobe.hpp`: give a robot its items, with data-model.md `Item.count`, data-model.md `Item.condition` and data-model.md `Item.owner` as set there, and take them away; module `dressing`; tag `// REQ-279`
- [X] T025 [US2] Call it in `sim/src/Generation.cpp` after `StockCity`, and in `sim/src/LifeCycle.cpp` after a newcomer's plates and cups and when a robot is scrapped (data-model.md "Life of an item on a robot")
- [X] T026 [US2] In `sim/src/Save.cpp` name the new values, designs by name; create `sim/src/ValidationItems.cpp` and call it from `sim/src/Validation.cpp`
- [X] T027 [US2] Raise `kCurrentSaveVersion` and `kOldestSupportedSaveVersion` to 84 and `kGameVersion` to 0.84.0 in `sim/include/mechapunk/sim/Save.hpp`; replace `tests/fixtures/saves/v83-city.json` with `v84-city.json` by the constitution's command, with its row in `tests/fixtures/saves/README.md` and `tests/SaveFixtureTests.cpp`
- [X] T028 [US2] Run all three cases of contracts/same-city.md against the runner of T021 (SC-008), and a city of 10,000 saved and loaded (SC-009); update REQ-263 and the text "nothing reads them" in `docs/requirements/robots-and-bodies.md`; close REQ-279

**Checkpoint**: robots own what they wear. The game looks as before.

## Phase 4: US1 - The city is full of robot characters (P1)

**Goal**: every robot in every view is drawn from its items.

**Independent test**: quickstart.md "In the game" 1, 2, 5 and 6.

### REQ-280: the parts in the repository

- [X] T029 [US1] Pack all parts and the clips with `scripts/pack_robot_parts.py` and `scripts/make_robot_clips.py` into a folder outside the repository, and put all 64 outfits together in Blender beside the finished characters, as `check_robots.py` did for seven; record the differences in the REQ-280 entry of `docs/requirements/animated-robots.md`, and correct any outfit with gaps or body showing through
- [ ] T030 [US1] In `tests/RobotAssetsTests.cpp` add the four checks of contracts/robot-assets.md "Checks", run on `assets/robots/`; until T036 commits that folder it is only on the development PC, so commit this test with T036

### REQ-281: loading and drawing them

- [ ] T031 [P] [US1] Create `tests/RobotLookTests.cpp`: each outfit gives the parts and fits of the catalogue; another garment that fits gives another look; a missing part gives another of the same sort, or no garment
- [ ] T032 [US1] Create `app/RobotLook.hpp` and `app/RobotLook.cpp`: from a robot's items to part and fit numbers through the outfit table; module `robot-look`; tag `// REQ-281` (research.md R13)
- [ ] T033 [US1] In `app/BootAssets.hpp` and `app/BootAssets.cpp` load the catalogue, parts, clips and half-size pictures on the loader's threads, optional for each file; in `app/RobotCrowds.cpp` build the models a few for each picture so the loading screen keeps moving; log a part that fails (FR-026, FR-029)
- [ ] T034 [US1] Copy `assets/robots/` beside the game and into the bundle in `CMakeLists.txt`; commit it with T036

### REQ-282: the city shows them

- [ ] T035 [US1] In `app/SimulationHost.hpp` and `app/SimulationHost.cpp` publish every robot's look, one copy shared by frames until the population or a robot's items change (FR-007)
- [ ] T036 [US1] After T013 to T015, T029 and T030 pass: add `assets/robots/` with `CREDITS.md` in one commit; check its size and that no Mixamo clip is in it; close REQ-280. Ask the user before this push, since the size stays in the repository for good
- [ ] T037 [US1] In `app/CityView.cpp` and `app/CityRobots.cpp` submit walkers, riders, drivers and the robots of the open floor to `RobotCrowds` in place of `RobotFigure`, with today's place, direction and size; seats and beds from the room's spots; the markers for picking stay as they are (FR-009, FR-013, FR-019)
- [ ] T038 [US1] Draw the selected robot on its own in `app/RobotCrowds.cpp`, in the highlight colour and 1.2 times as large (FR-020, research.md R9)
- [ ] T039 [US1] Close REQ-281 in `docs/requirements/animated-robots.md`

**Checkpoint**: robots stand, sit, lie and walk in the city, with a simple walk.

## Phase 5: US3 - Movement fits the game's speed (P1)

**Goal**: legs follow the ground, a pause holds still, fast-forward does not flicker.

**Independent test**: quickstart.md "In the game" 3.

- [ ] T040 [P] [US3] Create `tests/RobotMotionTests.cpp`: one stride of ground is one round of the walking clip; paused time does not move; two robots side by side differ; above a quarter of a stride for each picture the legs keep a steady pace; every place a robot can be in gives the right clip
- [ ] T041 [US3] Create `app/RobotMotion.hpp` and `app/RobotMotion.cpp`, pure: clip and time from what the robot does, the distance walked, real seconds and its id; module `robot-motion`; tag `// REQ-282` (research.md R8)
- [ ] T042 [US3] Use it in `app/CityView.cpp` and `app/CityRobots.cpp`, with real seconds that stop while the city is paused; check SC-007 by calculation from stride and speed; close REQ-282 with its pending user checks, and hand the user quickstart.md "In the game" 1 to 6

**Checkpoint**: MVP. The city is full of moving robots made of their items.

## Phase 6: US4 - Big cities stay smooth (P2)

**Goal**: 10,000 robots cost no more time per picture than box figures, and at most 1 GB of graphics memory.

**Independent test**: quickstart.md "The trial" with the real parts, and "In the game" 4 and 7.

### REQ-283: full-size pictures only up close

- [ ] T043 [P] [US4] Create `tests/RobotPicturesTests.cpp`: which parts want full size for given heights; a part near the limit does not switch back and forth; the total never passes the budget, nearest robots first
- [ ] T044 [US4] Create `app/RobotPictures.hpp` and `app/RobotPictures.cpp`: load full-size pictures in the background for parts of robots taller than about 300 pixels, exchange them in the materials, and let them go when unused; module `robot-pictures`; tag `// REQ-283` (research.md R5)
- [ ] T045 [US4] Run the trial with the real parts and looks; record SC-002, SC-003 and SC-004 (memory, and the start of the game against the build before) in the REQ-283 entry of `docs/requirements/animated-robots.md`; correct what misses its target; close REQ-283 and hand the user quickstart.md "In the game" 4 and 7

**Checkpoint**: big cities are as smooth as before.

## Phase 7: US5 - The game stays easy to get and to build (P3)

**Goal**: a download of at most 270 MB, and a build from the public repository alone.

**Independent test**: T046 and T047.

- [ ] T046 [US5] Build the release bundle locally with the CMake target `scripts/release.ps1` uses, without publishing; record its size (SC-005) in the REQ-280 entry of `docs/requirements/animated-robots.md`
- [ ] T047 [US5] Clone the public repository into an empty folder, build it, run ctest and the trial there; search the history of both repositories for Mixamo clips; start with one `.mpart` file renamed and read the log (spec US5 scenarios 2 to 4); record it in the same entry

## Phase 8: Polish

### REQ-284: the box figure goes

- [ ] T048 After the user has confirmed quickstart.md "In the game" 1 to 7: remove `RobotFigure`, `FigureBody` and `FigureBodyOf` from `app/Props.hpp`, `app/Props.cpp` and `app/CityViewInternal.hpp`, the robot models from `assets/models/robot` and `app/BootAssets.cpp`, `tests/FigureTests.cpp`, and the boxes of `tools/robot_trial/main.cpp`; keep what the lab or other props still use
- [ ] T049 [P] Mark REQ-066 in `docs/requirements/robots-and-bodies.md` and the figure part of REQ-016 in `docs/requirements/gangs-and-crime.md` as not shown for now; rewrite REQ-259 to REQ-261 in `docs/requirements/building-lab.md` for the new robots
- [ ] T050 [P] Add the two animation libraries to the credits in `docs/PLAYER_README.md` and `README.md`
- [ ] T051 Close REQ-284 in `docs/requirements/animated-robots.md`; tick this file; report to the user the results against SC-001 to SC-010 and what comes later: a colour for each item, robots changing clothes and parts, and the state of the body on the figure

## Dependencies and order

- T001-T004 first. Then REQ-277 (T005-T015) and REQ-278 (T016-T020), in any order or side by side.
- US2 needs REQ-278 only.
- US1 needs REQ-277 and US2. T036 is the one commit of the assets; T037 needs it.
- US3 needs US1. US4 needs US3 for its final numbers. US5 needs US1.
- T048 needs the user's checks.

## Parallel opportunities

- Setup: T002 and T003.
- Foundational: T005 and T007; T008 and T010; the whole of REQ-278 beside REQ-277, in its own worktree.
- US2: T022 and T023. US1: T031 beside T029. Polish: T049 and T050.
- US2 touches only `sim/` and can run while the trial is being built. Do not measure while another build or test runs.

## Strategy

The trial comes first because it can still change the format. The MVP is US2, US1 and US3 together (up to T042): items without figures show nothing, and figures without movement look broken. After every "Close REQ-XXX" the game builds, plays and saves, so work can stop there; until T048 the box figure is still in the code.
