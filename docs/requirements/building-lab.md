# Object viewer (the building lab, grown)

The building lab (`mechapunk-buildings.exe`) grown into a viewer of the game's objects: pick a building, a piece of furniture, a robot, a train or a station, put it in any of its states and look at it at any level of detail, without running a city. A robot can be put together part by part, as in a character editor, and each of its parts and clothes is an object of its own too.

REQ coverage: REQ-258, REQ-259 (implemented), REQ-260, REQ-261, REQ-293..REQ-296 (open).

What and why: many objects show in the game only under conditions - a building going up needs a project, a depot needs a line, a lying robot needs a bedtime. To look at one you have to run a city and wait. The viewer shows it at once. It shows **objects, not model files**: "bed" is the bed as a room has it, with its padding and lit parts in the game's colours, never `bed_soft.obj`; "train" is two cars with doors, wheels and lamps. It opens no save and runs no simulation. Decided by the user on 2026-12-27; decisions: docs/DECISIONS.md (View & rendering). This replaces the asset viewer planned on 2026-12-12, whose text is in git history. Specification and plan: `specs/006-object-viewer/`.

## What holds for every step

- **As in the game.** An object is drawn by the functions the game draws it with: same meshes, colours, finishes, patterns, glow and glass. Where that code sits inside `CityView`, the step moves it out and both call it; nothing is copied. The game's picture does not change by it.
- **States are chosen, not awaited.** The states of the table below are controls of their objects; other conditions are not in this version.
- **Unused objects are marked.** An object the game has code for but never draws is listed with "(unused)" after its name and can be shown like any other. A checkbox "hide unused" is off at the start.
- **Levels.** Every object with levels of detail has a switch for them (REQ-294).
- **One object at a time.** Picking another replaces it.
- **Planned for later:** whole furnished rooms as objects, and a left and a right arm as parts of their own (user 2026-12-27).
- **Not in it:** choosing model files, free recolouring of objects, saving (a robot put together in the viewer is gone when it closes), sounds. The Building object keeps the generator controls and colours the lab has today.

## The objects

| Group | Objects | States to choose |
| --- | --- | --- |
| Buildings | the 18 styles, with the lab's generator controls | finished, open at a floor, going up or coming down with N floors standing; lit windows; level |
| Furniture | each `Ornament` from `Bed` on, by its everyday name | upholstery colour, from those the game uses |
| Building parts | each `Ornament` before `Bed`: windows, air conditioners, portals, spires | none |
| Street | street lamp, tree, park bench, a whole park, a sign with each of its posters | the park's size and seed |
| Metro | train, station platform, viaduct with its piers, buffer stop, depot | train: one car or two, doors, lamps, rolling; depot: at the city's edge or on a roof, number of sidings; viaduct: level |
| Robots | each of the 64 outfits, as the start of a robot put together freely | every body part and garment by itself, movement; level |
| Robot parts and clothes | each of the 77 designs of `sim::Designs()`, as an item without a robot | for clothes the body style they are cut for; level |
| Other items | the 16 kinds of `ItemKind` that are neither body part nor garment, such as cup, wrench and pistol | none; a plain box marked "no model yet" |
| Old box props | the other kinds of `PropKind` | tint, where a part takes it |

By the code of 2026-12-27 only three of the 47 kinds of `PropKind` are named by the game's drawing code: `Tree`, `Bench` and `StreetLamp`. `CityRobots.cpp` can also draw a spot's `item`, but nothing was found that sets one. The other 44 are expected to be unused; REQ-258 settles it.

## Implemented rules

- REQ-258 | `Objects()` lists every object the viewer shows with its group, everyday name, whether the game uses it and whether it has a model: the 18 building styles, every ornament, prop kind, design, outfit and item kind without a model, the park, the sign and the objects of the metro. Names are unique within a group, and `FindObjects` takes a name or `group/name`. Tests hold the unused marks against generated buildings, the code of `app/`, and what new robots can get. | `app/ObjectList.hpp`, `app/ObjectList.cpp`, `tests/ObjectListTests.cpp`

