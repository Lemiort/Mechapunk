# Implementation Plan: Object Viewer

**Branch**: `006-object-viewer` (work is committed to `master`, constitution) | **Date**: 2026-12-27 | **Spec**: [spec.md](./spec.md)

## Summary

The building lab grows into a viewer of the game's objects. A list names every object, functions shared with the game say what each one draws, and the viewer shows it alone in the state and at the level the user picks. What sits inside `CityView` today moves out, so both draw the same. Robots are put together from the part files, without the crowds of the game ([research.md](./research.md)).

| REQ | Step | Story | Spec requirements |
| --- | --- | --- | --- |
| REQ-258 | W1. The list of objects, and which are unused | US1, US6 | FR-002, FR-003, FR-027, FR-028 |
| REQ-259 | W2. What an object draws, shared with the game | US1, US2 | FR-005, FR-029; SC-008 |
| REQ-260 | W3. The viewer: pick an object and look at it | US1, US2, US6 | FR-001, FR-004..012, FR-027, FR-030..032; SC-001, SC-002, SC-004 |
| REQ-261 | W4. The metro's objects | US2 | FR-005, FR-013; SC-004, SC-008 |
| REQ-293 | W5. A robot put together part by part | US3 | FR-014..018; SC-001, SC-004, SC-005 |
| REQ-295 | W6. Parts and clothes as objects of their own | US4 | FR-019..023; SC-006 |
| REQ-294 | W7. The switch for levels of detail | US5 | FR-024..026; SC-007 |
| REQ-296 | W8. The viewer in the download | all | FR-033, FR-034; SC-003, SC-009, SC-010 |

W1, W2 and W3 come in this order; after W3 the viewer is useful. W4 and W5 then stand alone. W6 needs W5, W7 needs W4 and W6, W8 comes last.

## Technical Context

**Language/Version**: C++23, LLVM-MinGW clang

**Primary Dependencies**: none new; Dear ImGui as in the lab; NEE unchanged (R5)

**Storage**: none beyond the lab's window layout and panel settings; saves do not change; no new assets

**Testing**: GoogleTest and ctest on plain draws, without a graphics card; `--pictures` in a hidden window; pictures judged by the user

**Target Platform**: Windows 11, OpenGL 4.6

**Project Type**: desktop game with a separate viewer program

**Performance Goals**: SC-001 (15 s, 2 s, 5 s)

**Constraints**: file budget 10k tokens, module budget 25k. `building-lab` (20k) and `view-metro` (24k) have little room: new code gets files of its own, and `CityView.hpp` does not grow. The download grows by at most 10 MB; today's program is 4.8 MB compressed (R11)

**Scale/Scope**: 18 building styles, 52 ornaments, 47 prop kinds, 77 robot parts and garments, 64 outfits, 16 items without a model, and the composed objects

## Constitution Check

| Principle / gate | Status |
| --- | --- |
| I. Determinism | Pass: no simulation runs. `AddPark` draws from its own generator and keeps its order of draws, so parks do not change. |
| II. Money adds up | Not touched. |
| III. Saves load | Not touched: nothing is saved. |
| IV. No teleporting; validation | Not touched. |
| V. Small modules | Pass: new modules; code leaves `CityView`'s files. |
| Gate 1 docs and graph | Graph report read 2026-12-27, built at `73480458`, older than the latest commits. Refresh and check it before W1; `MODULES.md`, the guide and `graphify-out/` follow in the step that changes them. |
| Gate 2 token budget | `python scripts/context_budget.py` at every step. |
| Gate 3 traceability | REQ-258..261, REQ-293..296 in `docs/requirements/building-lab.md`; tags in code and tests. |
| Gate 4 verification | Build, ctest, budget and the `reviewer` agent before each tick. |
| Build and test tier | View work: build and ctest. No simulation run is needed. |

Re-checked after design: unchanged.

## Project Structure

### Documentation

```text
specs/006-object-viewer/
├── spec.md, plan.md, research.md, data-model.md, quickstart.md
├── checklists/requirements.md
├── contracts/viewer-program.md   # command line, files, download
└── tasks.md                      # /speckit-tasks
```

