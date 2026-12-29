# Tasks: Civic Centre

**Input**: [plan.md](./plan.md), [spec.md](./spec.md), [research.md](./research.md), [data-model.md](./data-model.md), [contracts/centre-geometry.md](./contracts/centre-geometry.md), [contracts/newcomers.md](./contracts/newcomers.md), [quickstart.md](./quickstart.md)

**Tests**: included (constitution, plan). Write a step's tests first and see them fail.

**Read for each task**: its step (CC1 to CC15) in plan.md "The steps" and its REQ entry in `docs/requirements/civic-centre.md`.

**Rules for every commit**

- Run quickstart.md "Every step (agent)", with the additions it names for generation and simulation.
- A new source or test file is listed in `CMakeLists.txt` or `tests/CMakeLists.txt`, in `scripts/context_budget.py` and in `docs/MODULES.md` in the same task. A module that would pass 25k tokens is split first, as a pure move with a commit of its own.
- Tag code and tests with their REQ; regenerate `docs/TRACE_REPORT.md` when a tag or registry file changes.
- Commit to `master` and push. Never drive or screenshot the game window unless the user says the machine is free.

**"Bump the save"** means the guide's rule 3: version in `sim/include/mechapunk/sim/Save.hpp`, names of new enum values in `sim/src/Save.cpp`, new fixture and its row in `tests/fixtures/saves/`, `tests/SaveFixtureTests.cpp`. Two tasks that bump the save never run at once.

**"Close REQ-XXX"** means: run the `reviewer` agent; mark the entry Implemented in `docs/requirements/civic-centre.md`; update `docs/REQUIREMENTS.md`, `docs/IMPLEMENTATION_GUIDE.md`, `ROADMAP.md`, `docs/MODULES.md`, `docs/DECISIONS.md` where they change, the trace report and `graphify-out/`; commit and push.

## Phase 1: Setup

- [X] T001 Write the entries REQ-302 to REQ-316 as open steps in `docs/requirements/civic-centre.md` (status, modules, save change, dependencies, what to do, tests, check, files to open, as in `docs/requirements/construction.md`), from plan.md "The steps"; add the file and the numbers to `docs/REQUIREMENTS.md`, `docs/IMPLEMENTATION_GUIDE.md` and `ROADMAP.md`, and answer the open question on civic halls in `docs/DECISIONS.md`
- [X] T002 Commit `specs/008-civic-centre/`, `CLAUDE.md` and the registry files, then refresh `graphify-out/GRAPH_REPORT.md` (plan.md, Gate 1)
- [X] T003 With a fresh build and before any code changes, run quickstart.md "Towns before and after" and "Balance"; write population, `out of work` and treasury of all 20 towns and the 40 day figures into the REQ-309 and REQ-305 entries of `docs/requirements/civic-centre.md`; keep a seed 7 save outside the repository for the replays

## Phase 2: Foundational - room for the code (blocks every story)

**Purpose**: pure moves; the seed 7 replay is byte for byte the same.

- [X] T004 Move streets and stations out of `sim/src/City.cpp` into the new `sim/src/CityGrid.cpp`; prove it with the seed 7 replay
- [X] T005 Make room in the module `validation`: move a topic out of `sim/src/Validation.cpp` into a file and module of its own; prove it with the seed 7 replay

**Checkpoint**: the same city as before, with room in both modules.

## Phase 3: US1 - A city with a middle (P1) - MVP

**Goal**: every city has a square in its middle, with land kept for City Hall, the station and the track.

**Independent test**: towns and full cities on several seeds have the square in the middle; after years of growth it is still empty and still the middle. City Hall and the station stand on their plots from US2 and US3 on.

### REQ-302 (CC1): the land

