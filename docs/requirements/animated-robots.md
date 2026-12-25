# Animated robots

Robots drawn from body parts and clothes that are items of the city, animated, with levels of detail.

REQ coverage: REQ-277..REQ-284 (REQ-279..REQ-284 open).

What and why: robots are drawn today as figures of plain boxes (`RobotFigure`; REQ-066 and the figure part of REQ-016). This feature gives every robot body parts and clothes as saved items of the city, like its cups and tools (REQ-102..REQ-108), and draws it from them with animation and levels of detail; the same robot looks the same every time they meet it. Movements come from two CC0 animation packs; no Mixamo file enters the repository. The specification, design, contracts and task list live in `specs/004-animated-robots/`: spec.md, plan.md (the steps AR1 to AR8 below are its table), research.md, data-model.md, quickstart.md, contracts/robot-assets.md, contracts/same-city.md and tasks.md - the task numbers (T001..T051) in the entries below refer to that tasks.md. The box figures stay until AR6 lands (REQ-282); AR2 and AR3 do not depend on AR1.

## Implemented rules

- REQ-277 | Robots can be drawn from packed parts: `scripts/pack_robot_parts.py` turns the exported parts into `.mpart` files, one picture set a part and `catalogue.json`; `scripts/make_robot_clips.py` puts `Walk`, `Stand`, `Sit` and `Lie` of the two CC0 libraries onto the robots' skeleton as `clips.glb`; `robot-assets` reads them, `robot-crowds` keeps one instanced crowd for each part and fit and leaves small parts out by the robot's height on screen. Trial (2026-12-25; RTX 5070 Ti, 1600x900, 10,000 robots, all 64 outfits from 103 parts in 286 crowds, medians of 120 frames, other programs using the card), processor / graphics card: city view boxes 169-199 / 83-101 ms, parts 4-5 / 3 ms; district boxes 155-178 / 76-92 ms, parts 13 / 25-26 ms; street boxes 141-146 / 63-66 ms, parts 13-14 / 26-27 ms. Parts are faster in every view, so levels 4 and 5 stay apart. The half-size pictures take 349 MiB by size (full size 1398 MiB); the measured free graphics memory varied too much between runs to tell anything. All four clips load and pose the parts in the engine. In Blender on the four bodies in trousers, a skirt and the long coat they are acceptable: a sitting robot's hips meet a seat 0.45 m high; lying, the skirt bones follow the hips, because the simulated cloth was thrown up; a bed was not modelled, the floor stood for it. | scripts/pack_robot_parts.py, scripts/make_robot_clips.py, app/RobotAssets.hpp, app/RobotAssets.cpp, app/RobotCrowds.hpp, app/RobotCrowds.cpp, tools/robot_trial/main.cpp, tools/robot_trial/Figures.hpp, tools/robot_trial/Figures.cpp, tests/RobotAssetsTests.cpp, tests/RobotCrowdsTests.cpp
- REQ-278 | Robots can have body parts and clothes as items of the city. `Item` gains the kinds `BodyPart` and `Garment` (neither stacks, each with the one material it is made of - steel, fabric), the place `Worn` whose `where` is the robot it dresses, and a `design` field naming the part or garment; the design is not part of a save yet, and a later task gives saved items their designs and raises the version. The new `wardrobe` module holds the tables of data-model.md: 77 designs (34 body parts, 43 garments), 19 suits and 64 outfits, of which 60 are for new robots - the clear raincoat's four are left out until the engine can draw see-through crowds (research.md R10). `FindOutfit` matches a set of designs to an outfit; `ChooseLook` draws each robot's look from its own generator `Pcg32::FromSeed(seed, 12 + robotId)`, so the same seed and id always give the same look, a look depends on no robot that arrived before, and no existing draw moves (research.md R12). A suit whose hat or hood hides the hair - Street, ShirtJoggers, RainRunner and Detective - comes without hair (research.md R13). | sim/include/mechapunk/sim/Wardrobe.hpp, sim/src/Wardrobe.cpp, sim/include/mechapunk/sim/Items.hpp, sim/src/Items.cpp, sim/src/Save.cpp, tests/WardrobeTests.cpp, tests/ItemTests.cpp

