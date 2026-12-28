# Civic centre

The middle of every city: a square with City Hall and a dead-end intercity station facing each other across it, newcomers who arrive by train, life on the square, and a metro that dives below it.

REQ coverage: REQ-302..REQ-316.

What and why: the city had no middle, City Hall had no building, and newcomers appeared in their homes from nowhere. The user agreed the design on 2026-12-28. The numbers the simulation and the view share are in `specs/008-civic-centre/contracts/centre-geometry.md`, the rules for newcomers in `contracts/newcomers.md` beside it, the saved data and the settings in `data-model.md`, and the reasons in `research.md`.

## Implemented rules

None yet.

## Open and paused steps

#### REQ-302 (Open): CC1 - The centre on the land

- Status: Open (planned 2026-12-28, dispatchable)
- Module(s): centre (new), city-grid (new), generation, streets, network-plan, validation-centre (new)
- Save change: yes - the next free version (84 when planned); never at once with another save change
- Depends on: nothing
- Meets: FR-001..004, FR-006, FR-014 of `specs/008-civic-centre/spec.md`
- Do: (1) Pure moves first, each its own commit with the seed 7 replay: streets and stations out of `City.cpp`; room in `validation`. (2) `Centre.hpp` with the numbers of [centre-geometry](../../specs/008-civic-centre/contracts/centre-geometry.md). (3) Fixed gaps, 4 x 4 for towns, 5 x 5 as the first try of a city, streets that are never left out. (4) `City::centre` with the corners, the interchange and the strip; `LandMap` takes the strip, the square's block and the two civic lots, so nothing is built there until their steps. (5) The dormitory and workshop face the square. (6) The first ring is 230 m. (7) The pattern of stations goes through the interchange, and no line runs on the closed streets (R8); track stays above ground until CC13.
- Tests: Create `tests/CentreTests.cpp`: the blocks, lots and streets of contracts/centre-geometry.md in a town and in a city; the same seed gives the same centre (FR-006); a hand-built city without a centre is valid; the first ring keeps the square in the middle; nothing fits on the strip, the square or the civic lots. Create `tests/functional/CentreClaims.cpp` with the claim on the square's place (SC-001) and the 1000 day claim (SC-002) of quickstart.md, for the land only
- Check: build, ctest with `-L gl` and `-L functional`, budget, quick run.
- Open files: those the tasks of this step name in `specs/008-civic-centre/tasks.md`.

#### REQ-303 (Open): CC2 - The square drawn

- Status: Open (planned 2026-12-28, dispatchable)
- Module(s): centre-look (new), park-plan, object-list, object-view
- Save change: no
- Depends on: REQ-302
- Meets: FR-005, FR-035 of `specs/008-civic-centre/spec.md`
- Do: Paving, trees, benches, lamps and the monument on the square, as plain draws the viewer uses too. The benches' places are kept for CC12.
- Tests: Create `tests/CentreLookTests.cpp`: paving, trees, benches, lamps and the monument lie inside the lot, none on another, and the benches' places are listed
- Check: build, ctest, budget.
- Open files: those the tasks of this step name in `specs/008-civic-centre/tasks.md`.

#### REQ-304 (Open): CC3 - City Hall's building

- Status: Open (planned 2026-12-28, dispatchable)
- Module(s): centre, building styles, building-kit, object-list, transit-growth
- Save change: yes - the next free version (84 when planned); never at once with another save change
- Depends on: REQ-302
- Meets: FR-007, FR-009, FR-011, FR-033 of `specs/008-civic-centre/spec.md`
- Do: (1) `BuildingKind::Civic` and the style. The station and the square have no style of the kit: batches, facade tiles, simple forms, plans and the inside view pass them by, and their own files draw them. Go through the places of R3 that take "not a habitat" for a workplace. (2) A nineteenth style in the kit: rules, masses, a plan with a public hall, offices and a council chamber. `building-kit` is full: new masses go into a file of their own. (3) The facade tiles and the simple form for the levels of detail. (4) The building stands from the first day and belongs to City Hall. Founding, prices, upkeep and sales leave civic rooms alone, and `metro.minBuildings` does not count civic buildings (FR-033).
- Tests: Extend `tests/CentreTests.cpp` and `tests/BuildingKitTests.cpp`: City Hall stands north of the square from day one, belongs to City Hall, has its rooms, and is never sold, closed, founded in or taken down; its tower is higher than the highest home the default settings allow; it does not count for `metro.minBuildings` (FR-033)
- Check: build, ctest with `-L gl` and `-L functional`, budget, quick run.
- Open files: those the tasks of this step name in `specs/008-civic-centre/tasks.md`.

