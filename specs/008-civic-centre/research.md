# Research: Civic Centre

Date: 2026-12-28. "Run" means a program was run, "read" means it follows from the code, "worked out" means arithmetic. Nothing here has been built yet.

## R1. The square needs a grid of 4 x 4 (run)

- **Decision**: a new town starts with 4 x 4 intersections (`city.seedGridSize` 3 to 4); the square is the middle block. Generated cities start their search at 5 x 5 instead of 4 x 4. Of an even number of blocks, the lower middle one is taken.
- **Rationale**: 3 x 3 intersections have one in the middle, not a block. `LayStreetRing` adds one ring with the same gap on all sides, so the middle block stays the middle.
- **Result**: 20 towns of 120 days (`--town --days 120`, seeds 1 to 20) reached 361 robots each; with `--set city.seedGridSize=4` 19 reached 361 and one 360. The larger start costs nothing.
- **Found**: every town ends at the same number, so growth is held by `population.immigrantsPerNight`, not by homes or jobs. SC-004 is therefore a weak check. Quickstart compares money and unemployment too.

## R2. Fixed block sizes round the square (worked out)

- **Decision**: the gaps next to the square are fixed, all others stay drawn from 90 to 230 m. Between intersections, middle to middle: square 134 x 134; City Hall's row 230; the station's row 134; the columns west and east of the square 190. The first gap beyond the station's row is 230 in every city; in a town that makes the first ring 230 on all sides.
- **Rationale**: ramps need length (R7), and the station needs depth: 134 less the 22 m street leaves 112 m, enough for an 80 m platform and a hall in front of it.
- **Alternatives**: drawn gaps, with a line staying above ground where a ramp does not fit. That would leave some cities without the underground station, by chance.

## R3. The square and the civic buildings in the saved city

- **Decision**: a new `BuildingKind::Civic` with the styles `CityHall`, `CentralStation` and `Square`. The square is a building of one floor whose lot is the block and whose one room is the place robots visit. `City::centre` (data-model.md) names the three buildings, the interchange and the strip of the track.
- **Rationale**: every destination, route, visit and save works with a room in a building. A place without a building would need a second kind of destination everywhere.
- **Found**: construction, redevelopment, gangs and zoning ask for `Habitat` or `Workplace` by name, so they leave `Civic` alone. Places that treat "not a habitat" as a workplace need a look: `Inspector.cpp`, `InspectorProject.cpp`, `ProjectLists.cpp`, `StatisticsConstruction.cpp`, `BuildingPlan.cpp`, `PlanRooms.cpp`.
- `Dorm` must stay the last style; the new ones go before it.

## R4. Land kept free (read)

- **Decision**: the constructor of `LandMap` takes the strip of the intercity track, 16 m wide, from the station's back to 4 km out.
- **Rationale**: construction, streets, the metro authority, validation and the parks all make their `LandMap` themselves, some without `LandOf`. In the constructor none can forget it. Streets are not lots, so rings still cross the strip.

## R5. Intercity track apart from the metro's

- **Decision**: a guideway of its own in `City::intercity`, of the same type as the metro's, straight at 14 m, with two tracks and a switch before the platforms. A plain timetable from settings, not `Timetable`.
- **Rationale**: the planner, `TrackMarks`, the timetable and validation read every segment of `City::guideway` as metro track. The type can be shared, so `PoseAt` and the drawing of viaducts serve both.
- **Height**: 14 m is the deck of north-south track. East-west metro lines at 8 m pass below, as they pass below north-south lines today. So the platforms are upstairs in the hall.

## R6. The far end of the track (read)

- **Decision**: the view draws a tunnel mouth where the ground ends and hides the train beyond it. It moves out as the city grows. The simulation knows only the distance from the station.
- **Rationale**: the ground is one plane that ends 120 m past the outermost street, and the camera can go 3 km up and see all of it. There is no haze to vanish in.

## R7. The metro below the centre (worked out)

- **Decision**: the interchange is the crossing at the station's western front corner. The east-west line runs there at -8 m, the north-south line at -14 m. The other lines keep 8 and 14 m. Heights at crossings come from one pure function (contracts/centre-geometry.md).
- **Grades**: a track must be above 5 m or below -6 m where it passes a crossing, so each ramp fits between two crossings. With 20 m of easing in each:

  | Ramp | Climb | Length | Steepest |
  | --- | --- | --- | --- |
  | east-west, 8 to -8 m | 16 m | 160 m | 11.4% |
  | north-south, 14 to -6 m | 20 m | 200 m | 11.1% |
  | north-south, -6 to -14 m | 8 m | 104 m | 9.5% |

  The limit is set at 12%. That is steep, but real rubber-tyred metros climb as much.
