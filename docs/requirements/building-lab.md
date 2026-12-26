# Object viewer (the building lab, grown)

The building lab (`mechapunk-buildings.exe`) grown into a viewer of the game's objects: pick a building, a piece of furniture, a robot, a train or a station, put it in any of its states and look at it at any level of detail, without running a city. A robot can be put together part by part, as in a character editor, and each of its parts and clothes is an object of its own too.

REQ coverage: REQ-258..REQ-261, REQ-293..REQ-295 (open).

What and why: many objects show in the game only under conditions - a building going up needs a project, a depot needs a line, a lying robot needs a bedtime. To look at one you have to run a city and wait. The viewer shows it at once. It shows **objects, not model files**: "bed" is the bed as a room has it, with its padding and lit parts in the game's colours, never `bed_soft.obj`; "train" is two cars with doors, wheels and lamps. It opens no save and runs no simulation. Decided by the user on 2026-12-27; decisions: docs/DECISIONS.md (View & rendering). This replaces the asset viewer planned on 2026-12-12, whose text is in git history.

## What holds for every step

- **As in the game.** An object is drawn by the functions the game draws it with: same meshes, colours, finishes, patterns, glow and glass. Where that code sits inside `CityView`, the step moves it out and both call it; nothing is copied. The game's picture does not change by it.
- **States are chosen, not awaited.** Each condition that changes how an object looks is a control of that object.
- **Unused objects are marked.** An object the game has code for but never draws is listed with "(unused)" after its name and can be shown like any other. A checkbox "hide unused" is off at the start.
- **Levels.** Every object with levels of detail has a switch for them (REQ-294).
- **Not in it:** choosing model files, free recolouring of objects, saving (a robot put together in the viewer is gone when it closes), sounds. The Building object keeps the generator controls and colours the lab has today.

## The objects

| Group | Objects | States to choose |
| --- | --- | --- |
| Buildings | the 18 styles, with the lab's generator controls | finished, open at a floor, going up or coming down with N floors standing; lit windows; level |
| Furniture | each `Ornament` from `Bed` on, by its everyday name | upholstery colour, from those the game uses |
| Building parts | each `Ornament` before `Bed`: windows, air conditioners, portals, spires | none |
| Street | street lamp, tree, park bench, a whole park, a sign with each of its posters | the park's size and seed |
| Metro | train, station platform, viaduct with its piers, buffer stop, depot | train: one car or two, doors, lamps, rolling; depot: at the city's edge or on a roof, number of sidings; viaduct: level |
| Robots | a whole robot, put together freely | every body part and garment by itself, movement; level |
| Robot parts and clothes | each of the 77 designs of `sim::Designs()`, as an item without a robot | for clothes the body style they are cut for; level |
| Old box props | the other kinds of `PropKind` | tint, where a part takes it |

By the code of 2026-12-27 only three of the 47 kinds of `PropKind` are named by the game's drawing code: `Tree`, `Bench` and `StreetLamp`. `CityRobots.cpp` can also draw a spot's `item`, but nothing was found that sets one. The other 44 are expected to be unused; REQ-258 settles it.

## Open and paused steps

#### REQ-258 (Open): W1 - The list of objects, and which are unused

- Status: Open (planned, dispatchable)
- Module(s): object-list (new), rendering
- Save change: no
- Depends on: nothing
- Do: (1) New `app/ObjectList.hpp/.cpp` in `mechapunk_layout`: every object of the table above with its group, its name as shown ("hospital bed", not `HospitalBed`), what it is (a `LabStyle`, an `Ornament`, a `PropKind` or one of the composed objects) and whether the game uses it. (2) Move the body of `CityView::ForEachPart` into `Props.cpp` as `ForEachPropPart`, unchanged; the member calls it. (3) Settle which objects are used. A prop is used when the game's drawing code names its kind or a `Spot` gets it as `item`. An ornament is used when `GenerateBuilding` makes a piece with it for some style, with interiors on; `ForEachExampleBuilding` (`FacadeExamples.hpp`) shows how to go over all styles, sizes and seeds.
- Tests: new `tests/ObjectListTests.cpp`: every style, ornament (but `None`) and prop kind is listed exactly once, names are not empty and unique within a group; the ornaments marked unused are exactly those no generated building has, so the test fails when one comes into use; the used prop kinds are exactly those named in `app/` outside `Props.*` and `ObjectList.*`.
- Check: build, ctest.
- Open files: `app/Props.hpp`, `app/BuildingKit.hpp`, `app/FacadeExamples.hpp`; `ForEachPart` in `app/CityInteriors.cpp`.