### Source

```text
app/
├── ObjectList.hpp/.cpp           # NEW, pure: every object, its name and marks (W1)
├── ObjectDraws.hpp/.cpp          # NEW, pure: what an object draws, shared with the game (W2)
├── MetroDraws.hpp/.cpp           # NEW, pure: platform and depot, shared with the game (W4)
├── ObjectView.hpp/.cpp           # NEW: draws the chosen object, aims the camera (W3)
├── ObjectPanels.hpp/.cpp         # NEW: list, filter, states (W3)
├── PlaceholderItems.hpp/.cpp     # NEW, pure: sizes of items without a model (W3)
├── ViewerOptions.hpp/.cpp        # NEW, pure: the command line (W3)
├── ObjectLevels.hpp/.cpp         # NEW, pure: the levels of an object and the one to draw (W7)
├── RobotEditor.hpp/.cpp          # NEW: the look put together, its panel (W5)
├── LooseParts.hpp/.cpp           # NEW: a part or garment as an object, for the game too (W6)
├── BuildingLab.cpp, LabPanels.*  # the window and today's building controls (W3)
├── Props.*                       # ForEachPropPart moves in (W1)
├── RobotLook.*, RobotStore.*     # free mixes; making a part's mesh becomes shared (W5)
├── CityInteriors.cpp, CityStatic.cpp, CityMassing.cpp             # call the shared draws (W1, W2)
└── CityMetro.cpp, CityStationRoofs.cpp, CityDepots.cpp            # the same (W4)
tests/
├── ObjectListTests.cpp, ObjectDrawsTests.cpp, ObjectViewTests.cpp # NEW (W1, W2, W3)
└── MetroDrawsTests.cpp, LoosePartsTests.cpp, ObjectLevelsTests.cpp # NEW (W4, W6, W7)
```

Also `CMakeLists.txt`, `tests/CMakeLists.txt`, `scripts/context_budget.py`, and in `docs/`: building-lab, REQUIREMENTS, IMPLEMENTATION_GUIDE, MODULES, DECISIONS, PLAYER_README, TRACE_REPORT; and `ROADMAP.md`.

**Structure Decision**: keep the layout. New modules: `object-list`, `object-draws`, `metro-draws`, `object-view`, `robot-editor`, `loose-parts`. Files marked pure need no graphics card and carry most of the tests.

## The steps

Tests, checks and the files to open for each step are in its REQ entry.

### W1 (REQ-258)

(1) New `app/ObjectList.hpp/.cpp` in `mechapunk_layout`: every object of the table above with its group, its name as shown ("hospital bed", not `HospitalBed`), what it is (a `LabStyle`, an `Ornament`, a `PropKind`, a design, an `ItemKind` or one of the composed objects), whether the game uses it and whether it has a model. The 16 item kinds that are neither body part nor garment are "no model yet", a mark of its own beside "unused". (2) Move the body of `CityView::ForEachPart` into `Props.cpp` as `ForEachPropPart`, unchanged; the member calls it. (3) Settle which objects are used. A prop is used when the game's drawing code names its kind or a `Spot` gets it as `item`. The other groups follow the table in data-model.md. An ornament is used when `GenerateBuilding` makes a piece with it for some style, with interiors on; `ForEachExampleBuilding` (`FacadeExamples.hpp`) shows how to go over all styles, sizes and seeds. (4) Find out why `brace` never appears in the example buildings although code places it, before marking it (R3). The sweep with all examples takes 11 s: keep fewer sizes and seeds in the test.

### W2 (REQ-259)

(1) New `app/ObjectDraws.hpp/.cpp` in `mechapunk_layout`: a plain draw in meters - mesh name (empty for the unit box), transform, colour, glow, finish, pattern, glass and its opacity, poster - and a box round a list of draws. No renderer, so tests can read it. (2) Draws of furniture and building parts: one `KitPiece` of the ornament at `ModelSizeOf`, through `LookOf` (`KitLook.hpp`), which adds the lit and padded parts itself. (3) Draws of props through `ForEachPropPart`, with the glow and opacity the city uses, and of a sign with each poster. (4) Move out of `CityView`, into functions that return such draws and that the view then calls: the building site (`AddScaffold`) and the park (`AddPark`). The metro follows in REQ-261.

