# Tasks: Object Viewer

**Input**: [plan.md](./plan.md), [spec.md](./spec.md), [research.md](./research.md), [data-model.md](./data-model.md), [contracts/viewer-program.md](./contracts/viewer-program.md), [quickstart.md](./quickstart.md)

**Tests**: included (constitution, plan). Write a step's tests first and see them fail.

**Read for each task**: its step (W1 to W8) in plan.md "The steps" and its REQ entry in `docs/requirements/building-lab.md`. They hold the details that are not repeated here.

**Rules for every commit**

- Run quickstart.md "Every step (agent)": build, ctest, budget.
- `sim/`, saves, building generation and the game's picture do not change (FR-029). `app/CityView.hpp` does not grow.
- A new source or test file is listed in `CMakeLists.txt` or `tests/CMakeLists.txt` and in `scripts/context_budget.py` in the same task.
- Tag code and tests with their REQ; regenerate `docs/TRACE_REPORT.md` when a tag or registry file changes.
- Commit to `master` and push. NEE only by pull request. Never drive or screenshot a visible window; `--pictures` and the trial tools draw in hidden ones.
- Work on a copy of the user's save. It never enters the repository.

**"Close REQ-XXX"** means: run the `reviewer` agent; mark the entry Implemented in `docs/requirements/building-lab.md`; update `docs/REQUIREMENTS.md`, `docs/IMPLEMENTATION_GUIDE.md`, `ROADMAP.md`, `scripts/trace_report.py`, `docs/MODULES.md`, `docs/DECISIONS.md` where they change, the trace report and `graphify-out/`; commit and push.

## Phase 1: Setup

- [X] T001 Commit `specs/006-object-viewer/`, `CLAUDE.md` and the updated registry files, then run `graphify update .` and check on the fresh `graphify-out/GRAPH_REPORT.md` that no other module depends on the functions the plan moves out of `CityView` (plan.md "Gate 1")
- [X] T002 Before any code moves, save the reference pictures of quickstart.md "The game's picture is unchanged" with `tools/building_trial/main.cpp` into a folder outside the repository, and give `tools/building_trial/main.cpp` an option `--draws <file>` that writes the mesh, position and material of everything the city view draws for sites, parks, platforms and depots, sorted; save that file for the reference city with the pictures, and use a second city for any of these objects the first one lacks

## Phase 2: Foundational - the list and the draws (blocks every story)

**Purpose**: know every object and what it draws, without a window. The game looks the same.

### REQ-258 (W1): the list

- [X] T003 [P] Create `tests/ObjectListTests.cpp`: the uniqueness of data-model.md `Object.name`, one entry for each data-model.md `Object.source`, the group of each as in data-model.md `Object.group`, data-model.md `Object.used` by the rule of each group given there, and data-model.md `Object.hasModel`; finding an object by name, by `group/name`, and by part of a name
- [X] T004 Move the body of `CityView::ForEachPart` from `app/CityInteriors.cpp` into `app/Props.hpp` and `app/Props.cpp` as `ForEachPropPart`, unchanged; the member calls it
- [X] T005 Find out why `brace` never appears in example buildings, in `app/BuildingOrnaments.cpp` and `app/SimpleBuilding.cpp`, and confirm `spire` and the 44 prop kinds; write the result into the REQ-258 entry of `docs/requirements/building-lab.md` (research.md R3)
- [X] T006 Create `app/ObjectList.hpp` and `app/ObjectList.cpp`: every object with data-model.md `Object.group`, data-model.md `Object.name`, data-model.md `Object.source`, data-model.md `Object.used` and data-model.md `Object.hasModel`, and the search; module `object-list`
- [X] T007 Close REQ-258 in `docs/requirements/building-lab.md`

### REQ-259 (W2): the draws

- [ ] T008 [P] Create `tests/ObjectDrawsTests.cpp` with the tests of the REQ-259 entry, for the new functions only; a sign draws its poster
- [ ] T009 Create `app/ObjectDraws.hpp` and `app/ObjectDraws.cpp`: the draw of data-model.md "Draw", the box round draws, and the draws of furniture, building parts, props and a sign with each poster; module `object-draws`
- [ ] T010 Move `AddScaffold` with its crane out of `app/CityMassing.cpp` into `app/ObjectDraws.cpp`; the view calls it
- [ ] T011 Move `AddPark` out of `app/CityStatic.cpp` into `app/ObjectDraws.cpp`, keeping the order of its random draws; the view calls it
- [ ] T012 Compare with the pictures of T002, and see that the `--draws` file is the same as the one of T002; correct any difference (SC-008), and close REQ-259 in `docs/requirements/building-lab.md`