- [X] T006 [P] [US1] Create `tests/CentreTests.cpp`: the blocks, lots and streets of contracts/centre-geometry.md in a town and in a city; the same seed gives the same centre (FR-006); a hand-built city without a centre is valid; the first ring keeps the square in the middle; nothing fits on the strip, the square or the civic lots
- [X] T007 [P] [US1] Create `tests/functional/CentreClaims.cpp` with the claim on the square's place (SC-001) and the 1000 day claim (SC-002) of quickstart.md, for the land only
- [X] T008 [US1] Create `sim/include/mechapunk/sim/Centre.hpp` with the numbers of contracts/centre-geometry.md and data-model.md `CityCentre.square`, `CityCentre.cityHall`, `CityCentre.station`, `CityCentre.corners`, `CityCentre.interchange` and `CityCentre.strip`; add it to `City` in `sim/include/mechapunk/sim/City.hpp`
- [X] T009 [US1] Create `sim/src/CityCentre.cpp` and use it in `sim/src/City.cpp` and `sim/src/CityGrid.cpp`: the fixed gaps, 5 x 5 as the first try of a city, the streets that are never left out; in `sim/src/Settings.cpp` and `sim/include/mechapunk/sim/Settings.hpp` the default and least value of data-model.md `Settings.city.seedGridSize`
- [X] T010 [US1] Let the constructor of `LandMap` in `sim/src/Land.cpp` take the strip, the square's block and the two civic lots (research.md R4)
- [X] T011 [US1] Place the dormitory and the workshop in `sim/src/CityBuildings.cpp` on the west and east side, facing the square
- [X] T012 [US1] Make the first ring 230 m in `sim/src/Streets.cpp`
- [X] T013 [US1] Move the pattern of stations in `sim/src/CityGrid.cpp` so that it passes the interchange, and keep lines off the closed streets there and in `sim/src/NetworkPlan.cpp` (research.md R8); run the claim `APlannedCityGrowsAGridOfLines` on 20 seeds
- [X] T014 [US1] Create `sim/src/ValidationCentre.cpp` with the rules under data-model.md "CityCentre"
- [X] T015 [US1] Bump the save; correct the tests that depended on yesterday's cities by their scene, not by another seed; close REQ-302 in `docs/requirements/civic-centre.md`

### REQ-303 (CC2): the square drawn

- [X] T016 [P] [US1] Create `tests/CentreLookTests.cpp`: paving, trees, benches, lamps and the monument lie inside the lot, none on another, and the benches' places are listed
- [X] T017 [P] [US1] Model the monument in `assets/forma/centre_monument_plinth.forma` and `assets/forma/centre_monument_figure.forma` and export it with `scripts/export_forma.py` (research.md R14)
- [X] T018 [US1] Create `app/CentreLook.hpp` and `app/CentreLook.cpp` with the draws of the square, and draw them from `app/CityStatic.cpp`; `app/ParkPlan.cpp` keeps off the square
- [X] T019 [US1] Add the monument and the square to `app/ObjectList.cpp` and `app/ObjectView.cpp` (FR-035), look at their pictures from `--pictures`, and close REQ-303 in `docs/requirements/civic-centre.md`

**Checkpoint**: a town starts round a square that stays.

## Phase 4: US2 - City Hall works in a building (P1)

**Goal**: a monumental City Hall with a clock tower, and clerks at work in it.

**Independent test**: find the tower from the edges of a full-size city by day and night and read the time; follow a clerk through a day.

### REQ-304 (CC3): the building

- [X] T020 [P] [US2] Extend `tests/CentreTests.cpp` and `tests/BuildingKitTests.cpp`: City Hall stands north of the square from day one, belongs to City Hall, has its rooms, and is never sold, closed, founded in or taken down; its tower is higher than the highest home the default settings allow; it does not count for `metro.minBuildings` (FR-033)
- [X] T021 [US2] Add `BuildingKind::Civic` and the styles and rooms of data-model.md "Building, Room" (`Building.kind`, `Building.style`, `Room.kind`) to `sim/include/mechapunk/sim/City.hpp`, and go through every place of research.md R3 that takes "not a habitat" for a workplace; let batches, facade tiles, simple forms, plans and the inside view pass by the styles `CentralStation` and `Square`, which have no kit, with a test in `tests/BuildingBatchesTests.cpp`
- [X] T022 [US2] Add City Hall's rules in `sim/src/architect/BuildingStyles.cpp` and its plan with public hall, offices and council chamber in the new `sim/src/architect/LabInteriorCivic.cpp`
- [X] T023 [US2] Add its masses and tower in the new `app/KitCivic.cpp`, its simple form in `app/SimpleBuilding.cpp` and its entry in `app/ObjectList.cpp`; bake the facade tiles in `assets/textures/facades`
- [X] T024 [US2] Raise it in `sim/src/CityCentre.cpp`, owned by City Hall; leave civic rooms out of founding, prices, upkeep and sales, and civic buildings out of the count in `sim/src/TransitGrowth.cpp`
- [X] T025 [US2] Extend `sim/src/ValidationCentre.cpp`, bump the save, and close REQ-304 in `docs/requirements/civic-centre.md`