## Open and paused steps

#### REQ-279 (Open): AR3 - Every robot gets its items; saved and checked, save version 84

- Status: Open (planned; dispatchable)
- Module(s): dressing (new); items, generation, life-cycle, saves, validation
- Save change: yes (v84; `kGameVersion` 0.84.0)
- Depends on: nothing (REQ-278 landed)
- Do: (T021-T028) (1) Keep a copy of the runner built before this phase outside the repository, and create `scripts/compare_saves.py` as contracts/same-city.md describes, tried on two equal saves and on one changed by hand. (2) `sim/src/Dressing.cpp`, declared in `sim/include/mechapunk/sim/Wardrobe.hpp`: give a robot its items, with `Item.count`, `Item.condition` and `Item.owner` as data-model.md sets, and take them away. (3) Call it in `sim/src/Generation.cpp` after `StockCity`, and in `sim/src/LifeCycle.cpp` after a newcomer's plates and cups and when a robot is scrapped (data-model.md "Life of an item on a robot"). (4) `sim/src/Save.cpp` names the new values, designs by name; create `sim/src/ValidationItems.cpp` and call it from `sim/src/Validation.cpp`. (5) Raise `kCurrentSaveVersion` and `kOldestSupportedSaveVersion` to 84 and `kGameVersion` to 0.84.0 in `sim/include/mechapunk/sim/Save.hpp`; replace `tests/fixtures/saves/v83-city.json` with `v84-city.json` (`mechapunk-sim --seed 11 --robots 100 --minutes 28440 --save tests/fixtures/saves/v84-city.json`), with its row in `tests/fixtures/saves/README.md` and `tests/SaveFixtureTests.cpp`. (6) Run all three cases of contracts/same-city.md against the runner of (1) (SC-008), and a city of 10,000 saved and loaded (SC-009); update REQ-263 and the text "nothing reads them" in `docs/requirements/robots-and-bodies.md`; close.
- Tests: `tests/DressingTests.cpp`: every robot of a new city and every newcomer has a full set and one suit, owned by it; a scrapped robot leaves none; items stay sorted by id; a robot's free hands do not change; items survive a save and a load. `tests/ValidationTests.cpp`: one broken state for each of the five points of data-model.md "Rules checked on load", each refused with its own message.
- Check: build, ctest, the quick run, and the comparison of contracts/same-city.md - all three cases plus the 10,000 robot save and load.
- Open files: `specs/004-animated-robots/data-model.md` ("Life of an item on a robot", "Rules checked on load"), `contracts/same-city.md`; `sim/include/mechapunk/sim/Save.hpp`, `sim/src/Save.cpp`, `sim/src/Generation.cpp`, `sim/src/LifeCycle.cpp`, `sim/src/Validation.cpp`, `tests/fixtures/saves/`.

#### REQ-280 (Open): AR4 - All parts packed and in the repository, with credits

