# Object viewer (the building lab, grown)

The building lab (`mechapunk-buildings.exe`) grown into a viewer of the game's objects: pick a building, a piece of furniture, a robot, a train or a station, put it in any of its states and look at it at any level of detail, without running a city. A robot can be put together part by part, as in a character editor, and each of its parts and clothes is an object of its own too.

REQ coverage: REQ-258..REQ-261, REQ-293..REQ-295 (implemented), REQ-296 (open).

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

- REQ-260 | The viewer shows one object at a time from the list, with a filter and "hide unused", its size in meters and its states: a building finished, open at a floor or going up, furniture in each upholstery, a sign with each poster, a park by size and seed. The camera comes down to 0.5 m, and the time of day sets the game's sun and sky (FR-010). Items without a model are plain boxes marked "no model yet". `--object` opens with an object, `--pictures` pictures each one without a window (135, first picture 1.7 s after the start, a pick at most 0.13 s). Tried by the user on 2026-12-27. | `app/BuildingLab.cpp`, `app/ObjectView.cpp`, `app/ObjectPanels.cpp`, `app/LabBuilding.cpp`, `app/ViewerMain.cpp`, `tests/ObjectViewTests.cpp`

- REQ-261 | The metro's objects: the train of one or two cars with its doors, side, lamps and rolling wheels, lit at night; a station platform with its glass roof and stairs; a stretch of viaduct; a buffer stop; the depot at the city's edge or on a roof, with 1 to 8 tracks. The platform and both depots come from `MetroDraws`, which the city view calls too. A roof depot can be drawn without its line: it takes only a line's frame and the depot's sidings, and the viewer leaves out the line's two ends. The city draws what it drew before: the `--draws` file of a saved city is identical and its pictures differ no more than two runs do. | `app/MetroDraws.hpp`, `app/MetroDraws.cpp`, `app/TrainLights.hpp`, `app/CityDepots.cpp`, `app/CityMetro.cpp`, `tests/MetroDrawsTests.cpp`
- REQ-293 | A robot put together part by part: from one of the 64 outfits, a random look or a city's seed and a robot's number; each slot (both arms are one) set to any design or none, and each garment put on or taken off, any mix being drawn; `JudgeRobot` says why the game has no such robot. It stands, walks, sits or lies, playing or held; a change keeps the movement and the camera. Part files and their full-size pictures are read when first shown; materials and meshes are made by the code the city's robots are made by (`MakeRobotMaterial`, `MakeRobotFits`), and the robot trial's pictures are unchanged. Nothing is saved. The first robot is in view about 0.4 s after it is picked; every part of every outfit, loaded together, holds up to 1.4 GiB of textures, one robot a small share of it. | `app/RobotEditor.hpp`, `app/RobotEditor.cpp`, `app/RobotLook.hpp`, `app/RobotLook.cpp`, `app/RobotStore.hpp`, `tests/RobotLookTests.cpp`
- REQ-295 | Each of the 77 body parts and garments as a thing of its own: the file's vertices in the rest pose as a plain mesh, neither turned nor folded, the bottom of its box on the ground and the middle over its place, a garment in its plain fit; the code (`MakeLooseItem`) knows nothing of the viewer. The panel gives kind, slot, style, price and outfits; each part and garment of the editor's robot opens as an item, and the way back finds the robot and the view as they were. | `app/LooseParts.hpp`, `app/LooseParts.cpp`, `app/ObjectView.cpp`, `tests/LoosePartsTests.cpp`

What shows without a body (FR-023, from the front, back and below pictures, 2026-12-27), for work on the models: the Detective fedora and the Street beanie are see-through from below, having no inside faces; the four faces are thin shells open at the back; the eight hands come with the forearm and a loose ring beyond its end; the two pairs of ears are small separate pieces that hang apart. Other garments show their linings through neck, sleeve, waist and leg openings, as empty clothes would.
- REQ-294 | The switch for levels of detail: "as in the game", which follows the game's rule at the camera's distance, or one level held at every distance; the key L goes to the next, the camera stays, and the panel names the level drawn and the distance. Finished buildings have full, medium and, where every wall has a facade tile, simple, made and drawn as the game does; the viaduct near and far; a robot and a part or garment the levels of its meshes, held through their level errors. A building going up, opened or shown as a wireframe has one level. The same windows are lit at all levels of all 18 styles; close up the simple level shows them whole, where frames and louvres hide part of them at the others. Colours changed in the viewer do not reach the simple level. | app/ObjectLevels.hpp, app/ObjectLevels.cpp, app/LabLevels.hpp, app/LabLevels.cpp, app/LevelInfo.hpp, app/ObjectView.cpp, app/RobotEditor.cpp, app/BuildingLab.cpp, app/ObjectPanels.cpp, tests/ObjectLevelsTests.cpp

Found while marking the unused (2026-12-27): nothing places `spire`: `app/BuildingFeatures.cpp` leaves the skyscraper's own spire out when ornaments are on, "the spire is an ornament", so skyscrapers have none (a gap of the game, not changed here). `brace` props a block without a facade of its own that stands out, or any block with the lab's bevels off; the game never turns them off and no generated building has such a block. Of the 47 prop kinds the game names only the street lamp, the tree and the bench. `grid window` is rare: it needs a building without sash windows or an opening over 2.3 m.

Unused by the list of 2026-12-27, for a later decision on what to tidy up: the ornaments `spire` and `overhang brace`; the four `rain runner` outfits; the garments `Clear raincoat`, `Evening gown`, `Fishnet stockings`, `Monk cowl`, `Monk rope belt`, `Monk skirt`, `Monk wrap` and `Neon kasa hat`; and the box props of every kind but the street lamp, the tree and the bench (44 kinds, the group "old box props"). No body part is unused.

## Open and paused steps

#### REQ-296 (Open): W8 - The viewer in the download

- Status: Open (planned, dispatchable)
- Module(s): building-lab; `CMakeLists.txt`
- Save change: no
- Depends on: W7
- Done so far (2026-12-27): in the bundle with the game's icon, and named in the player readme. From a copy of the bundle outside the repository, with only Windows on the PATH and another current folder, `--pictures` saved 1336 pictures and ended with exit code 0 (first picture after 6.2 s on that first start). The compressed download went from 202,402,027 to 207,574,436 bytes, 5.2 MB more. Left: the user goes through quickstart.md "In the viewer" (SC-003, SC-009) and starts the download on a PC without the development tools.
- Do: The viewer is part of the game's download and updates, beside the game and without a menu entry, and runs there without the development tools. Details: specs/006-object-viewer/plan.md, step W8.
- Tests: none in ctest; `--pictures` from a copy of the bundle outside the repository ends with exit code 0.
- Check: build, ctest, the bundle; the compressed download grows by at most 10 MB. The user starts it once on a PC without the development tools.
- Open files: `CMakeLists.txt`, `docs/PLAYER_README.md`.

New modules go into `docs/MODULES.md` and `scripts/context_budget.py` in the step that makes them.