- **Consequences**: no station where the track slopes (the crossings at -6 m); no line may end at the interchange, since its tail would lie on a ramp; no metro on the other two streets round the square.
- **Found**: `AddCrossings` compares the heights of two segments at their first nodes only. On a ramp that is wrong, so it must compare heights where the tracks meet. `DeckOf` knows only the direction and becomes a function of the crossing too.
- **Alternatives**: track straight below the square, off the streets: the planner, the laying and the stations all work on street nodes.

## R8. Lines of generated cities (read)

- **Decision**: the pattern of stations (`stationOffset`, `stationSpacing`) is moved so that the interchange is one of them. Rows and columns closed by the square get no line. A line through the interchange that has no station beyond it on one side gets one at the next level crossing.
- **Rationale**: today's pattern starts at the second intersection and would miss the interchange in half of the grid sizes.

## R9. Newcomers on the way

- **Decision**: the night's rules choose a newcomer as today, with the same draws, but put it into `WorldState::expected` with its home, job, savings and train. When that train opens its doors the robot joins `robots`, its savings are created, and it sets out from the station.
- **Rationale**: a robot already in `robots` would pay rent, draw support, wear out and count in statistics before it is there.
- **Cost**: everything that asks which homes or jobs are free must count the held ones. The list is in contracts/newcomers.md.
- **Numbers**: a town gets 3 newcomers a day, plus those who replace scrapped robots; a city of 10000 got at most 3 a day in 3 days. Six trains a day are plenty.

## R10. From the train to the street

- **Decision**: a new route step, `Alight`, from the booked place in the car to the hall. The robot's room is then the station's hall, and `PlanRoute` goes on as from any room.
- **Rationale**: the view follows the steps of a route; without a step it would have to invent a way, and the robot would jump.

## R11. A free place among the venues (read)

- **Decision**: `RoomKind::Square` has `VenueRules` with price 0 and no staff, but is not in `VenueKinds()`. `Decide` goes over a new list, the venues and the square.
- **Rationale**: `VenueKinds()` also decides which shops are generated, opened and founded. `IsVenue` is asked in about ten more places as "is this a business"; prices, closing, firms and founding must leave the square out.
- **Rain**: the square's effects count less the harder it rains, for the choice as for the visit.

## R12. Clerks (run)

- **Decision**: `RoomKind::CivicOffice`, one shift from 8:00, 110 credits a shift (`civic.clerkWage`); one clerk for 100 robots, at least 2, at most the desks of the plan. The places follow the population every night.
- **Result**: today's tax on day 1 of a town is 232 to 277 credits (seeds 1 to 4), with about 1400 in the treasury; 2 clerks cost 220 before their level. At day 120 taxes are about 2500 to 3000 against 440. At 10000 robots they are about 111000 against 11000.
- **Risk**: a new town has little to spare. SC-005 needs the 40 day run and a look at the first 20 days of a town.

## R13. City Hall's shape (read)

- **Decision**: a nineteenth style of the building kit, in the deco facade under panels of its own: 8 floors with rooms and two towers up to 38 floors, 122 m, with a lower one set back between them (changed 2026-12-28 after a picture the user gave; first a block under one windowless tower). Floors are 3.2 m; the tallest homes have 31, 99 m. The clock faces and hands are pieces the view draws from the game's time.
- **Rationale**: the kit gives rooms, stairs, doors, levels of detail and the open floors for nothing. The towers are `Hall` masses, tall rooms without floors; the offices in their windows are painted.
- **Settings**: the height is fixed and meant for the default settings; `city.maxFloors` can be raised until homes pass it (spec FR-007).
- **Limit**: the skyscraper style of workplaces allows up to 90 floors. SC-006 speaks of homes only; its claim reports a workplace that hides the tower without failing.

## R14. Models: sculta, not Blender

- **Decision**: the station's hall, the train and the monument are made with sculta (`assets/forma`), exported by `scripts/export_forma.py`.
- **Rationale**: the guide prescribes it, and the metro train, viaduct and platforms are made so. Blender was mentioned in the discussion before the guide was read.

## R15. Seeing below ground (read)

- **Decision**: with the interchange selected, the ground is drawn as four planes round an opening, and the station box, its trains and riders are drawn. Closed, nothing below ground is drawn. NEE is not changed.
- **Rationale**: the ground is one plane of its own batch, so it can be exchanged alone. Hiding robots nobody can see is allowed (guide, rule 4).
- **Found**: robots spread over the whole width of a street, so in a block with a ramp they would walk through its opening. There they must keep to the pavements.

- **Built (2026-12-29)**: the ground and the centre's streets are cut round any number of openings (`Without`), not four planes round one: ramps and stairs are always open, the station only while it is chosen or the followed robot or train is below. Glass covers that opening. Cars are drawn up to 20 m into a tunnel, so that none vanishes at its mouth.

## R16. Room in the modules (run)

`context_budget.py`: `generation` 24981 of 25000, `money` 24897, `stocking` 24825, `building-kit` 24946, `validation` 24355. New code goes into files of its own, and generation and validation are split before they get more (pure moves, proven by the seed 7 replay).