**Checkpoint**: tests know every object and its draws; the game is unchanged.

## Phase 3: US1 - Look at any object at once (P1) - MVP

**Goal**: pick a building, a piece of furniture, a building part, a street object, an old prop or an item without a model, and see it alone (REQ-260, W3).

**Independent test**: open "hospital bed", "street lamp" and an apartment block and compare each with the game; `--pictures` ends with exit code 0.

- [ ] T013 [P] [US1] Create `tests/ObjectViewTests.cpp`: the command line of contracts/viewer-program.md, the camera distance for an ear and a skyscraper, a size for each kind of data-model.md "Placeholder", and that each box has its bottom on the ground and its middle over its place (SC-006)
- [ ] T014 [P] [US1] Create `app/PlaceholderItems.hpp` and `app/PlaceholderItems.cpp`: a size for each of the 16 kinds of data-model.md "Placeholder"; nothing of the game includes it (FR-031, research.md R10)
- [ ] T015 [P] [US1] Create `app/ViewerOptions.hpp` and `app/ViewerOptions.cpp`: the command line of contracts/viewer-program.md
- [ ] T016 [P] [US1] Let `app/OrbitCamera.hpp` take its nearest distance from its owner: 0.5 m for the viewer, 4 m as today for the game (research.md R12)
- [ ] T017 [US1] Bring the building in `app/BuildingLab.cpp` up to the game's look: patterns and the rooms behind windows, as `CityView::AddKit` draws them (research.md R2)
- [ ] T018 [US1] Create `app/ObjectView.hpp` and `app/ObjectView.cpp`: draws one chosen object on the ground with the one-metre grid (FR-006) and with its glow, glass and posters, aims the camera when it is picked, gives its size, and names each missing file once. It says which groups it can draw; the panel and `--pictures` offer only those. The street lamp lights the ground: its light moves out of `app/CityLights.cpp` into a function the game and the viewer both call (FR-010); module `object-view`
- [ ] T019 [US1] Create `app/ObjectPanels.hpp` and `app/ObjectPanels.cpp`: the list by group with text filter, the marks "unused" and "no model yet", "hide unused" (off at the start), the size, and the states of furniture, park and sign from data-model.md "State"
- [ ] T020 [US1] Join them in `app/BuildingLab.cpp`: title "Mechapunk objects", Building at the start with all its controls, light for every object, `--object`, and the change to the program's own folder when the assets are not in the current one (research.md R11)
- [ ] T021 [US1] Add `--pictures` of contracts/viewer-program.md in `app/ObjectView.cpp` and `app/BuildingLab.cpp`; run it, look at every picture and correct empty or wrong ones (SC-002 for the groups drawn so far, research.md R14)
- [ ] T022 [US1] Log the time to the first picture and of each pick in `app/BuildingLab.cpp`, measure them (SC-001), and write them into the REQ-260 entry of `docs/requirements/building-lab.md`
- [ ] T023 [US1] **STOP**: show the user one picture of each group from `--pictures` and ask them to try the viewer as in quickstart.md "In the viewer", point 1; record what they say in the REQ-260 entry of `docs/requirements/building-lab.md`

**Checkpoint**: the viewer is useful.

## Phase 4: US2 - Choose the state instead of waiting for it (P1)

**Goal**: building sites, trains, platforms and depots in any state.

**Independent test**: a site with a chosen number of floors, a train with open doors at night and a depot on a roof, each at most three actions after picking.

### REQ-260, second half: buildings

- [ ] T024 [US2] Add the building states of data-model.md "State" to `app/ObjectPanels.cpp` and `app/ObjectView.cpp`: finished, open at a floor, going up or coming down with a number of floors; the camera stays (FR-008, FR-012)
- [ ] T025 [US2] Close REQ-260 in `docs/requirements/building-lab.md`

### REQ-261 (W4): the metro