#### REQ-259 (Open): W2 - What an object draws, shared with the game

- Status: Open (planned, dispatchable)
- Module(s): object-draws (new), view-metro and the view's other modules only where code moves out
- Save change: no
- Depends on: W1
- Do: (1) New `app/ObjectDraws.hpp/.cpp` in `mechapunk_layout`: a plain draw in meters - mesh name (empty for the unit box), transform, colour, glow, finish, pattern, glass and its opacity, poster - and a box round a list of draws. No renderer, so tests can read it. (2) Draws of furniture and building parts: one `KitPiece` of the ornament at `ModelSizeOf`, through `LookOf` (`KitLook.hpp`), which adds the lit and padded parts itself. (3) Draws of props through `ForEachPropPart`, with the glow and opacity the city uses. (4) Move out of `CityView`, into functions that return such draws and that the view then calls: the building site (`AddScaffold`) and the park (`AddPark`). The metro follows in REQ-261.
- Tests: new `tests/ObjectDrawsTests.cpp`: every listed furniture, part and prop draws something, stands on the ground or hangs at its `lift`, and is not larger than its kind can be; a bed has its padding in `Pattern::Fabric`; a site has one plate a floor; the same seed gives the same park.
- Check: build, ctest. Pictures of a city with parks and sites before and after are the same (`mechapunk-building-trial`), if the machine is free; otherwise say so in the Outcome.
- Open files: `app/KitLook.hpp`, `app/BuildingKit.hpp`, `app/Props.hpp`, `app/Finish.hpp`; `AddScaffold` in `app/CityMassing.cpp`, `AddPark` and `PartMaterial` in `app/CityStatic.cpp`.

#### REQ-260 (Open): W3 - The viewer: pick an object and look at it

- Status: Open (planned, dispatchable)
- Module(s): building-lab, object-view (new)
- Save change: no
- Depends on: W2
- Do: (1) The window is titled "Mechapunk objects"; the program keeps its name. On top of its panel stands the list by group, with a text filter and "hide unused". Building is chosen at the start, with everything the lab does today. (2) The chosen object stands alone on the ground, its front to the camera, on the one-meter grid for its size; the lot's street is drawn only for Building. (3) Choosing an object aims the camera at its middle, far enough to see all of it; changing a state leaves the camera alone. `OrbitCamera` stops at 0.2 units, 4 m: let the viewer come nearer, down to about 0.5 m, without changing the game's limit. (4) Under the list: the object's states, then its size in meters. (5) The Light panel serves every object: daylight, sun height and bearing. (6) `--object "hospital bed"` opens with that object; an unknown name is logged and the list opens as usual. (7) Building gets the state "going up or coming down" with the number of floors standing. (8) A mesh that does not load is logged once by name and the rest is drawn. (9) New code goes into files of its own (`app/ObjectView.*`, `app/ObjectPanels.*`): `building-lab` has about 20,500 of its 25,000 tokens in use.
- After this step Buildings, Furniture, Building parts, Street and Old box props can be shown.
- Tests: finding an object by name and the filter; the camera's distance for a small and a large box.
- Check: build, ctest. Run the viewer only if the user says the machine is free; otherwise say in the Outcome that it was not looked at.
- Open files: `app/BuildingLab.cpp`, `app/LabPanels.hpp`, `app/OrbitCamera.hpp`, `app/ObjectList.hpp`, `app/ObjectDraws.hpp`.

#### REQ-261 (Open): W4 - The metro's objects