#### REQ-305 (Open): CC4 - Clerks

- Status: Open (planned 2026-12-28, dispatchable)
- Module(s): civic-offices (new), venues, settings
- Save change: yes - the next free version (84 when planned); never at once with another save change
- Depends on: REQ-304
- Meets: FR-010; SC-005 of `specs/008-civic-centre/spec.md`
- Before (2026-12-28, save version 84): seed 1 with 10000 robots for 40 days owed nothing on any day, its treasury rose to 380953 by day 6 and stood at 292053 on day 40; towns of seeds 1 to 4 owed nothing in their first 20 days and held 1373 to 1421 after the first and 2809 to 3113 after the twentieth.
- Do: `CivicOffice` with its staff rules, places by population each night, hired through `Openings` as any job. Run the balance of the quickstart and write the numbers into the entry. If a new town falls into debt, lower `civic.minClerks` to 1 before touching wages.
- Tests: Create `tests/CivicOfficesTests.cpp`: places follow the population between the least number and the desks; clerks are hired, walk to work and are paid by City Hall; places above the need close without a robot at work in them
- Check: build, ctest, budget, and the 40 day run of quickstart.md "Balance".
- Open files: those the tasks of this step name in `specs/008-civic-centre/tasks.md`.

#### REQ-306 (Open): CC5 - The clock, and City Hall's pages

- Status: Open (planned 2026-12-28, dispatchable)
- Module(s): centre-look, inspector
- Save change: no
- Depends on: REQ-304
- Meets: FR-008, FR-011; SC-006 of `specs/008-civic-centre/spec.md`
- Do: Four faces and their hands from the game's time, lit in the dark, drawn at every level of detail. Links between City Hall's organization page and its building.
- Tests: Extend `tests/CentreLookTests.cpp`: the angles of the hands at 0:00, 3:00, 9:45 and 23:59, four faces turned outward, lit in the dark
- Check: build, ctest with `-L gl` and `-L functional`, budget, quick run.
- Open files: those the tasks of this step name in `specs/008-civic-centre/tasks.md`.

#### REQ-307 (Open): CC6 - Models of the station and the train

- Status: Open (planned 2026-12-28, dispatchable)
- Module(s): intercity-train (new), object-list, object-view
- Save change: no
- Depends on: nothing
- Meets: FR-012, FR-016, FR-035 of `specs/008-civic-centre/spec.md`
- Do: The hall's arches, glass, platforms and stairs, and the train: a nose with a cab, a middle car, doors and wheels, in white and dark blue. Exported, listed in the object viewer with the states the metro train has. The user judges the pictures before CC7.
- Tests: `tests/IntercityTrainTests.cpp`: the length of the train, a cab at both ends, the doors.
- Check: build, ctest, budget.
- Open files: those the tasks of this step name in `specs/008-civic-centre/tasks.md`.

#### REQ-308 (Open): CC7 - The station, its track and its trains

- Status: Open (planned 2026-12-28, dispatchable)
- Module(s): intercity (new), station-hall (new), centre, view-core
- Save change: yes - the next free version (84 when planned); never at once with another save change
- Depends on: REQ-304, REQ-307
- Meets: FR-012, FR-013, FR-015, FR-017 of `specs/008-civic-centre/spec.md`
- Do: (1) `City::intercity`, its track and validation. (2) The timetable: a pure function from the minute to where each train is. (3) The station with its hall as a room. (4) The view: hall, viaduct in the squares of `TrackCells`, trains, the tunnel mouth at the edge of the ground (R6).
- Tests: Create `tests/IntercityTests.cpp`: the track is straight, level, inside the strip and only south of the square; trains keep the timetable, stop, leave from the other end and never share a track; east-west metro lines and streets pass below. Create `tests/StationHallTests.cpp`: the hall fits its lot and the whole train its platform; every car beyond the tunnel mouth is hidden, and the mouth stands where contracts/centre-geometry.md puts it, for a small city and for one past 4 km
- Check: build, ctest with `-L gl` and `-L functional`, budget, quick run.
- Open files: those the tasks of this step name in `specs/008-civic-centre/tasks.md`.