### REQ-305 (CC4): clerks

- [X] T026 [P] [US2] Create `tests/CivicOfficesTests.cpp`: places follow the population between the least number and the desks; clerks are hired, walk to work and are paid by City Hall; places above the need close without a robot at work in them
- [X] T027 [US2] Create `sim/src/CivicOffices.cpp` with the nightly review, the staff rules of `CivicOffice` in `sim/src/Venues.cpp`, and data-model.md `Settings.civic.robotsPerClerk`, `Settings.civic.minClerks` and `Settings.civic.clerkWage` in `sim/src/Settings.cpp`
- [X] T028 [US2] Bump the save; run quickstart.md "Balance" for the city and the first 20 days of towns on seeds 1 to 4, write the figures beside those of T003 (SC-005), and close REQ-305 in `docs/requirements/civic-centre.md`

### REQ-306 (CC5): the clock and the pages

- [X] T029 [P] [US2] Extend `tests/CentreLookTests.cpp`: the angles of the hands at 0:00, 3:00, 9:45 and 23:59, four faces turned outward, lit in the dark
- [X] T030 [US2] Add faces and hands to `app/CentreLook.cpp` and draw them at every level of detail from `app/CityStatic.cpp`
- [X] T031 [US2] Link the organization's page in `app/InspectorOrganization.cpp` and the building's page in `app/Inspector.cpp` to each other (FR-011)
- [X] T032 [US2] Add the claim that the tower is seen above the homes from every edge (SC-006) to `tests/functional/CentreClaims.cpp`; workplaces that hide it are printed, not failed, and close REQ-306 in `docs/requirements/civic-centre.md`
- [X] T033 [US2] **STOP**: ask the user to look at the town as in quickstart.md "In the game", points 1 and 2; record what they say in the REQ-306 entry of `docs/requirements/civic-centre.md`

**Checkpoint**: the city has a landmark that works.

## Phase 5: US3 - Newcomers arrive by train (P1)

**Goal**: intercity trains come and go, and everybody who joins the city gets off one.

**Independent test**: in a town with free beds and jobs, follow a newcomer from the train to its home.

### REQ-307 (CC6): the models

- [X] T034 [P] [US3] Model the hall's arches, glass, platforms and stairs as `assets/forma/station_*.forma` to the sizes of contracts/centre-geometry.md, and export them with `scripts/export_forma.py`
- [X] T035 [P] [US3] Model the train as `assets/forma/intercity_*.forma`: nose with cab, middle car, doors, wheels, white and dark blue; export it with `scripts/export_forma.py`
- [X] T036 [US3] Create `app/IntercityTrain.hpp` and `app/IntercityTrain.cpp` with the train's pieces, doors and lights, and `tests/IntercityTrainTests.cpp` for its length, cabs and doors
- [X] T037 [US3] Add the train and the hall to `app/ObjectList.cpp` and `app/ObjectView.cpp` with the states of the metro train (FR-035)
- [X] T038 [US3] **STOP**: show the user the pictures of both from `--pictures`; correct them until the user agrees; close REQ-307 in `docs/requirements/civic-centre.md`

### REQ-308 (CC7): the station, its track and its trains