- [ ] T026 [P] [US2] Create `tests/MetroDrawsTests.cpp` with the tests of the REQ-261 entry, for the new functions only
- [ ] T027 [US2] Create `app/MetroDraws.hpp` and `app/MetroDraws.cpp` with the depot of `app/CityDepots.cpp`, first on a roof from a made-up line, then at the edge; the view calls it; module `metro-draws` (research.md R4)
- [ ] T028 [US2] If the roof depot cannot be drawn without its line, **STOP** and ask the user; record the answer in the REQ-261 entry of `docs/requirements/building-lab.md`. Otherwise note there that it works
- [ ] T029 [US2] Move one station platform with its glass roof, benches, stairs and signs out of `app/CityMetro.cpp` and `app/CityStationRoofs.cpp` into `app/MetroDraws.cpp`; the view calls it
- [ ] T030 [US2] Show platform, depot, viaduct and buffer stop in `app/ObjectView.cpp`, with the depot's states of data-model.md "State" in `app/ObjectPanels.cpp`; switch these objects on in the list
- [ ] T031 [US2] Show the train in `app/ObjectView.cpp` through `app/TrainLook.hpp`, with its lights, and its states of data-model.md "State" in `app/ObjectPanels.cpp`; switch it on in the list
- [ ] T032 [US2] Run `--pictures`, compare the game with the pictures of T002 and see that the `--draws` file is the same (SC-008), count the actions of SC-004, and close REQ-261 in `docs/requirements/building-lab.md`

**Checkpoint**: every state of FR-012 and FR-013 is a choice.

## Phase 5: US3 - Put a robot together part by part (P2)

**Goal**: a character editor without saving (REQ-293, W5).

**Independent test**: start from an outfit, change face, one hand and legs, take off a garment, remove the other hand, let it walk.

- [ ] T033 [P] [US3] Extend `tests/RobotLookTests.cpp` with the tests of the REQ-293 entry: the 64 outfits unchanged, every design of a mix drawn, "none", and each reason of data-model.md `Look.verdict`
- [ ] T034 [US3] Add to `app/RobotLook.hpp` and `app/RobotLook.cpp` the pieces of any set of designs, from data-model.md `Look.slots` and data-model.md `Look.garments`, and data-model.md `Look.verdict`; `LookOf` stays as it is (research.md R7)
- [ ] T035 [US3] Move the making of a part's mesh and material out of `RobotStore::MakePart` in `app/RobotStore.cpp` into a function declared in `app/RobotStore.hpp`; compare `mechapunk-robot-trial` pictures from before and after (research.md R6)
- [ ] T036 [US3] Create `app/RobotEditor.hpp` and `app/RobotEditor.cpp`: loads catalogue, clips and only the part files it needs, says so when they are missing, and draws the robot standing, walking, sitting or lying, playing or held; module `robot-editor`
- [ ] T037 [US3] Add its panel in `app/RobotEditor.cpp`: start from an outfit, a random look, or a city's seed and a robot's number; a choice for each slot and garment; the verdict with its reasons; movement and camera stay when a part changes
- [ ] T038 [US3] Join it in `app/ObjectView.cpp` and `app/BuildingLab.cpp`, with all 64 outfits switched on in the list and in `--pictures`; look at every picture, compare them with the game's robots (SC-005), measure the first robot (SC-001) and the graphics memory, and close REQ-293 in `docs/requirements/building-lab.md`

**Checkpoint**: any robot can be put together; nothing is saved.

## Phase 6: US4 - Parts and clothes as items (P2)

**Goal**: each of the 77 designs without a robot, by code the game can use later (REQ-295, W6).

**Independent test**: `--pictures` shows all 77 on the ground.

- [ ] T039 [P] [US4] Create `tests/LoosePartsTests.cpp` with the tests of the REQ-295 entry (SC-006)
- [ ] T040 [US4] Create `app/LooseParts.hpp` and `app/LooseParts.cpp`: one design as a plain mesh, placed by its box as FR-020 says; it includes nothing of the viewer; module `loose-parts` (research.md R8)
- [ ] T041 [US4] Show them in `app/ObjectView.cpp`, with kind, slot, style, price and outfits in `app/ObjectPanels.cpp`; add the button from a part of the robot in `app/RobotEditor.cpp` to its object, and the way back to the robot as it was left (FR-022); switch them on in the list
- [ ] T042 [US4] Run `--pictures`, with three pictures of each as in contracts/viewer-program.md, look at all 77 for open ends and insides that show, list them in the REQ-295 entry of `docs/requirements/building-lab.md` (FR-023), and close REQ-295