- Status: Open (planned, dispatchable)
- Module(s): object-draws, metro-look, metro-infra, view-metro
- Save change: no
- Depends on: W3
- Do: (1) Train: `CarDraws` and `TrainPieceLookOf`, with the seats the game draws (`route_detail::kDrawnSeats`). States: one car or the train of two (`kCarOffsets`), doors from closed to open on either side, lamps none, head or tail, standing or rolling (the wheels turn). At night its head lamps and saloon are lit where `CarLightsOf` says. (2) Viaduct with rails and piers, and the buffer stop: the functions of `InfraLook.hpp`. (3) Station platform: move what `AddStations` and `SubmitStationRoofs` draw for one platform into a function both call - platform, canopy with its glass roof, benches, stairs and M signs. (4) Depot: the same for what `AddDepot` draws, at the city's edge and on a roof, for a number of sidings. If the roof depot cannot be separated from its line in this step, do the edge one, and record the other as an open step instead of dropping it.
- Tests: a train of two has twice the bodies of one car, 13.6 m apart; open doors stand further out than closed ones; a platform has two stairs and two signs; a depot has a siding for each train asked for.
- Check: build, ctest. Pictures of a city's metro before and after are the same, if the machine is free; otherwise say so in the Outcome.
- Open files: `app/TrainLook.hpp`, `app/InfraLook.hpp`, `app/CityMetroInternal.hpp`; `AddStations` in `app/CityMetro.cpp`, `app/CityStationRoofs.cpp`, `AddDepot` in `app/CityDepots.cpp`.

#### REQ-293 (Open): W5 - A robot put together part by part