- [X] T039 [P] [US3] Create `tests/IntercityTests.cpp`: the track is straight, level, inside the strip and only south of the square; trains keep the timetable, stop, leave from the other end and never share a track; east-west metro lines and streets pass below
- [X] T040 [P] [US3] Create `tests/StationHallTests.cpp`: the hall fits its lot and the whole train its platform; every car beyond the tunnel mouth is hidden, and the mouth stands where contracts/centre-geometry.md puts it, for a small city and for one past 4 km
- [X] T041 [US3] Create `sim/include/mechapunk/sim/Intercity.hpp` and `sim/src/Intercity.cpp`: data-model.md `IntercityLine.track` and `IntercityLine.platformMeters`, and the timetable from data-model.md `Settings.intercity.trainsPerDay`, `Settings.intercity.firstArrivalMinute`, `Settings.intercity.minutesBetween` and `Settings.intercity.standMinutes`; the ranges go into `sim/src/Settings.cpp`, and a test runs the timetable at both ends of each
- [X] T042 [US3] Raise the station with its `StationHall` in `sim/src/CityCentre.cpp`, owned by City Hall, and validate line and station in `sim/src/ValidationCentre.cpp`
- [X] T043 [US3] Create `app/StationHall.hpp` and `app/StationHall.cpp`: the hall's draws and where platforms, stairs and doors are
- [X] T044 [US3] Create `app/CityIntercity.cpp`: viaduct, trains, hall and tunnel mouth (research.md R6), called from `app/CityView.cpp`
- [X] T045 [US3] Bump the save, and close REQ-308 in `docs/requirements/civic-centre.md`

### REQ-309 (CC8) and REQ-310 (CC9): newcomers, pushed together

- [X] T046 [P] [US3] Create `tests/NewcomersTests.cpp`: one test for each place in contracts/newcomers.md "Who must count the held homes and jobs"; nobody joins but from a train; savings are created on arrival only; a held job in a unit that closes the same midnight is dropped; more newcomers than places wait for the next day; a save with newcomers aboard goes on (FR-034); a full city still has its trains
- [X] T047 [P] [US3] Extend `tests/RouteWalksTests.cpp` and `tests/StationHallTests.cpp`: every part of `Alight` begins where the one before ended, from the place in the car to the door on the street
- [X] T048 [US3] Add data-model.md `Newcomer.robot`, `Newcomer.credits`, `Newcomer.day`, `Newcomer.train`, `Newcomer.car` and `Newcomer.place` to `sim/include/mechapunk/sim/Intercity.hpp`, and `expected` to `sim/include/mechapunk/sim/World.hpp`
- [X] T049 [US3] Move `AddNewcomer` from `sim/src/LifeCycle.cpp` into the new `sim/src/Newcomers.cpp` as the two halves of contracts/newcomers.md "The night", keeping the order of the draws, with the one function that gives the held homes and jobs
- [X] T050 [US3] Use that function in every place contracts/newcomers.md lists: `sim/src/LifeCycle.cpp`, `sim/src/Careers.cpp`, `sim/src/CareersHomes.cpp`, `sim/src/Property.cpp`, `sim/src/ConstructionDemolition.cpp`, `sim/src/EconomyStatistics.cpp`, `sim/src/Units.cpp`
- [X] T051 [US3] Add `Alight` to `sim/include/mechapunk/sim/Route.hpp` and `sim/src/Route.cpp`, begin the newcomer's route with it in `sim/src/Walks.cpp`, and check it in `sim/src/ValidationRoutes.cpp`
- [X] T052 [US3] Validate `expected` in `sim/src/ValidationCentre.cpp` by the rules under data-model.md "Newcomer", and bump the save
- [X] T053 [US3] Follow `Alight` in `app/RouteWalks.hpp` with the points of `app/StationHall.cpp`, and draw newcomers in their seats in `app/CityIntercity.cpp`, from `expected`, which `app/SimulationHost.cpp` puts into the frame
- [X] T054 [US3] Add the claim that every robot that joined came off a train (SC-003) to `tests/functional/CentreClaims.cpp`; run quickstart.md "Towns before and after" and compare with T003 (SC-004)
- [X] T055 [US3] Close REQ-309 and REQ-310 in `docs/requirements/civic-centre.md`, then **STOP**: ask the user to follow a newcomer as in quickstart.md "In the game", point 3, and record what they say there

**Checkpoint**: nobody appears from nowhere any more.

## Phase 6: US4 - Life on the square (P2)

**Goal**: robots meet on the square for nothing, and listen to a performer in the evening.

**Independent test**: watch the square on a dry and on a rainy day, at noon, in the evening and late at night.

### REQ-311 (CC10): a place to go