#### REQ-309 (Open): CC8 - Newcomers come by train

- Status: Open (planned 2026-12-28, dispatchable)
- Module(s): newcomers (new), life-cycle, careers, property, units, construction-demolition
- Save change: yes - the next free version (84 when planned); never at once with another save change
- Depends on: REQ-308
- Meets: FR-018, FR-020..022; SC-003, SC-004 of `specs/008-civic-centre/spec.md`
- Before (2026-12-28, save version 84, `--town --days 120`, seeds 1 to 20): 361 robots in every town; out of work 8, 2, 7, 5, 5, 3, 8, 5, 8, 9, 17, 5, 12, 11, 2, 0, 3, 4, 3, 0 (5.8 on average); treasury 7156, 4775, 6416, 5210, 5293, 4799, 7464, 4714, 6004, 6678, 9278, 5185, 5900, 7138, 4586, 4749, 5777, 4980, 4647, 4790 (5777 on average), nothing owed.
- Do: [newcomers](../../specs/008-civic-centre/contracts/newcomers.md) - `expected`, the two halves, every place that must count held homes, the `Alight` step, validation, the towns of the quickstart.
- Tests: Create `tests/NewcomersTests.cpp`: one test for each place in contracts/newcomers.md "Who must count the held homes and jobs"; nobody joins but from a train; savings are created on arrival only; a held job in a unit that closes the same midnight is dropped; more newcomers than places wait for the next day; a save with newcomers aboard goes on (FR-034); a full city still has its trains
- Check: build, ctest with `-L gl` and `-L functional`, budget, quick run.
- Open files: those the tasks of this step name in `specs/008-civic-centre/tasks.md`.

#### REQ-310 (Open): CC9 - The way from the train to the street

- Status: Open (planned 2026-12-28, dispatchable)
- Module(s): route-walks, station-hall
- Save change: no
- Depends on: REQ-309, pushed together with it
- Meets: FR-019 of `specs/008-civic-centre/spec.md`
- Do: The points of `Alight` in the hall, from the seat in the car to the door on the street, followed by `app/RouteWalks.hpp`; no step begins where the one before did not end. Pushed together with REQ-309: without this step a newcomer would jump.
- Tests: Extend `tests/RouteWalksTests.cpp` and `tests/StationHallTests.cpp`: every part of `Alight` begins where the one before ended.
- Check: build, ctest, budget.
- Open files: those the tasks of this step name in `specs/008-civic-centre/tasks.md`.

#### REQ-311 (Open): CC10 - The square as a place to go

- Status: Open (planned 2026-12-28, dispatchable)
- Module(s): square-life (new), square-spots (new), outings, venues, view-robots
- Save change: yes - the next free version (84 when planned); never at once with another save change
- Depends on: REQ-303, REQ-304
- Meets: FR-023..025, FR-028; SC-007 of `specs/008-civic-centre/spec.md`
- Do: The square as a room to visit: rules, the list `Decide` goes over, rain, a day of closing at midnight. Go through the uses of `IsVenue` (R11). When rain starts, visitors end their visit and go elsewhere. Places on benches and groups that stand and talk, with the ways to them from the street, come in this step too: no robot visits before it has a place to stand. Test: a robot without credits goes there; in rain fewer do.
- Tests: Create `tests/SquareLifeTests.cpp`: a lonely robot without credits goes to the square, pays nothing and is less lonely after; in the heaviest rain at most half as many go as on the same dry day (SC-007); when rain starts, visitors leave on foot; a full square is passed over; no price, firm, closing or founding ever touches it. Create `tests/SquareSpotsTests.cpp`: every visitor up to the capacity has a spot of its own, off the benches' backs, trees and monument; the way from the street to each spot is free
- Check: build, ctest, budget, quick run (money adds up).
- Open files: those the tasks of this step name in `specs/008-civic-centre/tasks.md`.

#### REQ-312 (Open): CC11 - Performers and tips