### W3 (REQ-260)

(1) Bring the building up to the game's look: patterns and window rooms, which the lab leaves out (R2). The window is titled "Mechapunk objects"; the program keeps its name. On top of its panel stands the list by group, with a text filter and "hide unused". Building is chosen at the start, with everything the lab does today. (2) The chosen object stands alone on the ground, its front to the camera, on the one-meter grid for its size; the lot's street is drawn only for Building. (3) Choosing an object aims the camera at its middle, far enough to see all of it; changing a state leaves the camera alone. `OrbitCamera` stops at 0.2 units, 4 m: let the viewer come nearer, down to about 0.5 m, without changing the game's limit. (4) Under the list: the object's states, then its size in meters. (5) The Light panel serves every object: the time of day, with the game's sun and sky (with the lab's own sun sliders, sides facing the camera were black). The street lamp lights the ground by a function moved out of `CityLights.cpp`. (6) `--object "hospital bed"` opens with that object; an unknown name is said in the panel and the log, and the list opens as usual ([contract](./contracts/viewer-program.md)). (7) Building gets the state "going up or coming down" with the number of floors standing. (8) A mesh that does not load is logged once by name and the rest is drawn. (9) New code goes into files of its own (`app/ObjectView.*`, `app/ObjectPanels.*`): `building-lab` has about 20,500 of its 25,000 tokens in use. (10) Placeholder boxes for the items without a model: `app/PlaceholderItems.hpp/.cpp`, one size for each kind, used by the viewer only (R10). (11) One object at a time: picking another replaces it. The list offers only the groups that can be drawn so far; W4 to W6 switch theirs on. (12) At the start the program changes to its own folder when the assets are not in the current one (R11). (13) `--pictures <folder>` (R14).

### W4 (REQ-261)

(0) Start with the roof depot, the one point not tried yet (R4): draw it from a made-up `LineFrame` and `Depot`. (1) Train: `CarDraws` and `TrainPieceLookOf`, with the seats the game draws (`route_detail::kDrawnSeats`). States: one car or the train of two (`kCarOffsets`), doors from closed to open on either side, lamps none, head or tail, standing or rolling (the wheels turn). At night its head lamps and saloon are lit where `CarLightsOf` says. (2) Viaduct with rails and piers, and the buffer stop: the functions of `InfraLook.hpp`. (3) Station platform: move what `AddStations` and `SubmitStationRoofs` draw for one platform into a function both call - platform, canopy with its glass roof, benches, stairs and M signs. (4) Depot: the same for what `AddDepot` draws, at the city's edge and on a roof, for a number of sidings. If the roof depot cannot be separated from its line, finish the edge one and ask the user about the other.

### W5 (REQ-293)

