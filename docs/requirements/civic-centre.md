# Civic centre

The middle of every city: a square with City Hall and a dead-end intercity station facing each other across it, newcomers who arrive by train, life on the square, and a metro that dives below it.

REQ coverage: REQ-302..REQ-316.

What and why: the city had no middle, City Hall had no building, and newcomers appeared in their homes from nowhere. The user agreed the design on 2026-12-28. The numbers the simulation and the view share are in `specs/008-civic-centre/contracts/centre-geometry.md`, the rules for newcomers in `contracts/newcomers.md` beside it, the saved data and the settings in `data-model.md`, and the reasons in `research.md`.

## Implemented rules

- REQ-302 | Every town and city of at least 4 x 4 crossings has a centre: a square block in the middle of the grid with a street on each side and fixed block lengths round it. The square, the City Hall and station lots and a 16 m strip behind the station stay free of other buildings, a seed town's dormitory and workshop face the square from the west and east, a town's first ring is 230 m, and the metro has a station at the square's south-west corner and lays no track, tails included, on the streets kept for its ramps. | sim/include/mechapunk/sim/Centre.hpp, sim/src/CityCentre.cpp, sim/src/CityGrid.cpp, sim/src/ValidationCentre.cpp, tests/CentreTests.cpp, tests/functional/CentreClaims.cpp
- REQ-303 | The square is paved up to the pavements round it, with two crossing avenues, six planted beds of 24 trees, 20 benches whose 40 places are listed, 10 lamps and a monument in the middle; a round for a performer and the corner for the way up from the metro stay clear. The viewer shows the square and the monument. | app/CentreLook.hpp, app/CentreLook.cpp, app/CityStatic.cpp, app/ObjectList.cpp; tests/CentreLookTests.cpp
- REQ-304 | City Hall stands north of the square from the first day of every town and city that has a centre: `BuildingKind::Civic`, style `CityHall`, 90 x 60 m, 8 floors under two towers with a lower one set back between them, all ending above the highest home the default settings allow. Dark blue steel panels, red strips and ledges, lines of red light, the city's emblem (a robot's head in a gear) and two banners over a wide entrance under a red canopy; every window of the towers is glass set back in the wall with a painted office behind it. Facade tiles and all three levels of detail. The look follows a picture of Night City's City Hall the user gave (2026-12-28), who did not like the first one, a pale stone block under a windowless tower. City Hall owns every room of it for good, checked on load; Inside (2026-12-28, after the user: "internal planning sucks", "top half of the city hall is not used at all"): behind the doors a hall four floors high with galleries round it and a grand stair with a red carpet, which splits in two at a landing under the emblem; the counters where clerks see visitors on both sides of it, the city's papers behind them; offices on floors 1 to 28 of both towers; the mayor's office on floor 8; and on floor 29, at the top, the council chamber in the west tower and the ceremony hall in the east one, both to look at only. Robots on foot between the ground and the floors above walk the grand stair, those who take the lift go round it. Nothing sells, closes, robs, redevelops or takes it down, and it does not count for `metro.minBuildings`. The styles `CentralStation` and `Square` have no kit: plans, batches, simple forms and the inside view pass them by. A robot's condition is now capped by its wear the moment a fight or a bad part adds wear, not up to half an hour later. | app/KitCivic.cpp, sim/src/architect/BuildingStyles.cpp, sim/include/mechapunk/sim/architect/CityHallPlan.hpp, sim/src/architect/LabInteriorCivic.cpp, sim/src/architect/LabInteriorWork.cpp, app/LabInteriorCivicRooms.cpp, app/PlanWays.cpp, sim/src/CityCentre.cpp, sim/src/ValidationCentre.cpp, sim/src/TransitGrowth.cpp, sim/include/mechapunk/sim/architect/BuildingPlan.hpp; tests/CentreTests.cpp, tests/CityHallKitTests.cpp, tests/CityHallInteriorTests.cpp, tests/BuildingBatchesTests.cpp, tests/TransitGrowthTests.cpp, tests/InteriorWindowTests.cpp
- REQ-305 | City Hall employs clerks in its offices, from the first day on: one for every `civic.robotsPerClerk` (100) robots, never fewer than `civic.minClerks` (2) nor more than the desks, office by office. They work from 8:00 to 16:00 for `civic.clerkWage` (110) credits, which City Hall pays; open places are heard of and filled as any other job, and at midnight those above the need are let go, never a robot that is in the office or on its way. The places follow from the population and are not saved. Balance (2026-12-28, save version 87, against version 84 before the centre): seed 1 with 10000 robots for 40 days owed nothing on any day, its treasury rose to 435172 by day 5 (380953 by day 6 before) and stood at 338665 on day 40 (292053 before); towns of seeds 1 to 4 owed nothing in their first 20 days and held 1270 to 1361 after the first (1373 to 1421 before) and 2766 to 3431 after the twentieth (2809 to 3113 before) | sim/src/CivicOffices.hpp, sim/src/CivicOffices.cpp, sim/include/mechapunk/sim/CentreSettings.hpp, sim/src/Openings.cpp, sim/src/Generation.cpp, tests/CivicOfficesTests.cpp
- REQ-306 | City Hall has four clocks, before and behind on the head between its towers and one on the outer side of each tower, 14.8 m across with its middle 103.5 m up: a pale face that glows, brightest in the dark, a rim with a bar for every hour, and two dark hands that show the time of the game. It is drawn at every level of detail and goes, with the emblem, while the building is open. From 100 m over any crossing on the edge of a full-size city no home hides any of it (20 of 20 seeds, 2026-12-28; no workplace did either). The page of City Hall names the building it sits in, and the building's page its owner. The viewer shows the clock by itself and, with the emblem, on City Hall. The user on the new City Hall's pictures (2026-12-28): "quite cool, but windows are flat, need painted interiors"; the windows have rooms since: "that's fine", but the plan of the inside was to be redone (REQ-304); on that and the office rooms (REQ-317): "good, go on" | app/CentreLook.hpp, app/CentreLook.cpp, app/CityStatic.cpp, app/InspectorOrganization.cpp, sim/include/mechapunk/sim/architect/KitPlan.hpp; tests/CentreLookTests.cpp, tests/functional/CentreClaims.cpp
- REQ-307 | The intercity train is four cars, 78 m, white with a dark blue band and a thin red line: a cab with a drawn-out nose at either end, two middle cars, 16 doors of one leaf that push out and slide on the side asked for, seats, lit windows, white lamps ahead and red ones behind. The central station is a hall of glass on steel arches over two tracks that end in it 14 m up, between three platforms of 80 m; a stair with two arms leads up from the doors, and a board of trains hangs behind it. Both are in the viewer: the train with the doors, side, lamps and rolling of the metro's, the hall with and without its vault. The user on the pictures (2026-12-28): "they are ok" | app/IntercityTrain.hpp, app/IntercityTrain.cpp, app/StationHall.hpp, app/StationHall.cpp, app/ObjectView.cpp, scripts/export_forma.py, assets/forma/intercity_*.forma, assets/forma/station_*.forma; tests/IntercityTrainTests.cpp, tests/StationHallTests.cpp

## Open and paused steps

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