- [X] T056 [P] [US4] Create `tests/SquareLifeTests.cpp`: a lonely robot without credits goes to the square, pays nothing and is less lonely after; in the heaviest rain at most half as many go as on the same dry day (SC-007); when rain starts, visitors leave on foot; a full square is passed over; no price, firm, closing or founding ever touches it
- [X] T057 [US4] Raise the square as a building with one `Square` room in `sim/src/CityCentre.cpp`, and give the room its rules in `sim/src/Venues.cpp`, outside `VenueKinds()` (research.md R11)
- [X] T058 [US4] Let `Decide` in `sim/src/Outings.cpp` go over the venues and the square, and go through the other uses of `IsVenue` that research.md R11 speaks of
- [X] T059 [US4] Create `sim/src/SquareLife.cpp` with the effect of rain, on the choice and on the visit, and visitors who leave when it starts, and data-model.md `Settings.square.rainPercent` in `sim/src/Settings.cpp`
- [X] T060 [P] [US4] Create `tests/SquareSpotsTests.cpp`: every visitor up to the capacity has a spot of its own, off the benches' backs, trees and monument; the way from the street to each spot is free
- [X] T061 [US4] Create `app/SquareSpots.hpp` and `app/SquareSpots.cpp`: benches and groups, with the ways to them
- [X] T062 [US4] Place robots by them in `app/CityRobots.cpp` and `app/CityRoutes.cpp`, walking when a spot changes, never jumping
- [X] T063 [US4] Bump the save, and close REQ-311 in `docs/requirements/civic-centre.md`

### REQ-312 (CC11): performers and tips

- [X] T064 [P] [US4] Extend `tests/SquareLifeTests.cpp`: at most one performs, only on dry evenings; watchers have more fun than visitors without music; tips leave the watcher and reach the performer, and money adds up; rain, the time and the performer's own plans end it; a save during a performance goes on
- [X] T065 [US4] Create `sim/include/mechapunk/sim/Performance.hpp` with data-model.md `Performance.performer`, `Performance.startedAt`, `Performance.endsAt` and `Performance.tips`, and validate it in `sim/src/ValidationCentre.cpp`
- [X] T066 [US4] Add the performance to `sim/src/SquareLife.cpp`, with data-model.md `Settings.square.performFromMinute`, `Settings.square.performToMinute`, `Settings.square.performMinutes`, `Settings.square.performStartPercent`, `Settings.square.musicFunPercent`, `Settings.square.tipPercent` and `Settings.square.maxTip` in `sim/src/Settings.cpp`
- [X] T067 [US4] Bump the save, run quickstart.md "Balance", and close REQ-312 in `docs/requirements/civic-centre.md`

### REQ-313 (CC12): seen on the square

- [X] T068 [P] [US4] Extend `tests/SquareSpotsTests.cpp`: the crowd stands in a ring, faces the performer, and nobody jumps when the music starts or ends
- [X] T069 [US4] Add the ring round the performer to `app/SquareSpots.cpp` and the playing robot to `app/CityRobots.cpp`, with clips the robots have
- [X] T070 [US4] Create `app/InspectorSquare.cpp` with visitors and performance, from data that `app/SimulationHost.cpp` puts into the frame
- [X] T071 [US4] Close REQ-313 in `docs/requirements/civic-centre.md`, then **STOP**: ask the user to look as in quickstart.md "In the game", point 4, and record what they say there

**Checkpoint**: the square is alive.

## Phase 7: US5 - The metro dives under the centre (P3)

**Goal**: two lines pass and stop below the street between square and station.

**Independent test**: let a town grow until a line serves the centre; follow a rider to the square and another into the station's hall.

### REQ-314 (CC13): track below ground

