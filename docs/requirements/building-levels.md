# Building levels of detail

Large cities drawn smoothly: each building at one of three levels by its distance - full, medium without trim, simple boxes with shared facade tiles - without looking different.

REQ coverage: REQ-285..REQ-291 (all implemented).

What and why: every building is drawn with all its pieces however far away it is, about 24,000 batches and 1.6 million pieces in a city of 1,057 buildings, so a picture of the whole city at noon takes 203 ms. A building is made simpler as a whole, never piece by piece, and the simple form is generated from its plan. The specification, design, contract and task list live in `specs/005-building-lod/`: spec.md, plan.md (the steps BL1 to BL7 below are its table), research.md (R1..R11), data-model.md, quickstart.md, contracts/facade-tiles.md and tasks.md - the task numbers (T001..T052) in the entries below refer to that tasks.md.

## Implemented rules

- REQ-285 | The levels of detail of buildings were tried before they were built, in `tools/building_trial`, which draws a saved city in a hidden window: windows, night, shadows, a flight across both switches and all 18 styles. The user saw the pictures, had the brightness of far windows corrected and agreed to go on (2026-12-26). `BuildingLevel` holds the distances: medium beyond 110 m and back below 100, simple beyond 440 m and back below 400. `FacadeKinds` finds a building's walls, their window cells and the cell of every pane. The numbers are under "The trial" below. | app/BuildingLevel.hpp, app/BuildingLevel.cpp, app/FacadeKinds.hpp, app/FacadeKinds.cpp, tools/building_trial/main.cpp, tests/BuildingLevelTests.cpp, tests/FacadeKindsTests.cpp
- REQ-286 | Every finished building keeps batches of its own (`BuildingBatches`), split into those always drawn and those of its trim - the frames that do not stand on a roof - which only the full level draws. An open building draws none of them. Streets, lamps and parks are grouped in squares of 400 m instead of 100, because their 1,797 batches took about 10 of the 30 ms of the whole city at noon. Close up the pictures are those of before, but for at most 0.03% of the pixels. The medium level alone saves little, about 5% at noon; the gain comes with the simple level (REQ-289). | app/BuildingBatches.hpp, app/BuildingBatches.cpp, app/CityMassing.cpp, app/CityStatic.cpp, app/CityView.cpp, tools/building_trial/Costs.cpp, tests/BuildingBatchesTests.cpp
- REQ-287 | Each kind of wall of the 18 styles has a facade tile, a picture of up to 4 by 4 window cells of the real wall: 66 tiles in `assets/textures/facades`, 6.6 MB, with a catalogue. `mechapunk-facade-bake` makes them, the same bytes every time. The catalogue holds a fingerprint of the pieces, colours, ornament models and window shader behind each tile; a test works them out again and names the outdated ones (proven by changing the colour of the frames: 59 of 66 were named). Walkway sides, open parking decks and the slopes and struts round a narrower floor have no tile: their pieces are drawn. The user approved the look of all 18 styles by day at 400 m (2026-12-26); none has to stay at the medium level. | app/FacadeTiles.hpp, app/FacadeTiles.cpp, app/FacadeExamples.hpp, app/FacadeExamples.cpp, tools/facade_bake/main.cpp, tools/facade_bake/Photograph.cpp, tests/FacadeTilesTests.cpp
- REQ-288 | A building far away is its simple form: walls with tiles, roofs, roof gear, neon, signs and loose panes. `LightWindows` lights the panes `WindowLit` lights and rolls the dice `InteriorWindow.fsh` rolls, so every level shows the same rooms; `kDiceNudge` in both places keeps processor and graphics card on the same side of a rounding step (it changed the colour of a few lit windows once). `WindowMap` holds the cells of all buildings; a demolished building's place is used again. Compared over all styles on the city's and on generated buildings, 43 of 37,701 panes differ, most on ground floors. The windows the trial had missed before were there: its pixels were coarser than the 13 cm of glass in a slit. | app/SimpleBuilding.hpp, app/SimpleBuilding.cpp, app/WindowMap.hpp, app/WindowMap.cpp, assets/shaders/InteriorWindow.fsh, tests/SimpleBuildingTests.cpp, tests/WindowMapTests.cpp
- REQ-289 | Buildings beyond 440 m are drawn in the game as their simple forms, joined in one mesh a material for each district of 400 m (`DistrictPlan`). A change of a building shows in the next picture; a change of level alone keeps to 2 ms a picture. Tiles are read and districts made behind the loading screen, which counts the buildings; missing or damaged tiles are logged and the medium level is drawn. `ParkPlan` makes again only the parks beside a lot that changed, `KitPlans` plans many buildings on all cores. A depot, ten buildings at once and the slowest hundredth of the buildings take more than 10 ms in one picture, known limits; the user saw no stutter in the game and approved (2026-12-26). | app/BuildingDistricts.hpp, app/BuildingDistricts.cpp, app/FacadeLook.hpp, app/FacadeLook.cpp, app/ParkPlan.cpp, app/KitPlans.cpp, app/CityView.cpp, tests/BuildingDistrictsTests.cpp, tests/ParkPlanTests.cpp
- REQ-290 | Viaducts and rails are batches by squares of 200 m (`TrackCells`), so that those out of view are skipped; they were one batch each for the whole city, 14 million triangles in every pass of every view. In a square beyond 440 m (and until it is nearer than 400) a span is a beam of 12 triangles with the ends, width and height of the model of 578 (`BeamOf`). Seen from above the city and from 440 m, by day and night, the lines stay visible and at most 0.3% of the pixels change. | app/TrackCells.hpp, app/TrackCells.cpp, app/InfraLook.hpp, app/InfraLook.cpp, app/CityStatic.cpp, app/CityMetro.cpp, tests/InfraLookTests.cpp
- REQ-291 | [historical-proof] The whole was measured in the reference city against the limits of the specification, the user approved side-by-side pictures of all 18 styles, and a clean copy of the public repository builds and passes its tests (2026-12-26). The numbers and the limits that do not hold are under "The last measurement" below. | tools/building_trial/main.cpp, tools/building_trial/Changes.cpp