**Checkpoint**: the game can draw dropped parts once the simulation has them.

## Phase 7: US5 - Compare levels of detail (P2)

**Goal**: "as in the game" or one held level (REQ-294, W7).

**Independent test**: each of the 18 styles at each level from the same place.

- [ ] T043 [P] [US5] Create `tests/ObjectLevelsTests.cpp`: data-model.md "Level choice" for each kind of object, the game's distances, the order of the key L, and only the levels a part's file has
- [ ] T044 [US5] Create `app/ObjectLevels.hpp` and `app/ObjectLevels.cpp`: which levels an object has, and the one to draw, as in data-model.md "Level choice"; module `object-view`
- [ ] T045 [US5] Draw finished buildings in `app/ObjectView.cpp` through `app/BuildingBatches.hpp` at the chosen level, and the viaduct near and far; say which walls have no tile (research.md R9)
- [ ] T046 [US5] Hold a robot's level in `app/RobotEditor.cpp` and an item's in `app/LooseParts.cpp` through the mesh's level errors; say when a part has nothing to draw at a level (research.md R5)
- [ ] T047 [US5] Add the switch, the level and distance shown, and the key L to `app/ObjectPanels.cpp`; the camera stays (FR-025, FR-026)
- [ ] T048 [US5] Let `--pictures` in `app/ObjectView.cpp` save every level; compare the lit windows of all 18 styles at night (SC-007). All groups are on now: see `--pictures` end with exit code 0 for the whole list (SC-002), and close REQ-294 in `docs/requirements/building-lab.md`

**Checkpoint**: every level can be seen from close by.

## Phase 8: US6 - Know what the game does not use (P3)

**Goal**: marks that can be trusted. The marks and "hide unused" exist since Phases 2 and 3; this phase proves them on the finished list.

**Independent test**: a wrong mark makes a test fail.

- [ ] T049 [US6] In `app/ObjectList.cpp` flip the mark of one ornament, one prop and one outfit in turn, see `tests/ObjectListTests.cpp` fail with its name, and undo it (FR-028)
- [ ] T050 [US6] Write the final list of unused objects into the REQ-258 entry of `docs/requirements/building-lab.md`, so that the user can decide what to tidy up

## Phase 9: Delivery and closing (REQ-296, W8)

- [ ] T051 Add `mechapunk-buildings` to the `install` and `bundle` targets in `CMakeLists.txt`, with the game's icon from `resources/`
- [ ] T052 [P] Name the viewer in one sentence in `docs/PLAYER_README.md`
- [ ] T053 Check the bundle as in quickstart.md "The download", points 1 and 2, and write exit code and sizes into the REQ-296 entry of `docs/requirements/building-lab.md` (SC-010)
- [ ] T054 Describe the finished viewer in `docs/MODULES.md` and `docs/IMPLEMENTATION_GUIDE.md`, and let `graphify-out/` follow
- [ ] T055 **STOP**: the user goes through quickstart.md "In the viewer" (SC-003, SC-009) and starts the download on a PC without the development tools; correct what they find, then close REQ-296 in `docs/requirements/building-lab.md`

## Dependencies

- Phase 1, then Phase 2: they block every story. REQ-259 needs REQ-258.
- US1 needs Phase 2. Every other story needs US1.
- US2 and US3 do not need each other. US4 needs US3 (the shared mesh function and the robot's panel).
- US5 needs US2 (viaduct), US3 and US4. US6 needs only US1; it stands last so that it covers the finished list.
- Phase 9 needs all stories.
- In each phase, tasks without [P] follow one another. Test tasks come before the code they test; those that record today's draws must run before the move.

## Parallel examples

- US1: T013, T014, T015, T016 touch different files and can go side by side.
- After US1: one agent takes US2 (T024 to T032), another the pure part of US3 (T033, T034, T035). Both change `app/ObjectView.cpp` later, so those tasks take turns.
- Each story's test file ([P]) can be written while the story before it is being finished.

## Implementation strategy

1. **MVP**: Phases 1 to 3. The viewer shows furniture, building parts, street objects, props and buildings. Stop and let the user try it.
2. Then one story at a time, each ending in a commit that works: US2, US3, US4, US5, US6.
3. Delivery comes last, so that players get the finished viewer.