- [X] T072 [P] [US5] Create `tests/DeckHeightTests.cpp`: the heights and grades of contracts/centre-geometry.md at every crossing and along every ramp; without a centre the heights are today's
- [X] T073 [US5] Put `DeckAt` into `sim/src/CityCentre.cpp` and `sim/include/mechapunk/sim/Centre.hpp`, and lay one ramp with it in a test in `tests/TrackExtensionTests.cpp`; if it cannot be laid within the grade, **STOP** and ask the user
- [X] T074 [US5] Use `DeckAt` instead of `DeckOf` in `sim/src/TrackExtension.cpp` and `sim/src/TrackLaying.cpp`, with ramps of three pieces, and let `AddCrossings` compare heights where tracks meet
- [X] T075 [US5] Give `sim/src/NetworkPlan.cpp` and the lines of `sim/src/CityGrid.cpp` the rules for stations and ends of lines in contracts/centre-geometry.md; extend `tests/TransitGrowthTests.cpp` with the stop at the interchange and the 190 m column west of it
- [X] T076 [US5] Give riders at the interchange a way out to the square or into the station's hall, whichever is nearer their goal (FR-031), in `sim/src/Walks.cpp`, with a test in `tests/DeckHeightTests.cpp`
- [X] T077 [US5] Check grades and heights at crossings in `sim/src/ValidationGuideway.cpp`
- [X] T078 [US5] Add the claim on lines below the square (SC-008) to `tests/functional/CentreClaims.cpp`, run it and `APlannedCityGrowsAGridOfLines` on 20 seeds, bump the save, and close REQ-314 in `docs/requirements/civic-centre.md`

### REQ-315 (CC14): ramps and the station drawn

- [X] T079 [P] [US5] Create `tests/UndergroundTests.cpp`: walls and openings follow the track; the ground and its openings cover it once; riders and trains below ground are hidden while the station is not open, but for those at an opening; walks in a block with a ramp keep to the pavements
- [X] T080 [US5] Create `app/Underground.hpp` and `app/Underground.cpp`: ramps, tunnel, the station box and its ways up
- [X] T081 [US5] Draw them in `app/CityTracks.cpp` and `app/CityMetro.cpp`, without piers under a ramp, and open the ground in `app/CityView.cpp` when the interchange is selected (research.md R15)
- [X] T082 [US5] Lead riders through the station box in `app/RouteWalks.hpp`, and keep robots in blocks with a ramp on the pavements in `app/CityRoutes.cpp`
- [ ] T083 [US5] Close REQ-315 in `docs/requirements/civic-centre.md`, then **STOP**: ask the user to look as in quickstart.md "In the game", point 5, at the steepness of the ramps too, and record what they say there

**Checkpoint**: the centre is whole.

## Phase 8: Polish and closing (REQ-316, CC15)

- [ ] T084 Run every claim of quickstart.md "Claims about whole cities" on seeds 1 to 20 with `tests/functional/CentreClaims.cpp`, now with buildings, track and metro, and correct what fails
- [ ] T085 Run `scripts/speed_check.py` and `scripts/coverage.py` with nothing else running (SC-009); write the figures into `docs/requirements/quality.md`; a broken limit is mended, not loosened
- [ ] T086 Go through FR-001 to FR-035 and SC-001 to SC-009 of `specs/008-civic-centre/spec.md` and name for each the test, the figure or the user's word that shows it, in the REQ-316 entry of `docs/requirements/civic-centre.md`
- [ ] T087 Close REQ-316 in `docs/requirements/civic-centre.md`, and mark the feature done in `ROADMAP.md` and `docs/IMPLEMENTATION_GUIDE.md`

## Dependencies

- Phase 1, then Phase 2, then US1. Every other story needs US1's land.
- **US2** needs US1. It brings `BuildingKind::Civic`, which US3 and US4 use.
- **US3** needs US2's T021. Its models (T034 to T038) need nothing but T003 and can start any time.
- **US4** needs US1 and T021. It does not need US3.
- **US5** needs US1 and, for the way into the hall (T076), US3's T042 and T043.
- Tasks that bump the save, T015, T025, T028, T045, T052, T063, T067 and T078, run one after another in this order.

## Parallel examples

- **US1**: T006 and T007; T017 beside the whole of REQ-302.
- **US2**: T026 beside T022 and T023; T029 beside T027.
- **US3**: T034 and T035 beside US1 or US2; T039 with T040; T046 with T047.
- **US4**: T060 and T061 beside T057 to T059; T068 beside T070.
- **US5**: T079 and T080 beside T074 to T077, once T073 has shown a ramp.

## Implementation strategy

1. **MVP**: Phases 1 to 3. A town starts round a square that stays; the plots of City Hall and the station are still empty.
2. **First version to show**: add US2. The square has its landmark, and the user looks for the first time.
3. **Then** US3, US4 and US5, each ending with the user's look. Each can be released alone.
4. If US5 fails at T073, the centre works without it: the metro stays above ground, off the closed streets.
