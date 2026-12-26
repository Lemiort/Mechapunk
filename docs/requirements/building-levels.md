# Building levels of detail

Large cities drawn smoothly: each building at one of three levels by its distance - full, medium without trim, simple boxes with shared facade tiles - without looking different.

REQ coverage: REQ-285..REQ-291 (open).

What and why: every building is drawn with all its pieces however far away it is, about 24,000 batches and 1.6 million pieces in a city of 1,057 buildings, so a picture of the whole city at noon takes 203 ms. A building is made simpler as a whole, never piece by piece, and the simple form is generated from its plan. The specification, design, contract and task list live in `specs/005-building-lod/`: spec.md, plan.md (the steps BL1 to BL7 below are its table), research.md (R1..R11), data-model.md, quickstart.md, contracts/facade-tiles.md and tasks.md - the task numbers (T001..T052) in the entries below refer to that tasks.md.

## Implemented rules

None yet.

## Open and paused steps

#### REQ-285 (Open): BL1 - The trial

- Status: Open (planned 2026-12-26)
- Module(s): building-levels (new), facade-tiles (new), building-trial (new)
- Save change: no
- Depends on: nothing
- Do: T005 to T020. Pure rules for a building's level and for its walls, window cells and panes; a tool that draws the reference city in a hidden window with the medium level, simple buildings with the real lit windows, districts of 200, 400 and 800 m, the night view, shadows, a flight across both switches and all 18 styles. The game does not change. Stop rule: nothing else starts until the user has seen the pictures and numbers and agreed; the feature stops or its design changes if lit windows cannot be made to match, the night view still glows, a reference view stays over 33 ms at noon, or the switches catch the eye.
- Tests: `tests/BuildingLevelTests.cpp`, `tests/FacadeKindsTests.cpp`.
- Check: build, ctest; quickstart.md "The trial"; the user decides (T019).
- Trial (T005 to T018 done 2026-12-26; waits for the user's decision, T019). Reference city, 1600x900, milliseconds a picture, today and with levels (districts of 400 m; trim is frames that do not stand on a roof; viaduct as today). Ranges are repeated runs of the same scene; in one run everything, today's form too, was up to a fifth slower (levels 32 to 39).

  | View | Noon: today | Noon: levels | Without the viaduct |
  | --- | --- | --- | --- |
  | Whole city | 195 to 202 | 29 to 31 | 29 |
  | District | 81 to 83 | 33 to 34 | 33 |
  | Low | 64 to 66 | 32 to 34 | 33 |
  | Street | 62 to 64 | 33 to 35 | 31 to 32 |

  At night the whole city goes from about 78 to 18, the other views from about 20 to 16. Three views stand at the limit of 33 at noon, not safely under it.
  - Windows: 30 of 8,794 panes compared over all styles differ: 7 in whether they are lit, 23 where the comparison found no pane in the simple picture.
  - Night brightness: the whole city within 1%, the district view up to 2.8% brighter, low and street within 0.4%. No glow. A small camera step changes 3% more pixels strongly than today in the whole city and the district.
  - Brightness of each window: the user saw simple windows darker than real ones. They took their room from the tile, so a tile with dark curtains made whole buildings dim: 25% fewer pixels brighter than 160 of 255 in the whole city, 72% fewer for a point tower. Now each pane draws its own room from the same dice as InteriorWindow.fsh: 4,423 against 4,409 such pixels in the whole city, 4% more in the district.
  - Flight (240 pictures, 2 m apart, from 520 m down to 42 m): neighbouring pictures differ as much as they do today, at most 0.2 of 255 more. Whether the switches catch the eye is for the user to say.
  - Districts of 200, 400, 800 m for the whole city: 1,429, 526, 216 draws; putting one together takes 0.5, 1.4, 4.6 ms, at most 1.3, 3.6, 11.4. No size meets both limits of the plan (300 draws, 2 ms).
  - 111 tiles, baked in 50 s.
- Open files: research.md, data-model.md, `app/KitLook.*`, `app/BuildingKitInternal.hpp`, `app/CityMassing.cpp`, `tools/robot_trial/main.cpp` as the pattern of a trial.

#### REQ-286 (Open): BL2 - Batches by building, and the medium level

- Status: Open (planned 2026-12-26)
- Module(s): building-levels, view-core
- Save change: no
- Depends on: REQ-285
- Do: T021 to T024. Each building keeps its own batches, split into those always drawn and those of trim and small clutter, which only the full level draws. An open building is drawn as today. `CityView.hpp` does not grow.
- Tests: `tests/BuildingBatchesTests.cpp`.
- Check: build, ctest; the trial: every view faster, close-up pictures equal to before (FR-002).
- Open files: `app/CityStatic.cpp`, `app/CityView.cpp`, `app/CityView.hpp`.

#### REQ-287 (Open): BL3 - The facade tiles and the tool that bakes them

- Status: Open (planned 2026-12-26)
- Module(s): facade-tiles, facade-bake (new)
- Save change: no
- Depends on: REQ-285
- Do: T028 to T032. A tool bakes one tile for every kind of wall of the 18 styles; the files are shipped with a catalogue of fingerprints (contracts/facade-tiles.md). The user approves the pictures before they are committed.
- Tests: `tests/FacadeTilesTests.cpp`: AreCurrent, CoverEveryStyle, CatalogueIsSound.
- Check: build, ctest; quickstart.md "Tiles".
- Open files: contracts/facade-tiles.md, `app/FacadeKinds.*`, `tools/building_trial/`.

#### REQ-288 (Open): BL4 - Simple forms and the window map

- Status: Open (planned 2026-12-26)
- Module(s): simple-buildings (new)
- Save change: no
- Depends on: REQ-285; its pictures need REQ-287
- Do: T033 to T038. A building's simple form from its blocks and pieces: walls, boxes, lights, roof panes and which windows are lit, exactly those of `WindowLit`. The window map holds them for the shader.
- Tests: `tests/SimpleBuildingTests.cpp`, `tests/WindowMapTests.cpp`.
- Check: build, ctest; the trial's window comparison and pictures of all styles.
- Open files: data-model.md, `app/FacadeKinds.*`, `assets/shaders/SimpleFacade.*`.

#### REQ-289 (Open): BL5 - Districts: the simple level in the game

- Status: Open (planned 2026-12-26)
- Module(s): building-districts (new), boot-assets, view-core, rendering
- Save change: no
- Depends on: REQ-286, REQ-287, REQ-288
- Do: T039 to T048. Simple buildings joined in one mesh a material for each district; a change to a building shows in the next picture, a change of level alone keeps to 2 ms a picture. Everything that can be prepared is prepared behind the loading screen. Missing or damaged tiles are logged and the medium level is drawn.
- Tests: `tests/BuildingDistrictsTests.cpp`.
- Check: build, ctest; the trial for SC-001, SC-002, SC-004, SC-006; the user checks in the game.
- Open files: data-model.md, `app/BuildingBatches.*`, `app/CityView.cpp`, `app/CityMassing.cpp`, `app/BootAssets.*`.

#### REQ-290 (Open): BL6 - The viaduct from afar

- Status: Open (planned 2026-12-26)
- Module(s): track-look, view-metro
- Save change: no
- Depends on: REQ-285
- Do: T025 to T027. Beyond 440 m a span of the viaduct is a plain beam of 12 triangles instead of the model of 578, chosen for each 100 m cell; the lines stay visible in the view of the whole city.
- Tests: `tests/InfraLookTests.cpp`: the beam has the ends, width and height of the span.
- Check: build, ctest; pictures of the city and of a line at 400 m.
- Open files: `app/InfraLook.*`, `app/CityMetro.cpp`, `app/CityTracks.cpp`, `app/CityDepots.cpp`.

#### REQ-291 (Open): BL7 - Pictures approved, limits measured, documents

- Status: Open (planned 2026-12-26)
- Module(s): building-trial
- Save change: no
- Depends on: REQ-286 to REQ-290
- Do: T049 to T052. Side-by-side pictures of all 18 styles at both distances, noon and night, approved by the user; SC-001 to SC-008 measured; REQ-116 to REQ-118 brought up to date.
- Tests: none new.
- Check: quickstart.md; a clean copy of the public repository builds and passes its tests.
- Open files: quickstart.md, `docs/requirements/buildings-and-kit.md`.