## Changing buildings, flying and faults (REQ-289, 2026-12-26)

Reference city, 1600x900, noon, in `mechapunk-building-trial --parts b` with the game's own view. The user tried it in the game on 2026-12-26: the loading screen counts the buildings, no change of level catches the eye, a far building opens and closes, and no stutter shows at high speed while buildings go up or come down. The depots stay as they are, a known limit (user, 2026-12-26).

- Shown at once: buildings demolished, put back, scaffolded, finished, opened and closed at about 60, 250, 500 and 2,800 m are right in the next picture, and afterwards the picture is that of before. Only a building between 400 and 440 m may come back simple where it was medium: a new building takes its level without the margin.
- One building, whole update (2.5 ms of it is there without any change): finishing one takes 2.4 ms in the middle of all 1,045 buildings, 11 at 99 of 100, 20 at most; adding one 3.5, 17 and 20. It was about 49 ms more than a usual picture for any building that came or went, because all parks of the city were made again: `ParkPlan` now makes only those beside the lot. The slow ones are a few large buildings whose rooms take long to plan.
- Ten at once: 16 to 42 ms in one picture (up to 116 before). `KitPlans` works them out on all cores; what remains is the upload.
- A line's depot: about 70 ms, as the whole metro is drawn again with it (`DrawMetro`). This was so before the levels. It misses SC-006, as do the slowest hundredth of the buildings and ten at once.
- Flying, in a quiet run: at 32 to 640 m/s 21 to 27 ms in the middle, 31 the longest, at most 4 over the neighbouring pictures. In other runs single pictures took 20 to 30 ms longer, with and without the simple level and also when nothing changed, while other programs used the graphics card. After a jump of the camera between city and street the first picture takes 5 to 8 ms over the average in quiet runs; proposed limit: 10.
- Small movements change no level: the margins are 10 and 40 m (`BuildingLevelTests`). The flight across both switches with the game's classes differs from picture to picture as much as today, at most 0.3 of 255 more.
- Opening the city: the view is made in about 1.2 s, against 1.3 to 1.5 without simple buildings before; the first picture takes as long as before. The loading screen counts the buildings.
- Faults: with `facades.json` or `facades_base.png` missing or cut off, the log names the file and all 1,036 buildings are drawn at the medium level.
- At first (T043, REQ-289, reference city, 1600x900, 2026-12-26, one run), milliseconds a picture before and now: noon 191 and 17.6 in the whole city, 77 and 27.1 district, 60 and 27.1 low, 59 and 26.6 street; night 73 and 13.5, 20 and 14.5, 19 and 14.5, 17 and 14.0. All 30 districts take 5.7 ms together, 0.62 the longest; in a flight at 150 m a second the longest picture spent 1.92 ms on them. Night brightness within 0.5%, the district view 2.3% brighter; twinkling at most 1.6% more. From 5 to 7 o'clock and from 18 to 20 the brightness stays within 2.4%. Shadows move in every picture as before. A far building opened and closed again shows as before.