- REQ-259 | Furniture, building parts, box props, a sign with each poster, the building site and the park are drawn from plain data in meters that the city view and the viewer share: `OrnamentDraws` goes through the `LookOf` of the kit, `SiteBoxes` and `ShapeOfPark` are what `AddScaffold` and `AddPark` place, and `LookOfPart` colors every box prop. The city view draws what it drew before: on a saved city with parks, sites, platforms and every kind of depot, the file of `--draws` of `mechapunk-building-trial` was identical and its pictures differed no more than two runs do. | `app/ObjectDraws.hpp`, `app/ObjectDraws.cpp`, `tools/building_trial/Draws.cpp`, `tests/ObjectDrawsTests.cpp`

Found while marking the unused (2026-12-27): nothing places `spire`: `app/BuildingFeatures.cpp` leaves the skyscraper's own spire out when ornaments are on, "the spire is an ornament", so skyscrapers have none (a gap of the game, not changed here). `brace` props a block without a facade of its own that stands out, or any block with the lab's bevels off; the game never turns them off and no generated building has such a block. Of the 47 prop kinds the game names only the street lamp, the tree and the bench. `grid window` is rare: it needs a building without sash windows or an opening over 2.3 m.

## Open and paused steps

#### REQ-260 (Open): W3 - The viewer: pick an object and look at it

- Status: Open (planned, dispatchable)
- Module(s): building-lab, object-view (new)
- Save change: no
- Depends on: W2
- Do: The program shows one chosen object at a time: list, filter, "hide unused", camera down to 0.5 m, size and light; buildings as the game draws them, also going up or coming down; plain boxes marked "no model yet" for the 16 items without a model, in the viewer only; `--object` and `--pictures`; it runs from its own folder. Details: specs/006-object-viewer/plan.md, step W3.
- After this step Buildings, Furniture, Building parts, Street, Other items and Old box props can be shown; the list offers only what can be drawn, and later steps switch on their groups. The street lamp lights the ground as in the game.
- Tests: every item kind without a model has a box that rests on the ground; finding an object by name and the filter; the camera's distance for a small and a large box.
- Check: build, ctest. Run the viewer only if the user says the machine is free; otherwise say in the Outcome that it was not looked at.
- Open files: `app/BuildingLab.cpp`, `app/LabPanels.hpp`, `app/OrbitCamera.hpp`, `app/ObjectList.hpp`, `app/ObjectDraws.hpp`.
- Built (2026-12-27), waiting for the user to try it (T023): the viewer, `--object`, `--pictures` (135 objects, no missing file). Measured in a hidden window: first picture 1.7 s after the start, a pick at most 0.13 s (SC-001). Light is now "time of day" with the game's sun and sky, in place of the lab's daylight and sun direction. Buildings going up or coming down are not in yet. Not tried: the panels by hand, and `--object`. T023, first try: the street lamp at night whited out the camera; the viewer had set its strength from where the lamp waits out of sight, now from where the bulb hangs.

#### REQ-261 (Open): W4 - The metro's objects

- Status: Open (planned, dispatchable)
- Module(s): metro-draws (new), object-draws, metro-look, metro-infra, view-metro
- Save change: no
- Depends on: W3
- Do: Train, station platform, viaduct, buffer stop and depot (at the edge and on a roof) with their states, by functions shared with the game. Details: specs/006-object-viewer/plan.md, step W4.
- Tests: a train of two has twice the bodies of one car, 13.6 m apart; open doors stand further out than closed ones; a platform has two stairs and two signs; a depot has a siding for each train asked for.
- Check: build, ctest. Pictures of a city's metro, and the `--draws` file, are the same before and after (`mechapunk-building-trial`, hidden window).
- Open files: `app/TrainLook.hpp`, `app/InfraLook.hpp`, `app/CityMetroInternal.hpp`; `AddStations` in `app/CityMetro.cpp`, `app/CityStationRoofs.cpp`, `AddDepot` in `app/CityDepots.cpp`.

#### REQ-293 (Open): W5 - A robot put together part by part

