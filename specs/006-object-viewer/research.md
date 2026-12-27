# Research: Object Viewer

Date: 2026-12-27. "Tried" means a temporary change was built and run, then undone; "read" means it follows from the code only.

## R1. Grow the building lab

- **Decision**: `mechapunk-buildings` becomes the viewer and keeps its program name. New code goes into files of its own.
- **Rationale**: it already has the window, camera, light, grid and building controls. The `building-lab` module uses about 20,000 of its 25,000 tokens, so there is no room inside it.
- **Alternatives**: a new program, which would repeat all of that; a mode of the game, which needs a city and a menu entry (against FR-033).

## R2. One way of drawing, shared with the game (read)

- **Decision**: functions return plain draws in metres (mesh name, transform, colour, glow, finish, pattern, glass, poster). `CityView` and the viewer both call them. The building site, park, station platform with its glass roof, and depot move out of `CityView`.
- **Rationale**: FR-005 asks that the viewer follow the game. Plain draws need no graphics card, so tests can read them.
- **Found**: the lab does not draw a building as the game does today. It leaves out `PiecePattern`, and its panes glow without the rooms of `InteriorWindowLook`. W3 corrects this.
- **Alternatives**: copying the code, which would drift apart; running a tiny city in the viewer, which FR-001 rules out.

## R3. What is unused (tried for ornaments, read for props)

- **Decision**: an ornament is used when `GenerateBuilding`, with interiors on, makes it for some example building. A prop kind is used when drawing code names it. Tests hold both lists.
- **Result**: over `ForEachExampleBuilding` only `spire` and `brace` never appear. `brace` has code that places it, so W1 looks for the condition before marking it. Of the 47 prop kinds, drawing code names `Tree`, `Bench` and `StreetLamp`; `CityRobots.cpp` can draw a spot's `item`, but nothing was found that sets one.
- **Cost**: the sweep with interiors took 11 s. The test in ctest uses fewer sizes and seeds, as long as it finds the same ornaments.

## R4. A roof depot without its metro line (read)

- **Decision**: draw the depot from a `LineFrame` and a `Depot` value made up by the viewer.
- **Rationale**: `AddDepot` takes from the city only the frame, the depot's place and signs, its sidings, the line's end and whether the simulation laid the track. The roof branch draws its own curve, lead track, switches and buffers.
- **Risk**: not tried, because the code must first leave `CityView`. It is the first task of W4. If it fails, the edge depot is finished and the user decides about the other.

## R5. A robot held at one level (tried)

- **Decision**: make the part's mesh with level errors that allow only the chosen level. NEE is not changed.
- **Result**: `mechapunk-robot-trial` with 9 robots was run with automatic levels and held at levels 0, 3 and 5. From the same place the robots were visibly drawn at the held level.
- **Found**: all hands, and the feminine and light legs, have no level 5; the game draws nothing of them there. The brooch has none either. The viewer offers a single part only the levels its file has; a whole robot held at level 5 is drawn without them, as in the game, and the panel says so.
- **Alternatives**: a setting in NEE, which needs a pull request and is not necessary.

## R6. Load only the robot parts that are shown

- **Decision**: the viewer reads the part files of the look on screen, when they are first needed, and keeps them. The making of a mesh and a material leaves `RobotStore::MakePart` for a function that the store, the viewer and loose parts all call.
- **Rationale**: `RobotStore` makes crowds for every part and drops the files. The trial, which does the same, took about 2,970 MiB of graphics memory with 9 robots, renderer included. A viewer of one robot does not need that, and players will run it too (FR-033).
- **Alternatives**: `RobotStore` as it is: less code, but no held levels and the memory above.

## R7. Free mixes of body parts and clothes (read)

- **Decision**: a second function beside `RobotLookBook::LookOf` takes any set of designs. For an outfit it gives the same pieces as `LookOf`. Otherwise a garment takes the fit for the torso's style and most of the other garments worn, else the nearest; a piece of the body is left out only when every outfit of that style with one of the garments worn leaves it out.
- **Rationale**: `LookOf` returns nothing for a set that is no outfit. Clothes were cut for the 64 outfits only, so free mixes may clip. The spec accepts this.

## R8. Parts and clothes as items (measured)

- **Decision**: a plain mesh from the vertices of one fit in the rest pose, without a skeleton, moved so that the bottom of its box is on the ground and the middle over its place.
- **Result**: all 77 designs were read from their files. The files are in metres, and the box of each can be computed. By level 0, 6 of the 34 body parts and 12 of the 43 garments have no open edges; the other 59 have some.
- **Limit**: an open edge is not always a visible fault, for example in hair or at a hem. W6 looks at each and makes the list FR-023 asks for.

## R9. Building levels (read)

- **Decision**: `BuildingBatches` with the game's `FacadeLook`: `PartsAt` for full and medium, `Simplify` for simple, `LevelAt` for "as in the game".
- **Rationale**: none of these needs a `CityView`. The lit windows come from the same data at all three levels (FR-025, story 5).

## R10. Items without a model

- **Decision**: one table with a size in metres for each of the 16 item kinds, in the viewer's own files, drawn as the unit box in one neutral colour.
- **Rationale**: kept away from the shared draws, the boxes cannot reach the game (FR-031). A test fails when an item kind is missing from the table.

## R11. The download (measured)

- **Decision**: add the program to the `install` and `bundle` targets in `CMakeLists.txt`. It changes to its own folder at the start when the assets are not in the current one, as the game does.
- **Result**: the shaders, fonts, models, textures and robots are in the download already. Today's program is 14.6 MB, 4.8 MB compressed; the game, which has much more in it, compresses to 6.6 MB. SC-010's 10 MB holds.
- The updater mirrors the whole folder, so updates need no change.

## R12. Camera

- **Decision**: the viewer sets its own nearest distance of 0.5 m. The game's limit of 4 m stays.
- **Rationale**: the near plane is at 0.2 m, so nothing is cut off at 0.5 m.

## R13. Times of SC-001

- **Decision**: keep them.
- **Rationale**: the trial starts the same renderer, loads all robots and measures four views in under 11 s. The viewer loads less. W3 and W5 measure the real times.

## R14. Checking without the window

- **Decision**: `--pictures <folder>` draws every object in a hidden window, saves a picture of each and lists those that stayed empty or missed a file.
- **Rationale**: agents may not drive the visible window. The trial tools already work this way. It answers SC-002 and gives the user pictures for SC-003.