- Status: Open (planned; waits for REQ-277)
- Module(s): the new `assets/robots/` folder (no module yet); the scripts of AR1
- Save change: no
- Depends on: REQ-277 (the trial settles the format first; every version stays in the repository for good)
- Do: (T029, T030, T034, T036, T046, T047) (1) Pack all parts and the clips with `scripts/pack_robot_parts.py` and `scripts/make_robot_clips.py` into a folder outside the repository, and put all 64 outfits together in Blender beside the finished characters, as `check_robots.py` did for seven; record the differences in this entry, and correct any outfit with gaps or body showing through. (2) The four checks of contracts/robot-assets.md "Checks" in `tests/RobotAssetsTests.cpp`, run on `assets/robots/`; until the assets commit that folder is only on the development PC, so the test is committed with it. (3) Copy `assets/robots/` beside the game and into the bundle in `CMakeLists.txt`, committed with the assets commit. (4) After the trial (T013 to T015), (1) and (2) pass: add `assets/robots/` with `CREDITS.md` in one commit; check its size and that no Mixamo clip is in it; ask the user before this push, since the size stays in the repository for good; close. (5) Build the release bundle locally with the CMake target `scripts/release.ps1` uses, without publishing; record its size (SC-005, at most 270 MB) in this entry. (6) Clone the public repository into an empty folder, build it, run ctest and the trial there; search the history of both repositories for Mixamo clips; start with one `.mpart` file renamed and read the log (spec US5 scenarios 2 to 4); record it in this entry.
- Tests: the four checks of contracts/robot-assets.md "Checks" in `tests/RobotAssetsTests.cpp`, on `assets/robots/`.
- Check: build, ctest (`ctest -R RobotAssets` passes), the release bundle at most 270 MB, and `git log --all --stat -- assets/robots` shows no Mixamo file (quickstart.md "Assets").
- Open files: `specs/004-animated-robots/contracts/robot-assets.md`, `spec.md` (US5 scenarios 2 to 4); the user's model folder, read only.

#### REQ-281 (Open): AR5 - Loading the parts, and the crowds that draw them

- Status: Open (planned; waits for REQ-277, REQ-279 and the assets commit of REQ-280)
- Module(s): robot-look (new); robot-crowds, robot-assets, boot-assets, view-robots
- Save change: no
- Depends on: REQ-277 and REQ-279 (US1 needs both); the assets commit of REQ-280 before robots are submitted
- Do: (T031-T033, T039) (1) `app/RobotLook.hpp/.cpp`: from a robot's items to part and fit numbers through the outfit table (research.md R13). (2) `app/BootAssets.hpp/.cpp`: load the catalogue, parts, clips and half-size pictures on the loader's threads, optional for each file; in `app/RobotCrowds.cpp` build the models a few for each picture so the loading screen keeps moving; log a part that fails (FR-026, FR-029). (3) Close at the US1 checkpoint, after the city shows them (T035 to T038 of tasks.md, under REQ-282): the checkpoint is robots stand, sit, lie and walk in the city, with a simple walk.
- Tests: `tests/RobotLookTests.cpp`: each outfit gives the parts and fits of the catalogue; another garment that fits gives another look; a missing part gives another of the same sort, or no garment.
- Check: build, ctest.
- Open files: `specs/004-animated-robots/research.md` (R9, R13), `spec.md` (FR-010, FR-011, FR-013, FR-021, FR-023..026, FR-029); `app/BootAssets.hpp`, `app/RobotCrowds.cpp`.

#### REQ-282 (Open): AR6 - The city shows them: streets, trains, floors, movement, selection

- Status: Open (planned; waits for REQ-281)
- Module(s): robot-motion (new); view-robots, simulation-host, rendering
- Save change: no
- Depends on: REQ-281 (US3 needs US1; the assets commit of REQ-280 before robots are submitted)
- Do: (T035, T037, T038, T040-T042) (1) `app/SimulationHost.hpp/.cpp`: publish every robot's look, one copy shared by frames until the population or a robot's items change (FR-007). (2) `app/CityView.cpp` and `app/CityRobots.cpp`: submit walkers, riders, drivers and the robots of the open floor to `RobotCrowds` in place of `RobotFigure`, with today's place, direction and size; seats and beds from the room's spots; the markers for picking stay as they are (FR-009, FR-013, FR-019). (3) Draw the selected robot on its own in `app/RobotCrowds.cpp`, in the highlight colour and 1.2 times as large (FR-020, research.md R9). (4) `app/RobotMotion.hpp/.cpp`, pure: clip and time from what the robot does, the distance walked, real seconds and its id (research.md R8). (5) Use it in `app/CityView.cpp` and `app/CityRobots.cpp`, with real seconds that stop while the city is paused; check SC-007 by calculation from stride and speed; close with its pending user checks, and hand the user quickstart.md "In the game" 1 to 6.
- Tests: `tests/RobotMotionTests.cpp`: one stride of ground is one round of the walking clip; paused time does not move; two robots side by side differ; above a quarter of a stride for each picture the legs keep a steady pace; every place a robot can be in gives the right clip.
- Check: build, ctest; the user checks quickstart.md "In the game" 3, and 1, 2, 5 and 6 are handed over at the close.
- Open files: `specs/004-animated-robots/research.md` (R8, R9), `spec.md` (FR-007, FR-009, FR-015..020, SC-007); `app/CityView.cpp`, `app/CityRobots.cpp`, `app/SimulationHost.hpp`, `app/RobotCrowds.cpp`.