(1) The first time a robot is chosen, load the catalogue, the clips and the part files of the look shown, with the progress in the panel; other parts load when they are chosen. Move the making of a mesh and a material out of `RobotStore::MakePart` into a function both call (R6). `tools/robot_trial/Figures.cpp` shows how robots are drawn outside the game. Without the catalogue or the clips the panel says so. (2) Start from one of the outfits, by style and suit, from "a robot of the city" (a seed and a robot's number give the look `sim::ChooseLook` draws for it) or from a random look. (3) Then change anything by itself: a choice for each slot of `sim::WardrobeSlot` - face, jaw, ears, torso, arms (the pair), left hand, right hand, legs, hair - each with "none", as robots can lose parts; body parts of different styles may be mixed; each garment is put on or taken off by itself. (4) Every choice is drawn, also one no robot of the game has. `RobotLookBook::LookOf` returns nothing for those, so `robot-look` gets a second function beside it, for any set of designs; `LookOf` stays as it is. For a set that is an outfit it gives the same pieces as `LookOf`. Otherwise: a garment takes the fit made for the torso's style and most of the other garments worn, else the nearest there is; a piece of the body is left out only when every outfit of that style with one of the garments worn leaves it out. (5) The panel says whether the game has this look, and if not why: mixed styles, a part missing, clothes that are no suit, hair under a suit that hides it (`Suit::hairAllowed`), or a suit new robots do not get (`Suit::forNewRobots`, the clear raincoats, drawn opaque for now). It also says that clothes may then cut into each other or leave gaps: they were cut for the 64 outfits only (specs/004-animated-robots/research.md R13). That is a limit of the models, not a fault to mend here. (6) Movement: walking on its spot, standing, sitting or lying; playing or held at a moment of the clip. A change of parts keeps the movement and the camera.

### W6 (REQ-295)

(1) New `app/LooseParts.hpp/.cpp`: the draws of one design as an object, from the same part files and pictures the robots wear. It knows nothing of the viewer, so that the city view can call it later. One design is one object, also where it is made of several files (`designs` in the catalogue): "arms" is the pair, a hand is one hand. (2) An object has no skeleton: its vertices are taken once in the rest pose and drawn as a plain mesh, not as a crowd. (3) It is drawn as it is, not turned, folded or crumpled, and put on the ground by its bounding box: the middle of the box over its place, the bottom of the box on the ground (user 2026-12-27). Body parts and clothes alike. (4) A garment has a fit for each body style; the plain one ("Standard" and so on) is taken where there is one, else the first of that style. It keeps the shape of a body without one in it. (5) Body parts were made to be seen on a body: go through all 34 for open ends and insides that show, and list those that need closing in this entry. Clothes the same. Mending the models is work of its own. (6) The panel shows what the item is in the simulation: its kind, body slot and style, base price, and the outfits it belongs to. (7) A button on each part in the robot's panel opens it as an object, and one leads back to the robot as it was left. (8) Levels: those its part file has; hands and some others have no level 5 (R5).

### W7 (REQ-294)

(1) An object with levels has a switch: "as in the game", then each level by name. "As in the game" chooses by the camera's distance with the game's own limits; the panel shows the level drawn and the distance in meters. A chosen level is drawn at any distance, so that the simple form can be seen from close by. Objects without levels show "one level". (2) Buildings: full, medium, simple, for every finished building the generator makes. Full and medium come from `TakeDetail`, simple from `MakeSimpleForm` and `LightWindows`, drawn through `BuildingBatches` with the game's `FacadeLook`, so the lit windows are the same at all three. A building without a tile for one of its walls has no simple form, as in the game: the panel says so and names the walls. An open building and a site have one level. Colours changed in the lab do not reach the facade tiles; the panel says that too. (3) Viaduct: near and far (`BeamOf`). (4) Robots: each level of the parts' meshes, and with "as in the game" also the small parts left out by height on screen (`RobotPartDrawn`). NEE picks a robot's level itself; a level is held by making the meshes with level errors that allow only that one, which was tried and works without a change of NEE (R5). At level 5 some parts have nothing to draw, as in the game: the panel says so. A part or garment as an object has the levels of its file. (5) The key L goes to the next level, so that two can be compared from the same place.

### W8 (REQ-296)

(1) Add the program to the `install` and `bundle` targets; the updater needs no change (R11). (2) Give it the game's icon. (3) One sentence in `docs/PLAYER_README.md`. (4) Run it from a copy of the bundle outside the repository, and measure the download before and after. (5) The user compares pictures of each group with the game (SC-003) and confirms SC-009.

## Risks

| Risk | Answer |
| --- | --- |
| Moving code out of `CityView` changes the game's picture | code moves unchanged; pictures and draws are compared before and after (SC-008) |
| The roof depot depends on its line after all | first task of W4; the user decides if it fails (R4) |
| Free mixes of clothes look bad | accepted by the spec; the viewer names the reason (R7) |
| Many body parts show open ends without a body | W6 lists them; mending is work of its own (R8) |
| The list falls behind the game | tests fail when a kind is added or comes into use (R3) |

## Complexity Tracking

No violations.