- Status: Open (planned 2026-12-28, dispatchable)
- Module(s): square-life, settings
- Save change: yes - the next free version (84 when planned); never at once with another save change
- Depends on: REQ-311
- Meets: FR-024, FR-026..028 of `specs/008-civic-centre/spec.md`
- Do: Once every ten minutes on a dry evening, with nobody playing, one visitor may begin (`square.performStartPercent`); robots that like synth music are preferred. Watchers gain fun and may tip as they leave, from their budget for the day. Rain, the time or the performer's own plans end it.
- Tests: Extend `tests/SquareLifeTests.cpp`: at most one performs, only on dry evenings; watchers have more fun than visitors without music; tips leave the watcher and reach the performer, and money adds up; rain, the time and the performer's own plans end it; a save during a performance goes on
- Check: build, ctest, budget, and the 40 day run of quickstart.md "Balance".
- Open files: those the tasks of this step name in `specs/008-civic-centre/tasks.md`.

#### REQ-313 (Open): CC12 - Life on the square drawn, and its page

- Status: Open (planned 2026-12-28, dispatchable)
- Module(s): square-spots, inspector, simulation-host
- Save change: no
- Depends on: REQ-312
- Meets: FR-025, FR-029 of `specs/008-civic-centre/spec.md`
- Do: A ring of watchers round the performer, reached on foot from the places of CC10. The page with visitors and the performance. The performer uses clips the robots have; an instrument is not part of this version.
- Tests: Extend `tests/SquareSpotsTests.cpp`: the crowd stands in a ring, faces the performer, and nobody jumps when the music starts or ends
- Check: build, ctest, budget.
- Open files: those the tasks of this step name in `specs/008-civic-centre/tasks.md`.

#### REQ-314 (Open): CC13 - Metro track below ground

- Status: Open (planned 2026-12-28, dispatchable)
- Module(s): centre, track-extension, track-laying, network-plan, validation
- Save change: yes - the next free version (84 when planned); never at once with another save change
- Depends on: REQ-302, REQ-308
- Meets: FR-030, FR-031; SC-008 of `specs/008-civic-centre/spec.md`
- Do: (1) `DeckAt` in place of `DeckOf`, ramps of three pieces. (2) `AddCrossings` compares heights where tracks meet. (3) The planner: closed streets, no station on a slope, a stop at the interchange, no line that ends there; the same for generated lines. (4) Validation of grades and of heights at crossings. Without a centre the heights are today's, proven by the existing track tests unchanged. Try a ramp in a test before the planner is touched.
- Tests: Create `tests/DeckHeightTests.cpp`: the heights and grades of contracts/centre-geometry.md at every crossing and along every ramp; without a centre the heights are today's
- Check: build, ctest with `-L gl` and `-L functional`, budget, quick run.
- Open files: those the tasks of this step name in `specs/008-civic-centre/tasks.md`.

#### REQ-315 (Open): CC14 - Ramps and the underground station drawn

- Status: Open (planned 2026-12-28, dispatchable)
- Module(s): underground (new), metro-infra, view-core, route-walks
- Save change: no
- Depends on: REQ-314
- Meets: FR-032 of `specs/008-civic-centre/spec.md`
- Do: (1) Ramps with their walls and openings, tunnels, the station box with ways up to the square and the station. (2) Trains and riders below ground are drawn only when the station is open. (3) The opening in the ground (R15). (4) Robots keep to the pavements in blocks with a ramp.
- Tests: Create `tests/UndergroundTests.cpp`: walls and openings follow the track; the four planes and the opening cover the ground once; trains and riders are hidden exactly while below ground and the station is not open; walks in a block with a ramp keep to the pavements
- Check: build, ctest, budget.
- Open files: those the tasks of this step name in `specs/008-civic-centre/tasks.md`.

#### REQ-316 (Open): CC15 - Claims, limits, documents

- Status: Open (planned 2026-12-28, dispatchable)
- Module(s): functional tests, documents
- Save change: no
- Depends on: REQ-302 to REQ-315
- Meets: FR-034, FR-035; SC-001..009 of `specs/008-civic-centre/spec.md`
- Do: The claims of the quickstart on all seeds, `speed_check.py`, `coverage.py`, the documents, the graph, the trace report, and the user's look in the game.
- Tests: the claims of `tests/functional/CentreClaims.cpp`.
- Check: every check of quickstart.md.
- Open files: those the tasks of this step name in `specs/008-civic-centre/tasks.md`.