- Status: Open (planned, dispatchable)
- Module(s): robot-editor (new), object-view, robot-look, robot-store, robot-crowds, robot-motion
- Save change: no
- Depends on: W3
- Do: A robot from an outfit, a random look or a city's seed and number; each body part (both arms are one) and each garment changed by itself, or none; every mix drawn, with the reason when the game does not have it; standing, walking, sitting or lying. Nothing is saved. Details: specs/006-object-viewer/plan.md, step W5.
- Tests: for each of the 64 outfits the new function gives the pieces of `LookOf`; every design worn is drawn in every mix tried (each part of one style with each other style, each garment alone on each style); a slot set to "none" draws nothing of it; the reasons of (5).
- Check: build, ctest; look at it only if the machine is free.
- Open files: `app/RobotLook.hpp`, `app/RobotLook.cpp`, `app/RobotStore.hpp`, `app/RobotCrowds.hpp`, `app/RobotMotion.hpp`, `sim/include/mechapunk/sim/Wardrobe.hpp`, `tools/robot_trial/Figures.cpp`.

#### REQ-295 (Open): W6 - A robot's parts and clothes as objects of their own

- Status: Open (planned, dispatchable)
- Module(s): loose-parts (new), object-list, object-view, robot-assets
- Save change: no
- Depends on: W5
- Why: robots will be able to drop parts and clothes in a room or elsewhere, where each is drawn without a robot. The viewer shows them first, by the code the game will then use.
- Do: Each of the 77 body parts and garments without a robot, as it is, the bottom of its box on the ground and the middle over its place, by code the game can use later; those with open ends that show are listed here. Details: specs/006-object-viewer/plan.md, step W6.
- Tests: each of the 77 designs draws something, has the bottom of its box on the ground and its middle over its place, and is no larger than a robot; "arms" has both arms, a hand is on its own side only; loading needs no robot and no clip playing.
- Check: build, ctest; look at it only if the machine is free.
- Not in it: dropping parts in the game. That needs the simulation too: today a load refuses a robot without one part in each slot (REQ-279), and items are waiting for their plan (REQ-263).
- Open files: `app/RobotAssets.hpp`, `app/RobotStore.hpp`, `app/RobotLook.hpp`, `app/ObjectList.hpp`, `sim/include/mechapunk/sim/Wardrobe.hpp`, `sim/include/mechapunk/sim/Items.hpp`.

#### REQ-294 (Open): W7 - The switch for levels of detail

- Status: Open (planned, dispatchable)
- Module(s): object-view, building-levels, robot-crowds, loose-parts
- Save change: no
- Depends on: W4, W6
- Do: "As in the game" or one level held at every distance, for buildings, viaduct, robots and their parts; the key L goes to the next. Details: specs/006-object-viewer/plan.md, step W7.
- Tests: "as in the game" gives the levels of `LevelAt`; a chosen level holds at every distance; an open building has no switch.
- Check: build, ctest; look at it only if the machine is free. Then the guide's paragraph on the lab and `docs/MODULES.md` describe the finished viewer.
- Open files: `app/BuildingLevel.hpp`, `app/BuildingBatches.hpp`, `app/SimpleBuilding.hpp`, `app/FacadeLook.hpp`, `app/InfraLook.hpp`, `app/RobotCrowds.hpp`; `AddKit` in `app/CityMassing.cpp`.

#### REQ-296 (Open): W8 - The viewer in the download

- Status: Open (planned, dispatchable)
- Module(s): building-lab; `CMakeLists.txt`
- Save change: no
- Depends on: W7
- Do: The viewer is part of the game's download and updates, beside the game and without a menu entry, and runs there without the development tools. Details: specs/006-object-viewer/plan.md, step W8.
- Tests: none in ctest; `--pictures` from a copy of the bundle outside the repository ends with exit code 0.
- Check: build, ctest, the bundle; the compressed download grows by at most 10 MB. The user starts it once on a PC without the development tools.
- Open files: `CMakeLists.txt`, `docs/PLAYER_README.md`.

New modules go into `docs/MODULES.md` and `scripts/context_budget.py` in the step that makes them.