#### REQ-283 (Open): AR7 - Full-size pictures only for robots seen up close

- Status: Open (planned; waits for REQ-282)
- Module(s): robot-pictures (new)
- Save change: no
- Depends on: REQ-282 (US4 needs US3 for its final numbers)
- Do: (T043-T045) (1) `app/RobotPictures.hpp/.cpp`: load full-size pictures in the background for parts of robots taller than about 300 pixels, exchange them in the materials, and let them go when unused (research.md R5). (2) Run the trial with the real parts and looks; record SC-002, SC-003 and SC-004 (memory, and the start of the game against the build before) in this entry; correct what misses its target; close, and hand the user quickstart.md "In the game" 4 and 7.
- Tests: `tests/RobotPicturesTests.cpp`: which parts want full size for given heights; a part near the limit does not switch back and forth; the total never passes the budget, nearest robots first.
- Check: build, ctest; the trial (quickstart.md "The trial") with the real parts; a 10,000 robot city costs at most 1 GB of graphics memory and no more time per picture than box figures.
- Open files: `specs/004-animated-robots/research.md` (R5), `spec.md` (SC-002..004); `app/RobotCrowds.cpp` (the materials the pictures go into).

#### REQ-284 (Open): AR8 - The box figure goes; registry, tests and release brought up to date

- Status: Open (planned; waits for REQ-282 and the user's checks)
- Module(s): rendering (Props, CityViewInternal), building-lab, robots-and-bodies, gangs-and-crime (registry updates)
- Save change: no
- Depends on: REQ-282; the user has confirmed quickstart.md "In the game" 1 to 7
- Do: (T048-T051) (1) After the user has confirmed quickstart.md "In the game" 1 to 7: remove `RobotFigure`, `FigureBody` and `FigureBodyOf` from `app/Props.hpp`, `app/Props.cpp` and `app/CityViewInternal.hpp`, the robot models from `assets/models/robot` and `app/BootAssets.cpp`, `tests/FigureTests.cpp`, and the boxes of `tools/robot_trial/main.cpp`; keep what the lab or other props still use. (2) Mark REQ-066 in `docs/requirements/robots-and-bodies.md` and the figure part of REQ-016 in `docs/requirements/gangs-and-crime.md` as not shown for now; rewrite REQ-259 to REQ-261 in `docs/requirements/building-lab.md` for the new robots. (3) Add the two animation libraries to the credits in `docs/PLAYER_README.md` and `README.md`. (4) Close; tick `specs/004-animated-robots/tasks.md`; report to the user the results against SC-001 to SC-010 and what comes later: a colour for each item, robots changing clothes and parts, and the state of the body on the figure.
- Tests: none new; the removal keeps the build and ctest green (`FigureTests` goes with the figure).
- Check: build, ctest; the user's confirmation of quickstart.md "In the game" 1 to 7 comes first.
- Open files: `app/Props.hpp`, `app/Props.cpp`, `app/CityViewInternal.hpp`, `app/BootAssets.cpp`, `tools/robot_trial/main.cpp`, `assets/models/robot/`, `tests/FigureTests.cpp`, `docs/requirements/building-lab.md` (REQ-259..261), `docs/requirements/robots-and-bodies.md` (REQ-066), `docs/requirements/gangs-and-crime.md` (REQ-016).