- Status: Open (planned, dispatchable)
- Module(s): object-view, robot-look, robot-store, robot-crowds, robot-motion
- Save change: no
- Depends on: W3
- Do: (1) The first time a robot is chosen, load the parts through `RobotStore`, with the progress shown in the panel; `tools/robot_trial/Figures.cpp` does it outside the game. Without the catalogue or the clips the panel says so. (2) Start from one of the outfits, by style and suit, from "a robot of the city" (a seed and a robot's number give the look `sim::ChooseLook` draws for it) or from a random look. (3) Then change anything by itself: a choice for each slot of `sim::WardrobeSlot` - face, jaw, ears, torso, arms, left hand, right hand, legs, hair - each with "none", as robots can lose parts; body parts of different styles may be mixed; each garment is put on or taken off by itself. (4) Every choice is drawn, also one no robot of the game has. `RobotLookBook::LookOf` returns nothing for those, so `robot-look` gets a second function beside it, for any set of designs; `LookOf` stays as it is. For a set that is an outfit it gives the same pieces as `LookOf`. Otherwise: a garment takes the fit made for the torso's style and most of the other garments worn, else the nearest there is; a piece of the body is left out only when every outfit of that style with one of the garments worn leaves it out. (5) The panel says whether the game has this look, and if not why: mixed styles, a part missing, clothes that are no suit, hair under a suit that hides it (`Suit::hairAllowed`), or a suit new robots do not get (`Suit::forNewRobots`, the clear raincoats, drawn opaque for now). It also says that clothes may then cut into each other or leave gaps: they were cut for the 64 outfits only (specs/004-animated-robots/research.md R13). That is a limit of the models, not a fault to mend here. (6) Movement: walking on its spot, standing, sitting or lying; playing or held at a moment of the clip. A change of parts keeps the movement and the camera.
- Tests: for each of the 64 outfits the new function gives the pieces of `LookOf`; every design worn is drawn in every mix tried (each part of one style with each other style, each garment alone on each style); a slot set to "none" draws nothing of it; the reasons of (5).
- Check: build, ctest; look at it only if the machine is free.
- Open files: `app/RobotLook.hpp`, `app/RobotLook.cpp`, `app/RobotStore.hpp`, `app/RobotCrowds.hpp`, `app/RobotMotion.hpp`, `sim/include/mechapunk/sim/Wardrobe.hpp`, `tools/robot_trial/Figures.cpp`.

#### REQ-295 (Open): W6 - A robot's parts and clothes as objects of their own

- Status: Open (planned, dispatchable)
- Module(s): loose-parts (new), object-list, object-view, robot-assets
- Save change: no
- Depends on: W5
- Why: robots will be able to drop parts and clothes in a room or elsewhere, where each is drawn without a robot. The viewer shows them first, by the code the game will then use.
- Do: (1) New `app/LooseParts.hpp/.cpp`: the draws of one design as an object, from the same part files and pictures the robots wear. It knows nothing of the viewer, so that the city view can call it later. One design is one object, also where it is made of several files (`designs` in the catalogue): "arms" is the pair, a hand is one hand. (2) An object has no skeleton: its vertices are taken once in the rest pose and drawn as a plain mesh, not as a crowd. (3) It is drawn as it is, not turned, folded or crumpled, and put on the ground by its bounding box: the middle of the box over its place, the bottom of the box on the ground (user 2026-12-27). Body parts and clothes alike. (4) A garment has a fit for each body style; the plain one ("Standard" and so on) is taken where there is one, else the first of that style. It keeps the shape of a body without one in it. (5) Body parts were made to be seen on a body: go through all 34 for open ends and insides that show, and list those that need closing in this entry. Clothes the same. Mending the models is work of its own. (6) The panel shows what the item is in the simulation: its kind, body slot and style, base price, and the outfits it belongs to. (7) A button on each part in the robot's panel opens it as an object, and one leads back to the robot as it was left. (8) Levels: the six of its part file.
- Tests: each of the 77 designs draws something, has the bottom of its box on the ground and its middle over its place, and is no larger than a robot; "arms" has both arms, a hand is on its own side only; loading needs no robot and no clip playing.
- Check: build, ctest; look at it only if the machine is free.
- Not in it: dropping parts in the game. That needs the simulation too: today a load refuses a robot without one part in each slot (REQ-279), and items are waiting for their plan (REQ-263).
- Open files: `app/RobotAssets.hpp`, `app/RobotStore.hpp`, `app/RobotLook.hpp`, `app/ObjectList.hpp`, `sim/include/mechapunk/sim/Wardrobe.hpp`, `sim/include/mechapunk/sim/Items.hpp`.

#### REQ-294 (Open): W7 - The switch for levels of detail

- Status: Open (planned, dispatchable)
- Module(s): object-view, building-levels, robot-crowds, loose-parts
- Save change: no
- Depends on: W4, W6
- Do: (1) An object with levels has a switch: "as in the game", then each level by name. "As in the game" chooses by the camera's distance with the game's own limits; the panel shows the level drawn and the distance in meters. A chosen level is drawn at any distance, so that the simple form can be seen from close by. Objects without levels show "one level". (2) Buildings: full, medium, simple, for every finished building the generator makes. Full and medium come from `TakeDetail`, simple from `MakeSimpleForm` and `LightWindows`, drawn through `BuildingBatches` with the game's `FacadeLook`, so the lit windows are the same at all three. A building without a tile for one of its walls has no simple form, as in the game: the panel says so and names the walls. An open building and a site have one level. Colours changed in the lab do not reach the facade tiles; the panel says that too. (3) Viaduct: near and far (`BeamOf`). (4) Robots: each level of the parts' meshes, and with "as in the game" also the small parts left out by height on screen (`RobotPartDrawn`). NEE picks a robot's level itself and has no setting to force one; try crowds made from the chosen level's mesh alone before asking for a change of NEE, which goes only through a pull request. A part or garment as an object has the levels of its file. (5) The key L goes to the next level, so that two can be compared from the same place.
- Tests: "as in the game" gives the levels of `LevelAt`; a chosen level holds at every distance; an open building has no switch.
- Check: build, ctest; look at it only if the machine is free. Then the guide's paragraph on the lab and `docs/MODULES.md` describe the finished viewer.
- Open files: `app/BuildingLevel.hpp`, `app/BuildingBatches.hpp`, `app/SimpleBuilding.hpp`, `app/FacadeLook.hpp`, `app/InfraLook.hpp`, `app/RobotCrowds.hpp`; `AddKit` in `app/CityMassing.cpp`.

New modules go into `docs/MODULES.md` and `scripts/context_budget.py` in the step that makes them.