## The trial

Trial of REQ-285 (T005 to T018 done 2026-12-26; approved by the user on 2026-12-26, T019). Reference city, 1600x900, milliseconds a picture, today and with levels (districts of 400 m; trim is frames that do not stand on a roof; viaduct as today). Ranges are repeated runs of the same scene; in one run everything, today's form too, was up to a fifth slower (levels 32 to 39).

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

After REQ-286 and REQ-290 (three runs, 2026-12-26), milliseconds a picture. "In the game now" has no simple level yet; "with the simple level" is the trial's.

| View | Noon: before | Noon: in the game now | Noon: with the simple level | Night: now | Night: with the simple level |
| --- | --- | --- | --- | --- | --- |
| Whole city | 195 to 208 | 190 to 195 | 17 to 20 | 75 to 76 | 14 to 15 |
| District | 81 to 93 | 78 to 83 | 27 to 31 | 20 to 22 | 15 to 17 |
| Low | 63 to 69 | 61 to 65 | 27 to 31 | 21 to 22 | 15 to 17 |
| Street | 61 to 64 | 59 to 62 | 27 to 31 | 18 to 19 | 14 to 17 |

## The last measurement (REQ-291, 2026-12-26)

Reference city, 1600x900, three runs with nothing else on the graphics card, milliseconds a picture. "Before" is every building at the full level and the viaducts as spans.

| View | Noon: before | Noon: now | Night: before | Night: now |
| --- | --- | --- | --- | --- |
| Whole city | 190.7 to 202.8 | 19.5 to 20.2 | 73.4 to 75 | 14.2 to 14.6 |
| District | 77.9 to 78.3 | 28.7 to 29.4 | 19.7 to 20.5 | 14.8 to 15 |
| Low | 60.4 to 61.6 | 28 to 29 | 19.8 to 20.5 | 15.2 to 15.6 |
| Street | 58.7 to 60 | 27.5 to 28 | 17.4 to 18 | 14.3 to 14.7 |

- SC-001 and SC-002 hold: at most 33 ms at noon, no view slower than before. The margin is thin: while another program works on the graphics card the closer views take 34 to 39, and one of the four runs before took 34.2 in the low view.
- SC-003: the user approved the pictures of all 18 styles at 100 and 400 m, noon and night.
- SC-004: night brightness within 0.3%, the district view 2.5% brighter.
- SC-005: 13 of 8,503 panes differ, 2 of them in whether they are lit; the other 11 have no pane at that spot in the simple picture.
- SC-006 holds for single buildings but the slowest hundredth; not for ten at once and for depots (above), accepted by the user.
- SC-007: no change of level catches the user's eye in the game.
- SC-008: opening a city takes no longer than before. Nothing is prepared at the first start; the tiles come with the game.
- Parks by squares of 400 m cost 1 to 3 ms a picture against one batch for the city; squares of 1,600 m gained 1.5 ms in the whole city only and made a change of a building slower.
- FR-018: nothing in `sim/` changed since the first step. FR-019: a clean copy of the public repository at `5340bf7` builds and passes its 705 tests.
- The bundle holds the tiles and both shaders of the simple form and is 193 MB, 5.6 more than before.
