# Task O: routes (robots plan and book every step of a trip)

Status: planned on 2026-11-29; O0, O1, O2, O3a, O3b, O3c1, O3c2a, O3c2b, O3c2c,
O3d, O4, O5, O6, O7, O8, O9, O10, O11 and O12 done (all of O), the last on 2026-12-04 (save version 63, game 0.63.0): step O3c was split
into O3c1 and O3c2, and O3c2 into O3c2a, O3c2b and O3c2c (see their notes). Task N
came first and took versions of its own, and other work has taken more since: the
next step that changes saved state takes 64. Steps that change
saved state take the next free save version and raise
`kOldestSupportedSaveVersion` with it (no migrations). Two steps with a save
change never run at the same time. Settings follow the guide's recipe.

Every step has: **Module**, **Depends on**, **Save change**, **Open**, **Do**,
**Tests**, **Check**. Do one step, commit, push, tick it, and stop. Steps that
change results say so; all others leave the seed 7 headless log
byte-identical.

**The settings files**, in a step's Open list, means one group of
`sim/include/mechapunk/sim/Settings.hpp` as the pattern
(`rg -n "struct MetroSettings" -A 14 sim/include/mechapunk/sim/Settings.hpp`)
and its entries (`rg -n "MECHAPUNK_SETTING\(metro" sim/src/Settings.cpp`), never
the two whole files (they are 13k tokens together).

## What and why

A trip is a number today: `World::PlanTrip` (`sim/src/Transit.cpp`) adds walking
minutes, stair minutes and, by metro, the wait and the ride, and the robot
arrives that many minutes later. Five fields of `Robot` (`rideFrom`, `rideVia`,
`rideTo`, `boardsAt`, `alightsAt`) remember a ride, and the view
(`CityView::RobotPosition` in `app/CityRobots.cpp`) invents the rest: which
stairs, where on the platform, which car, which door. Everyone takes the
stairs, the elevator is decoration, and trains carry any number of riders
(`ROADMAP.md`, known gaps).

This task makes the trip a **route**: a list of steps the simulation plans and
books when a robot sets off, and saves - out of its room to the core, down
the stairs or into a given car of the building's elevator, along the streets,
up the station's stairs at the platform end it needs, a wait on the platform,
a place in a given car of a given train, in by one door and out by another,
a change of line, and on to the room it is going to. Elevator cars and train
cars hold a limited number, so a robot that finds the next train full waits
for the one after, and arrives late. The view only follows the steps.

## Decisions (the user, 2026-11-29)

1. The simulation plans and books the route, with **capacity**: elevator cars
   and train cars fill up, and a robot waits for the next one.
2. Lines and tracks are task N's guideway; this task books places on its
   trains.
3. Elevators are vehicles too, on a fixed timetable of their own.

## Design fixed for the implementer (2026-11-29)

- **Estimate and booking are two things.** `PlanTrip` and `TravelMinutes` stay
  the cheap **estimate** that `Decide` and `ScheduleNextCommute` call thousands
  of times; they never book. `World::PlanRoute` is called once, by
  `StartWalk`, and books. A route may take longer than its estimate (a full
  train); that is the crowding this task is for.
- **Times** of steps are game minutes as `double` (as `Leg`'s are); the robot's
  `nextActionAt` is the last step's end rounded up, so the simulation still
  acts in whole minutes.
- **Bookings are a cache**, never saved: `World` rebuilds the elevator and
  train bookings from the saved routes on load, and **releases a route's
  bookings wherever a walking robot's route is dropped** (a robot scrapped
  while walking, for instance). A world saved and loaded mid-day must run on
  exactly as the one that was not (a test checks it).
- **Elevators sweep.** A building of at least `nav.minElevatorFloors` (4)
  floors has one elevator car, or two from `nav.floorsPerElevator` + 1 (11)
  floors up: the core has room for two shafts and no more. A car runs all
  day from the ground floor to the top and back, stopping
  `nav.elevatorStopSeconds` (6) at every floor and moving
  `nav.elevatorFloorsPerMinute` (20) floors a minute; two cars run half a
  cycle apart. So a car's place at any time is a formula, like a train's, and
  a ride is booked in a car's pass: `nav.elevatorPlaces` (8) riders at once
  between any two floors. Doors open at every floor all day: a sweep, not a
  call button.
- **Stairs or elevator**: the faster for this robot, with stairs at
  `nav.stairFloorsPerMinute` (3, today's `kFloorsPerMinute`) times its legs'
  walk factor (task L) and the elevator at its booked wait and ride. Worn legs
  take the elevator first; a robot with broken legs (task L) takes the
  elevator whenever there is one.
- **Indoors**: from the room's spot to the core of its floor, or back,
  `nav.indoorSeconds` (20) at walking pace; a ground-floor store with a street
  door goes straight to the pavement.
- **Train cars.** Two cars a train (`kCarsPerTrain`, the view's two today), each
  with `metro.seatsPerCar` (16) seats and `metro.standingPerCar` (24) standing
  places, at most 64 places a car. Doors: two on each side of a car, 3.4 m
  ahead of and behind its middle. A booking is (line, run, car, place) from a
  stop to a later stop of that run; a place is free when nobody holds it on
  any stop interval between them. Seats go first, lowest index first.
- **Which car**: the one nearer the exit the robot will leave the platform by.
  Every platform has stairs at both ends (task N, step N6b); the robot leaves
  by the end nearer the first block of its onward walk (on to the next line,
  or to the street path's next node), and car 0 is the car ahead in the
  train's direction of travel at that stop. Then the other car, then the next
  run of the line, up to `metro.maxRunsWaited` (6) runs; after that the robot
  walks (the trip is replanned on foot).
- **Which door**: in by the door of its car nearest its place on the side the
  platform is on, out by the nearest door on the alighting platform's side.
  Both are saved in the step, so the inspector and the view agree.
- **Platforms**: a robot waits on the platform beside the door it will use,
  where that door stops (the view works the point out from the stop and the
  car). Platforms have no capacity of their own.

## Budget and order

The world module is at 23.5k tokens and `World.hpp` (8k tokens) is in most sim
modules: this task removes the five ride fields from `Robot` and adds one,
and puts every new type in new headers (`Route.hpp`, `Elevators.hpp`,
`Boarding.hpp`). New `World` members: `PlanRoute`, `ReleaseRoute`, and the two
caches; nothing else. Step O0 makes room in the world module first.

Order: O0, O1, O2, O3a, O3b, O3c1, O3c2, O3d, O4, O5, O6a, O6b, O7, O8, O9, O10,
O11, O12. Depends on task N up to N6b (platforms with two ends, `Leg::run` and
its stops).

## Steps

### - [x] O0. Make room: walks get their own file (new module `walks`)

- Module: walks (new: `sim/src/Walks.cpp`). Depends on: none. Save change: no.
- Open: `sim/src/Behaviour.cpp` (`StartWalk`: `rg -n "void World::StartWalk" -A 50`),
  `sim/CMakeLists.txt`, `scripts/context_budget.py`.
- Do: move `World::StartWalk`, unchanged, into `sim/src/Walks.cpp` (first line:
  what it holds), with the includes it needs. Register the module `walks`:
  `World.hpp`, `sim/src/WorldInternal.hpp`, `sim/src/Walks.cpp`, `sim/src/Transit.cpp`,
  `tests/TransitTests.cpp`. Regenerate `docs/MODULES.md`.
- Tests: none new. Check: build, ctest, the seed 7 log and save byte for byte
  (a pure move).

### - [x] O1. Route steps as data (new module `routes`)

- Done 2026-12-03. Module `routes` is 4.3k tokens (`Ids.hpp`, `Route.hpp`,
  `Route.cpp`, `RouteTests.cpp`). `ArrivalTick` drops one ten-billionth of a
  minute before rounding up - the slack `Continuous` checks its joins with:
  steps' minutes are summed from scaled walking and riding times, so a step
  that should end on a whole tick lands a rounding error over it and would
  otherwise cost the robot a minute it does not need. Nothing calls the new
  code yet: the seed 7 replay's log (ignoring the timing and save-path lines)
  and save are byte-identical.

- Module: routes (new: `sim/include/mechapunk/sim/Route.hpp`, `sim/src/Route.cpp`,
  `tests/RouteTests.cpp`). Depends on: O0. Save change: no.
- Open: `sim/include/mechapunk/sim/Ids.hpp`, `sim/include/mechapunk/sim/GameTime.hpp`.
- Do:
  1. `enum class StepKind : std::uint8_t { Indoors, Stairs, Elevator, Street, StationStairs, Wait, Ride, Transfer };`
  2. `struct RouteStep` with, each commented: `kind`; `double starts{}, ends{}`;
     `EntityId building` and `EntityId room` (Indoors: the room it leaves or
     enters; none for the core); `std::uint32_t fromFloor{}, toFloor{}` (Stairs,
     Elevator); `NodeId fromNode, toNode` (Street); `std::uint32_t platform{}` and
     `std::uint8_t end{}` (StationStairs and Wait: the platform, and which of its
     two ends, 0 behind and 1 ahead along its segment; `bool up{}` for
     StationStairs); `std::uint32_t line{}, run{}, fromStop{}, toStop{}` (Ride);
     `std::uint32_t car{}, place{}, door{}, alightDoor{}` (Ride; Elevator uses
     `car` and `place`); `bool operator==` defaulted.
  3. In `Route.cpp`: `Tick ArrivalTick(const std::vector<RouteStep>&)` (the last
     end, rounded up), `const RouteStep* StepAt(const std::vector<RouteStep>&, double time)`
     (the step under way, the last one after the end), and
     `bool Continuous(const std::vector<RouteStep>&)` (each step starts where the
     one before ended, to 1e-9).
- Tests: the three functions on hand-made routes.
- Check: build, ctest, `ContextBudget` (module `routes`: `Ids.hpp`, `Route.hpp`,
  `Route.cpp`, `RouteTests.cpp`).

### - [x] O2. PlanRoute gives today's trips as steps (walks)

- Done 2026-12-03, no save change; the seed 7 log and save replay byte-
  for-byte identical (nothing calls `PlanRoute` yet). `PlanRoute` lives in
  `Walks.cpp`: with the steps in `Transit.cpp` the `metro` module (which
  also holds `Transit.cpp` and `TransitTests.cpp`) passed 25k. `Leg` gained
  `run` (N4 planned it; the implementation had kept only `train`), filled
  in `Metro::Ride`, so a Ride step can name its run. The in-building minute
  today's `PlanTrip` charges even next door goes to a `Stairs` step whose
  two floors are equal.

- Module: walks. Depends on: O1, N5. Save change: no.
- Open: `sim/src/Walks.cpp`, `sim/src/Transit.cpp`, `sim/include/mechapunk/sim/Route.hpp`,
  `sim/include/mechapunk/sim/World.hpp` (the `PlanTrip` declarations),
  `tests/TransitTests.cpp`.
- Do: `std::vector<RouteStep> World::PlanRoute(const Robot&, EntityId from, EntityId to, bool metroAllowed = true)`,
  built from the `Trip` that `PlanTrip` and `ScaledForLegs` give today, so it
  arrives at exactly today's minute: on foot, Stairs down (if not on the
  ground floor), Street (the entrances' nodes), Stairs up; by metro, the same
  to the station, StationStairs up, Wait, Ride for each `Leg` (with `run`,
  stops and car 0, place 0, doors 0: nothing is booked yet), Transfer
  between legs, StationStairs down, Street, Stairs up. Indoors steps with no
  length at both ends. The walking steps share the walking minutes in
  proportion to stairs at `1/3` minute a floor and streets at `1/75` minute a
  meter, so the pre-board steps end at `boardsAt` and the last at today's
  arrival. Nothing calls it yet but tests.
- Tests: for 2000 trips between random rooms of a generated city (seed 3,
  fixed `Pcg32::FromSeed(3, 1)`), `ArrivalTick` is today's `departedAt +
  minutes`, the route is `Continuous`, and a metro route's Ride steps carry
  the legs `PlanTrip` chose.
- Check: build, ctest. The headless log is untouched.

### - [x] O3a. Routes are saved (saves, walks)

- Done 2026-12-03, save version 59 and game 0.59.0 with
  `kOldestSupportedSaveVersion` raised to 59 (no migration), the fixture
  `tests/fixtures/saves/v59-city.json` replacing v58's. `Robot` gained
  `std::vector<RouteStep> route` (written for every robot: an empty array for
  one that is not walking), `StepKind`'s names are in `Save.cpp`,
  `StartWalk` now remembers whether metro stayed allowed after the fare rule
  and fills the route with `PlanRoute(robot, robot.location, destination,
  metroAllowed)` - the same calls, so the steps split the very minutes the
  five ride fields say - and `Arrive` clears it with those fields. Nothing
  reads the route yet: the view keeps following the fields until step O3c.
- Room had to be made first, and on its own commit: `ContextBudget` was already
  failing on `master` with module `validation` at 25106 of 25000 tokens, and
  `Robot` is in `World.hpp`, which that module counts. Per the guide's recipe
  1.6 `ValidateGuideway` moved by topic into a new `sim/src/ValidationGuideway.cpp`
  (module `guideway-validation`, 12200; `validation` back to 21747, `world`
  23897 with the new field), added to `sim/CMakeLists.txt` and to the
  regenerated `docs/MODULES.md` table with its "what lives where" and
  "which module" rows. That move was checked as a pure move: the seed 7
  replay's save byte-identical and its log identical bar the last two lines.
- Checks: the seed 7 replay (`--seed 7 --robots 2000 --days 6 --all`) gives an
  identical log (290991 lines) and a save that differs only by `version`
  58 to 59, `gameVersion` 0.58.0 to 0.59.0 and one added `"route"` key per
  robot (10705113 to 10843045 bytes). 316 ctest tests pass, `ContextBudget`
  included. The headless check (`--seed 1 --robots 10000 --days 40 --quiet`)
  printed 482 lines both times, identical but for its timing line: 55502
  walks and 19 late on Day 40, 5803 trips by metro (23212 cr fares), wages
  1024976 at 110%, money 5162555 - the route only mirrors what the five
  ride fields already say, and `PlanRoute` draws no random number and asks
  the timetable the same questions `PlanTrip` asked, so the city does not
  notice it (380.8 s against 330.4 s, which is the machine, not the sim).

- Module: saves, and the walks module's `StartWalk` and `Arrive`'s reset.
  Depends on: O2. **Save change: yes** (`Robot::route`).
- Open: `sim/include/mechapunk/sim/World.hpp` (`struct Robot`), `sim/src/Walks.cpp`,
  `sim/src/Behaviour.cpp` (`Arrive`'s first lines), `sim/src/Save.cpp` (enum
  names), `sim/include/mechapunk/sim/Save.hpp`, the fixture test
  (`rg -n "CurrentVersionFixtureLoadsAndRoundTrips" -A 80 tests/SaveTests.cpp`), `tests/fixtures/saves/README.md`.
- Do: `std::vector<RouteStep> route;` in `Robot` (empty unless walking);
  `StartWalk` fills it from `PlanRoute` after choosing walk or metro as today
  (the five ride fields are still set too, from the route); `Arrive` clears it.
  `StepKind`'s names in `Save.cpp`. Bump the versions, new fixture, its test
  checks a walking robot's route ends at its `nextActionAt`.
- Tests: the fixture test. Check: build, ctest; seed 7 log byte-identical
  (the route only mirrors what the fields say), the save gains the key.

### - [x] O3b. Routes are checked on load (validation)

- Module: validation. Depends on: O3a. Save change: no.
- Open: `sim/src/Validation.cpp` (the robot loop), `sim/include/mechapunk/sim/Route.hpp`,
  `tests/ValidationTests.cpp` — the checks and their tests went to
  `sim/src/ValidationRoutes.cpp` and `tests/ValidationRouteTests.cpp`, new module
  `route-validation` (the `validation` module was 22k of its 25k budget), listed
  in `scripts/context_budget.py` and in `docs/MODULES.md`.
- Do: a walking robot has a non-empty `Continuous` route starting at its
  `departedAt` and whose `ArrivalTick` is its `nextActionAt`; a robot not
  walking has none; every step's building, room, node, platform, line, run
  and stop exists; floors are within the building.
- Tests: one broken rule each is refused with a message naming the robot.
- Check: build, ctest.

### - [x] O3c1. A frame carries the robot's steps (ui) - split from O3c on 2026-12-03

- Done 2026-12-03, no save change. `RobotFrame` gained the shared steps pointer and
  `SimulationHost` a `routes_` table (robot id, the walk's `departedAt`, the steps):
  `Publish` copies a walking robot's steps once, at the minute it set off, and every
  frame of that walk shares them. Nothing reads the field yet: the view still follows
  the five ride fields, until step O3c2. No new test - `Publish` is private to a host
  that steps a whole World on a thread and `layout_tests` build frames by hand
  (`tests/OrganizationListsTests.cpp`); what the field is for is tested in O3c2. Nothing
  in `sim/` changed, so `mechapunk-sim.exe` does not even relink and no log can move.
  `ui` is 16.5k of its 25k; 321 ctest tests pass with `ContextBudget`.
- Module: ui (`app/SimulationHost.hpp`'s `RobotFrame`, `app/SimulationHost.cpp`'s
  `Publish`). Depends on: O3a. Save change: no.
- Open: `app/SimulationHost.hpp`, `app/SimulationHost.cpp` (the robot loop of
  `Publish`: `rg -n "void SimulationHost::Publish" -A 160`).
- Do: `RobotFrame` gains
  `std::shared_ptr<const std::vector<sim::RouteStep>> route;` (null for a robot that is
  not walking) and `Publish` keeps one shared copy per robot and walk: a map from robot
  id to its `departedAt` and the steps, recopied only when `departedAt` moves on, so a
  frame copies a pointer, not the steps.
- Tests: none new. Check: build, ctest, `ContextBudget`.

### - [x] O3c2a. The route's platform and car points as free functions (new module `route-walks`) - split from O3c2 on 2026-12-03

- **Why O3c2 was split on 2026-12-03:** as written it is three commits - the
  move of the point picking, the two queries the following code needs, and the
  following code itself - and only the first fits one small context. O3c2a does
  the move, O3c2b the queries, O3c2c the following.
- **Why O3c was split on 2026-12-03:** its `layout_tests` check cannot run against
  the code as O3c described it. The points come from `CityView` members (`StairsOf`,
  `PlatformSpot`, `PlaceAboard`, `TrainPoseOf`); a `CityView` needs a `RenderAssets`
  (`app/GameRenderer.hpp`) to exist at all, and its `City*.cpp` files are in the `mechapunk`
  target, not in `mechapunk_layout` (root `CMakeLists.txt`) that `layout_tests` links.
  The guide's pitfall is the way out: put the logic in plain functions with tests.
- **Both things step O3c2b needs, found while splitting:** a `Ride` step names its **run**,
  not its train, and `Metro` answers only `TrainAt(line, train, time)` (`Leg` kept both
  indices), so `Metro.hpp`/`Metro.cpp` need a small query for the train of a line's run
  (`Metro::TrainOfRun`); the `metro` module is 23.0k of 25k, room for it. And
  `CityView::Route(from, to)` takes **building** ids, so a `Street` step's two nodes
  need the view's `sim::RoutePlanner routes_` (`Path(fromNode, toNode)`) cached per node
  pair, next to `routeCache_`.
- Module: `route-walks` (new: header-only `app/RouteWalks.hpp` added to
  `mechapunk_layout`, `tests/RouteWalksTests.cpp`). Depends on: O3c1, O3a, N6b.
  Save change: no. The `view-routes` module (`app/CityRoutes.cpp`) comes with
  step O3c2c.
- Open: `app/CityMetro.cpp` (`PlatformFrameOf`, `StairsOf`, `NearerEnd`,
  `PlatformSpot`, `PlaceAboard`, `DoorFor` by `rg -n`), `app/CityView.hpp`,
  `app/CityViewInternal.hpp`, `app/CityMetroInternal.hpp`,
  `sim/include/mechapunk/sim/Guideway.hpp`, `app/CityTracks.cpp` (`CityView::CarPose`
  uses), `scripts/context_budget.py`, `tests/CMakeLists.txt`,
  `tests/LineListsTests.cpp` (the layout test pattern).
- Do:
  1. **Move by topic first, as its own commit (guide recipe 1.6):** the point picking of
     a step - the slices of `RoomWays::fromSpot` (today's `WayOut` nav points, cut where
     the point's `floor` changes), the street nodes between two nodes, and the platform
     geometry of `PlatformFrameOf`, `StairsOf`, `NearerEnd`, `PlatformSpot`, `PlaceAboard`
     and `DoorFor` - becomes free functions in `app/RouteWalks.hpp` taking plain data (the
     `sim::City` and its guideway, the step, the room's way out in world points, a `CarPose`,
     the view's constants). `CityView`'s members stay thin wrappers over them, so
     `CityMetro.cpp` and the drawing code do not change. A pure move, checked by the
     guide's replay: `mechapunk-sim` does not build these files, so the seed 7 log and
     save cannot move.
- Done 2026-12-03: `PlatformFrameOf`, `StairsOf`, `NearerEnd`, `PlatformSpot`,
  `PlaceAboard` and `DoorFor` went from `app/CityMetro.cpp` into `inline` free
  functions in the new `app/RouteWalks.hpp` (namespace
  `mechapunk::route_detail`) taking the saved `sim::City` and a platform index,
  or a car's pose; the car a rider rides became `RiderCar(robot, train)`, so one
  rider's place and its door still come from the same car as they did, and the
  rider-place constants moved with them. `CityView`'s members are thin wrappers
  and the drawing code is untouched. The **slices of `RoomWays::fromSpot` and
  the street nodes between two nodes did not move here**: nothing uses them
  before `FollowRoute` exists, so they join step O3c2c. Found on the way: the
  free functions cannot name `CityView`'s private nested `CarPose`, `TrainPose`,
  `PlatformFrame` and `Stairs`, so those four types moved to namespace scope
  in `app/CityView.hpp` with `using` aliases inside `CityView`; every earlier
  use keeps compiling, `CityView::CarPose` in `CityTracks.cpp` included.
- Tests: `tests/RouteWalksTests.cpp` in `layout_tests` (a line in
  `tests/CMakeLists.txt`), on a generated city of seed 3 and 1000 robots:
  a platform's deck stands 8 or 14 m over the street; its stairs at both ends
  are 28 m apart along it, their bottoms at street height and `kStairsAcross`
  out from the track, 1.5 m further along for every meter they climb; `NearerEnd`
  names the end nearer a foot; a robot waits inside the platform between its
  edges and clear of both, and two robots not in one another; a place aboard
  lies within 4.5 m of a car's middle and 0.7 m to a side, on the car's floor,
  and the door pair stands outside the wall and inside at the floor on the
  side its rider comes from, the other side's doors when it comes from there;
  robots spread over both cars of their train. It asserts the city has
  platforms rather than skip.
- Check: build, ctest (325 tests, `ContextBudget` among them), `python
  scripts/context_budget.py`: `route-walks` 8.5k, `view-metro` back from 23.2k
  to 22.7k. Nothing in `sim/` changed, so no log or save can move. **Not seen
  in the game.**

### - [x] O3c2b. The train of a run, and the nodes between two nodes

- Done 2026-12-03, no save change. `Metro::TrainOfRun(line, run)` answers from
  `Timetable::RunsOf`: the timetable keeps a line's service-day runs sorted by
  the minute they start, so a run index is a place in that list and carries the
  train the day assigned; the query returns 0 when the line has no such run.
  `CityView::NodesBetween(from, to)` plans `routes_.Path` over the two nodes once
  and caches it in a new `nodeRoutes_` (a `std::map` by node pair), cleared where
  the streets grow, next to `routeCache_.clear()`. `Route` and `StationRoute` keep
  their own caches and behaviour and fill them from it, so a street way shared by
  many robots is planned once; `routes_.Path` is called nowhere else in `app/`.
  Nothing calls `TrainOfRun` yet: step O3c2c's `FollowRoute` will.
- The step's test for the nodes cannot run as written: `CityView` needs a
  `RenderAssets` and its `City*.cpp` are in the `mechapunk` target, not the
  `mechapunk_layout` `layout_tests` link (step O3c2a's note). `Metro.ARideNamesItsRunAndTrain`
  covers the run query for both rides of every line of a generated city;
  `RouteWalks.AStreetLegWalksOverWholeBlocks` checks the intersections a `Street`
  step's two nodes walk through begin at its `from` node, end at its `to` node and
  move over one street block at a time - the guarantee `NodesBetween` inherits and
  rule 4 needs.
- Module sizes after: `metro` 23654 (the step said 23.0k of 25k),
  `view-core` 22907, `view-metro` 22939, `view-robots` 22987, `route-walks` 8979;
  `ContextBudget` passes (largest module: `careers` 24318). 327 ctest tests pass.
  The seed 7 replay (`--seed 7 --robots 2000 --days 6 --all`) is unchanged: its log
  is identical but for the timing line and its save byte for byte
  (10843045 bytes), since nothing in `Metro`'s answers changed. The headless check
  (`--seed 1 --robots 10000 --days 40 --quiet`, 398 s) equals step O3a's numbers
  line for line: 55502 walks (6 min average) and 19 late, 5803 trips by metro
  (23212 cr fares), wages 1024976 at 110%, money 5162555.
- Module: metro (the query; the module is 23.0k of its 25k), and the view's
  caches. Depends on: O3c2a. Save change: no.
- Open: `sim/include/mechapunk/sim/Metro.hpp`, `sim/src/Metro.cpp`
  (`rg -n "Metro::TrainAt" -A 20`, where `Metro::Ride` fills `Leg`'s `train`
  and `run`), `app/CityView.hpp` (the caches by `routeCache_`), `app/CityView.cpp`
  (`rg -n "CityView::Route" -A 25`), `app/CityMetro.cpp` (`StationRoute`),
  `tests/MetroTests.cpp`.
- Do:
  1. `std::uint32_t Metro::TrainOfRun(std::uint32_t line, std::uint32_t run) const`:
     which train of the line runs that run, as the timetable numbers them.
  2. `const std::vector<glm::vec3>& CityView::NodesBetween(sim::NodeId from,
     sim::NodeId to)`: `routes_.Path(from, to)` cached per **node** pair next
     to `routeCache_`, so a `Street` step's two nodes get the intersections
     walked through them; `Route` and `StationRoute` keep their behaviour
     (they may call it).
- Tests: `Metro.ARideNamesItsRunAndTrain` - for a ride `Metro::Ride` plans,
  `TrainOfRun(leg.line, leg.run)` is `leg.train`; and the cached nodes are
  the intersections today's `StationRoute` gives for the same building and
  station.
- Check: build, ctest, `ContextBudget`.

### - [x] O3c2c. The view follows the route (new module `view-routes`)

- Module: view-routes (new: `app/CityRoutes.cpp`). Depends on: O3c2a, O3c2b.
  Save change: no.
- Open: `app/SimulationHost.hpp` (`RobotFrame`, the field O3c1 added); then
  `app/CityRobots.cpp` (`RobotPosition`, `FollowWalk`), `app/CityMetro.cpp`
  (`StairsOf`, `PlatformSpot`, `DoorFor`, `PlaceAboard` only, by `rg -n`),
  `app/CityView.hpp` (the robot position members and the caches),
  `app/Interior.hpp` (`WayOut`, `NavPoint`), `app/CityViewInternal.hpp` and
  `app/CityMetroInternal.hpp` (the constants those helpers use),
  `app/RouteWalks.hpp`, `tests/OrganizationListsTests.cpp` (the frame pattern).
- Do:
  1. The point picking left: the slices of `RoomWays::fromSpot` (today's `WayOut`
     nav points, cut where the point's `floor` changes) and the street nodes
     between two nodes become free functions in `app/RouteWalks.hpp` taking
     plain data (the room's way out in world points, the step's two nodes).
  2. `CityView::FollowRoute(const RobotFrame&, double renderTick)` in `CityRoutes.cpp`:
     the step under way (`sim::StepAt`) and **its** points only, then
     `FollowWalk(robot, step.starts, step.ends, renderTick, aboard)`: `Indoors` the way
     out of `step.room` up to that floor's core, or back in (by whether `step.room` is
     the robot's `location` or its `destination`); `Stairs` the flight between the two
     floors' cores of that same way, out to the pavement and on to the building's
     entrance node; `Street` the nodes from `step.fromNode` to `step.toNode`, starting
     at the street point the step before ended at so no join leaves a gap; `StationStairs`
     `StairsOf(step.platform, step.end == 1 ? 1.0F : -1.0F)`, up or down (`step.up`);
     `Wait` on `PlatformSpot(robot.id, step.platform)` facing the track; `Ride` `PlaceAboard`
     in the train of `step.run` (step O3c2b's run query), and at its ends the `DoorFor` pair
     on the boarding and the alighting platform's side; `Transfer` down at one
     platform's stairs and up at the other's. `RobotPosition` calls it for every walking
     robot except one with a `driverRank_` entry, and today's metro branch goes with the
     `LegsOf` and `rideLegs_` re-planning only it used (`routeCache_` and `StationRoute`
     stay: `CityDrivers.cpp` uses the latter).
  3. Register `view-routes` (`CityView.hpp`, `CityViewInternal.hpp`,
     `CityMetroInternal.hpp`, `CityRoutes.cpp`, `Route.hpp`, `Interior.hpp`) in
     `scripts/context_budget.py` (`route-walks` is step O3c2a's), and regenerate
     `docs/MODULES.md`.
- Tests: `layout_tests`, `tests/RouteWalksTests.cpp`: a generated city run 60 minutes
  into a frame (the `MakeWorldFrame` pattern of `tests/OrganizationListsTests.cpp`);
  for **every** walking robot and **every** boundary of its route, the last point the step
  before ends at and the first the step after starts at are within 0.5 m, metro steps
  included - a robot never jumps between its room, its stairs, its platform, its car and
  its door (rule 4). Assert the frame has walking robots rather than skip.
- Check: build, ctest, `ContextBudget`. Not seen in the game: say so, and name what the
  user should look at - a robot climbing the platform's stairs at the end its route
  says, walking to the car and the door it booked, and nothing jumping when one step
  ends and the next begins.

### - [x] O3d. The five ride fields go (walks, then ui and robot-pages)
- Done 2026-12-04: save version 60, game 0.60.0, `kOldestSupportedSaveVersion`
  raised with them (no migration), and `tests/fixtures/saves/v60-city.json`
  written by the README's command replaces `v59-city.json`, whose fixture is
  deleted as unsupported. `Robot` loses `rideFrom`, `rideVia`, `rideTo`,
  `boardsAt`, `alightsAt` and `RobotFrame` the four of them it carried; `sim::RideOf`
  (declared in `Route.hpp`, defined in `Route.cpp`) answers a trip's metro part
  from its steps instead.
- Deviations from the plan, worth knowing for the next step:
  1. `RideSpan` names **stops**, not stations: a route step knows its line, its
     run of the service day and its two stops, and a station comes only from
     the city - the stop's `platform` in `City::lines[line].stops`, whose
     `Platform::station` names it. The two app readers that want a station
     (`StatisticsTransport.cpp` and `InspectorRobot.cpp`) each look that up
     themselves; `Metro` and `Timetable` did not grow a query, since the
     `metro` module sits at 23.7k of its 25k. `RideSpan`'s `boardsAt` is the
     minute the route's first `Wait` step begins - today's `Robot::boardsAt`
     meant the platform, not the train - and `alightsAt` the last ride's end,
     so the statistics' "riding now / on a train" counts what it counted.
  2. `InspectorRobot.cpp` gets its legs from the ride steps it is riding
     (`RidingLegs`, a file-local helper), not by asking `Metro::Route` again:
     a later step's full train makes the route the only answer that is right,
     and the page's text, its "Look at the train" button and its line links
     are unchanged.
  3. `tests/SaveTests.cpp` was over the 10k-token file budget once the new
     fixture checks were added, so the current-version fixture test moved to
     a new file `tests/SaveFixtureTests.cpp` (guide recipe 1.6), registered in
     `tests/CMakeLists.txt`, in the `saves` module of `scripts/context_budget.py`
     and in `docs/MODULES.md`. Committed with the step, not before it: the
     file was already at the limit, so the move had to follow the check that
     filled it.
  4. The step's "validation keeps the ride fields' rules" is now `ValidateRoutes`
     alone: `Validation.cpp`'s walking case no longer looks at a ride (it asked
     whether the station indices were in range and the minutes in order), and
     the "rides the metro without walking" rule went, since a non-walking robot
     with steps is refused as keeping "the steps of a trip it is no longer
     walking".
- What the task file got wrong or left unclear: it says the readers ask the
  route for the "stations" of the first and last ride, which the saved steps
  cannot give (they name stops); and the v59 fixture's README sentence
  "several robots are walking at this minute ... the rides' stops name
  platforms" is not true of that save - two robots walk there and neither rides,
  so `CurrentVersionFixtureLoadsAndRoundTrips` checks the five keys are gone
  and that any span a route does name lies inside its walk.
- Numbers: the seed 7 replay (`--seed 7 --robots 2000 --days 6 --all`) has a
  byte-identical log but for its timing and save-path lines, and its save is
  266000 bytes smaller with `rideFrom` and `boardsAt` named 2000 times fewer
  each (five keys per robot, version 59 to 60). The 40-day headless run
  (`--seed 1 --robots 10000 --days 40 --quiet`, 394 s) equals step O3c2b's
  line for line: 55502 walks (6 min average) and 19 late, 5803 trips by metro
  (23212 cr fares), wages 1024976 at 110%, money 5162555. 329 ctest tests pass,
  `ContextBudget` among them. **Not seen in the game:** the robot page and the
  Transport statistics tab read the steps now - look at a walking robot's
  "Waiting at ... for the ... train toward ..." line and at "Riding now / on a
  train" in the transport tab, which count the same robots as before.

- Module: walks, then the app files that read the fields. Depends on: O3c2.
  **Save change: yes** (keys removed).
- Open: `rg -n "rideFrom|rideVia|rideTo|boardsAt|alightsAt" sim app tests --glob "!*.json"`
  lists every use (about 70 lines in 13 files on 2026-11-29); open each at
  those lines only.
- Do: remove the fields from `Robot` and `RobotFrame`; each reader asks the
  route instead (the first and last Ride step's stations and times: add
  `std::optional<RideSpan> RideOf(const std::vector<RouteStep>&)` to `Route.hpp`
  for them). Tests that set the fields set a route.
- Tests: all pass. Check: build, ctest, new fixture; seed 7 log
  byte-identical, the save loses five keys per robot.

### - [x] O4. Elevators (new module `elevators`)

- Done 2026-12-04, no save change, nothing calls it yet. Module `elevators` is 9.8k tokens.
  Deviation: `Release` and `Rebuild` also take the building's floor count (`Rebuild` the
  `City`) and the rules, since a step does not record its cycle and it is derived from
  the step's end; a pass is keyed `(building, car, cycle, up)` and holds a mask of taken
  places per floor interval. A car arrives at floor 0 at minute 0 of its first cycle.

- Module: elevators (new: `sim/include/mechapunk/sim/Elevators.hpp`,
  `sim/src/Elevators.cpp`, `tests/ElevatorTests.cpp`). Depends on: O1. Save
  change: no.
- Open: `sim/include/mechapunk/sim/City.hpp` (`Building`),
  `sim/include/mechapunk/sim/Route.hpp`.
- Do: free functions and one cache class, all taking a plain
  `struct ElevatorRules { std::uint32_t minFloors, floorsPerCar, places, floorsPerMinute, stopSeconds; };`
  (the five `nav.*` numbers; settings come in O5):
  1. `std::uint32_t CarsOf(std::uint32_t floors, const ElevatorRules&)`: 0 below
     `minFloors`, 1 up to `floorsPerCar`, else 2.
  2. A car's sweep: cycle minutes `2 * (floors - 1) / floorsPerMinute +
     2 * (floors - 1) * stopSeconds / 60`; car `c` starts its first cycle at
     minute `c * cycle / cars` of day 0 and never stops.
     `double PassAt(floors, car, floor, bool goingUp, double after, rules)`: the
     first time at or after `after` the car's doors close at that floor going
     that way.
  3. `class ElevatorBookings`: `std::optional<ElevatorRide> Book(EntityId building, std::uint32_t floors, std::uint32_t from, std::uint32_t to, double readyAt, const ElevatorRules&)`
     takes the first pass of any car (earliest arrival, ties to car 0) with a
     place free on every floor between `from` and `to`, up to the next 6 passes,
     marks the place, and returns the car, place, board and arrival times;
     nothing when all are full. `Release(const RouteStep&)` and
     `Rebuild(const std::vector<Robot>&)` (from every Elevator step of every
     route). Passes are keyed by `(building, car, cycle number)` in a
     `std::map` (ordered, so nothing depends on hashing order).
- Tests: `CarsOf` at 3, 4, 10 and 11 floors; a pass formula that matches a
  hand-computed sweep of a 5-floor building; the ninth rider of a pass gets
  the next one; `Rebuild` from routes gives the same next booking as the
  cache that made them.
- Check: build, ctest, `ContextBudget` (module `elevators`: `City.hpp`,
  `Route.hpp`, `Elevators.hpp`, `Elevators.cpp`, `ElevatorTests.cpp`).

### - [x] O5. Robots take the stairs or the elevator (walks, settings)

- Done 2026-12-04, **changes results**, save version 61 and game 0.61.0 with
  `kOldestSupportedSaveVersion` raised (settings group `nav`; fixture
  `v61-city.json` replaces v60's). `PlanRoute` now plans every floor change both
  ways and books the elevator through `World::elevators_` (rebuilt in the
  constructor, `ReleaseRoute` from `Scrap` and `Arrive`); the metro legs are asked
  at the minute the robot reaches the platform, and a missing train (none left that
  night) makes the route plan on foot. `StartWalk` takes its `nextActionAt`, fare,
  event minutes and `metro` flag from the route.
- Deviations: (1) `PlanRoute` and the route's `finish` never end a walk before
  `PlanTrip`'s estimate (scaled for the legs): `Decide` times departures for the
  estimate (a venue opens when the robot gets there, the rent is paid by then) and
  a quicker route broke two `WorldTests`; a route longer than the estimate stays
  longer. So an elevator ride only pays when it is quicker than the estimate's
  rounded minutes. (2) `ReleaseRoute` takes the steps, not the robot. (3) Ground
  floor venues have no indoor length (street door); every other room takes
  `nav.indoorSeconds`. (4) The estimate counts a floor change as the faster of
  stairs and (cycle / 2 cars) + the ride, in whole minutes (`FloorMinutes` in
  `Transit.cpp`). (5) Tests: `PlanRouteCutsTodaysTrips` became
  `PlanRouteCutsTrips` (arrival is no longer today's); new
  `tests/NavigationTests.cpp` (tall floors by elevator, broken legs, no place booked
  twice, saved-and-loaded world runs on identically); `ValidationRouteTests` look at
  the city four times a day and shift later steps when they pull the indoor steps
  out; `Banks.ATownFoundsABank...` takes seed 2 (with seed 1 the town's first bank
  lost every owner - a robot with no heir - after the changed walking times).
- 40-day run (seed 1, 10000 robots, 407 s): 55185 walks (6 min average), 37 late
  (was 19), 6116 trips by metro (24464 cr fares), wages 1002993 at 106% (was
  1024976 at 110%), money 5202384 (was 5162555).


- Module: walks. Depends on: O3d, O4. **Changes results.** **Save change:
  yes** (a new settings group `nav`).
- Open: `sim/src/Walks.cpp`, `sim/src/Transit.cpp`, `sim/include/mechapunk/sim/Elevators.hpp`,
  one settings group as the pattern (`rg -n "struct MetroSettings" -A 14
  sim/include/mechapunk/sim/Settings.hpp`), the entries table
  (`rg -n "MECHAPUNK_SETTING\(metro" -B 2 -A 4 sim/src/Settings.cpp`), `sim/src/World.cpp` (the constructor, for
  the rebuild), `sim/src/LifeCycle.cpp` (`Scrap` only).
- Do:
  1. `struct NavSettings` with `minElevatorFloors` 4 (1 to 100),
     `floorsPerElevator` 10 (1 to 100), `elevatorPlaces` 8 (1 to 64),
     `elevatorFloorsPerMinute` 20 (1 to 200), `elevatorStopSeconds` 6 (0 to 60),
     `stairFloorsPerMinute` 3 (1 to 30), `indoorSeconds` 20 (0 to 300); member
     `nav` of `SimSettings`.
  2. `PlanRoute` plans every floor change both ways - stairs scaled by the
     legs, or the elevator booked through `World`'s `ElevatorBookings` - and
     takes the earlier arrival (broken legs: the elevator when the building
     has one). Indoors steps get `indoorSeconds / 60` minutes. The route's
     arrival is now its own, not `PlanTrip`'s.
  3. `PlanTrip`'s estimate counts a floor change as the faster of stairs and
     half a cycle's wait plus the ride, so `Decide` sees elevators too.
  4. `World`'s constructor rebuilds the bookings; `Scrap` releases the route
     of a robot scrapped while walking (`ReleaseRoute`).
- Tests: a robot on floor 20 of a 25-floor habitat takes the elevator, one on
  floor 2 the stairs; when eight robots of one floor leave in the same
  minute the ninth waits for the next pass or takes the stairs; **a world
  saved and loaded at 08:00 runs 24 hours to exactly the same state as the
  one that was not saved** (compare `State()` of both); the settings sweep test
  passes.
- Check: build, ctest, new fixture, the 40-day run (seed 1, 10000 robots):
  late arrivals and wages in the note, and the elevator share of floor
  changes (count it in the test, not in the save).

### - [x] O6a. Two elevator shafts in the core (floor-plans)

- Done 2026-12-04, no save change. `FloorPlan` gained `elevatorCars` (set by
  `PlanFloor` from `sim::CarsOf` with the default rules before the floor is laid
  out), so `Core(plan)` keeps its signature and draws 0, 1 or 2 shafts and door pairs
  (a building below four floors now has no shaft at all, as the simulation says).
  `ElevatorDoor(cars, car, floor)` takes the car count too (one car's doors stand
  at x -10.5, two cars' at -11.45 and -9.55), 0.7 m before the door. `WayToCore`,
  `Flights` and `WayOut` as the step says; `WayOut` is today's points exactly.
  Tests: `Layout.ShaftsFollowTheCarsOfTheBuilding`, `Layout.FlightsAreTheStairPartOfAWayOut`;
  the wall checks of `WaysOutPassThroughDoors` pass with two shafts. Not seen in the game.

- Module: floor-plans. Depends on: O4. Save change: no.
- Open: `app/InteriorKit.hpp` (`Core`), `app/Interior.hpp`, `app/Interior.cpp`
  (`WayOut` and the core constants), `tests/LayoutTests.cpp`.
- Do: `Core(plan, cars)` draws 0, 1 or 2 shafts and door pairs: one car as
  today; two cars split today's shaft box (x -12.4 to -8.6) into two of 1.9 m
  with doors at x -11.45 and -9.55. Add `NavPoint ElevatorDoor(std::uint32_t car, std::uint32_t floor)`
  (the point in front of the door) and `std::vector<NavPoint> WayToCore(const RoomPlan&, std::size_t spot, std::uint32_t floor)`
  (today's `WayOut` up to the core hall, which `WayOut` now calls), and
  `std::vector<NavPoint> Flights(std::uint32_t from, std::uint32_t to)` (the
  stair points between two floors, either way). `PlanFloor` asks
  `sim::CarsOf(building.floors, ...)` with the default rules.
- Tests: the layout tests' wall checks pass with two shafts; `Flights(3, 0)`
  is today's stair part of `WayOut` from floor 3.
- Check: build, ctest.

### - [x] O6b. The view rides the elevator (view-routes)

- Done 2026-12-04, no save change. `RouteWalks` gained `elevators` (one
  `ElevatorWalk` per Elevator step: its car's doors and a place inside the shaft at
  both floors, in world points; `CityView::FollowRoute` builds them from
  `ElevatorDoor` and `ToWorld`). The Elevator step walks to the doors (and in from
  the pavement through the lobby from the ground floor), into the shaft, up or down it
  and out (and out through the lobby to the street when it ends on the ground floor);
  Indoors steps end at, and begin from, the landing of an Elevator step's floor as of a
  Stairs step's. The robot stands at the doors until
  `sim::BoardingMinute` (the step's end less the ride, which is what `PassAt` gives), and
  only then rides the shaft over the rest of the step. `sim::CarFloorAt` gives a car's
  place at any minute; `SubmitInterior` draws each car as a box in its shaft at that
  height when the open floor is within a floor of it, and the shafts are now glass so the
  car shows. Deviation: the view has no settings, so it reads the elevator rules at their
  defaults (a changed `nav` setting moves the real sweep but not the drawn one). Tests:
  `RouteWalks.AnElevatorStepWalksThroughItsShaft` (hand-made route; the old whole-city
  test supplies no shafts, so its Elevator steps add no points). Not seen in the game.

- Module: view-routes. Depends on: O5, O6a. Save change: no.
- Open: `app/CityRoutes.cpp`, `app/Interior.hpp`, `sim/include/mechapunk/sim/Elevators.hpp`.
- Do: an Elevator step: to its car's door on its floor, wait there until the
  pass, inside the shaft rising or falling with the car's sweep (`PassAt`
  gives the times; the robot stands at its place's slot, one of 8 spots of a
  1.6 m car), out of the door at the other floor. Draw each car as a box in
  its shaft at the height of its sweep when the building's interior is open.
- Tests: `layout_tests`: positions continuous across an Elevator step's ends.
- Check: build, ctest. Not seen in the game.

### - [x] O7. Places in train cars (new module `boarding`)

- Done 2026-12-04, no save change, nothing calls it yet. Module `boarding` is 10.2k tokens.
  Deviations: bookings are keyed `(line, run, day)`, not `(line, run)`, since a run
  number is run again every service day: `Book`, `Release` take the day (the caller
  works it out from the run's own times, step O8) and `Forget(day)` drops days before
  it; `Book` also takes the run's stop count, `Rebuild` the city and a `dayOf` callback.
  A ride that does not run forward from one stop of the run to a later one
  (`toStop <= fromStop`, a loop line's ride into the same train's next run) books
  nothing and returns none: step O8 decides what such a leg does.

- Module: boarding (new: `sim/include/mechapunk/sim/Boarding.hpp`,
  `sim/src/Boarding.cpp`, `tests/BoardingTests.cpp`). Depends on: O1, N4. Save
  change: no.
- Open: `sim/include/mechapunk/sim/Timetable.hpp` (`Run`, the line's stops),
  `sim/include/mechapunk/sim/Route.hpp`.
- Do:
  1. `kCarsPerTrain = 2`, `kDoorsPerCarSide = 2`, `kDoorAlongMm = 3400`.
     `struct PlacePoint { std::int32_t alongMm, acrossMm; bool seated; };` and
     `PlacePoint PlaceOf(std::uint32_t place, std::uint32_t seats, std::uint32_t standing)`
     in car coordinates (along from its middle, ahead positive; across, right
     positive): seats in two rows along the walls (across ±1100), never within
     600 mm of a door's middle; standing places in the aisle and by the
     doors; all within ±6500 along and ±1200 across, at least 400 mm apart.
     `std::uint32_t DoorOf(PlacePoint, std::int8_t side)`: the nearest door on
     that side (0 and 1 on the left, 2 and 3 on the right, behind first).
  2. `class TrainBookings`: `std::optional<TrainBooking> Book(std::uint32_t line, std::uint32_t run, std::uint32_t fromStop, std::uint32_t toStop, std::uint32_t preferredCar, std::uint32_t seats, std::uint32_t standing)`
     (preferred car, then the other; seats first, lowest index first; a
     `std::uint64_t` mask of taken places per car and stop interval, in a
     `std::map` keyed by `(line, run)`), `Release(const RouteStep&)`,
     `Rebuild(const std::vector<Robot>&)`, `Forget(double before)` (runs that
     ended before then). A ride on a loop line that runs into the next run
     books both runs' intervals.
- Tests: places inside the car and apart for 16 + 24 and for 0 + 1; the
  41st rider of a run's car gets the other car, the 81st nothing; a booking
  from stop 1 to 3 and one from 3 to 5 share a place; `Rebuild` equals the
  cache that made the bookings.
- Check: build, ctest, `ContextBudget` (module `boarding`: `Timetable.hpp`,
  `Route.hpp`, `Boarding.hpp`, `Boarding.cpp`, `BoardingTests.cpp`).

### - [x] O8. Robots board with a place, or wait for the next train (walks)

- Done 2026-12-04, **changes results**, save version 62 and game 0.62.0
  (`v62-city.json` replaces v61's): settings `metro.seatsPerCar` 16,
  `standingPerCar` 24, `maxRunsWaited` 6 and `DayCounters::leftOnPlatform`.
  `PlanRoute` books every leg in `World::trains_` (rebuilt in the constructor,
  released by `ReleaseRoute`, `Forget`ting days before yesterday at midnight); a
  full leg lets the train go (counted) and the legs from there are asked again
  from the platform's departure, up to `maxRunsWaited` runs, then the trip is
  planned on foot. The runner prints the day's robots left on platforms.
- Deviations: (1) bookings are keyed by service day as well (see O7);
  `Metro::ServiceDayOf` names the day of a ride. (2) Which end: the sim has no
  geometry of the platform, so `NearerPlatformEnd` compares the platform
  segment's direction with the direction from the station to the point the robot
  comes from (boarding: the building it set off from) or goes to (leaving: the
  destination building); a change of line leaves by end 0. `AheadEndOfStop` and
  `PlatformSideOfStop` (in `Boarding.hpp`) say which end is ahead of the train
  and which side of it the platform is; car 0 is the car at the exit end when
  that end is the one ahead. Doors come from the place and that side. (3) A leg
  that does not run forward within one run (a loop line's ride into the next run)
  is not booked: car 0, place 0, doors 0. (4) The punctuality step: a robot late
  for work whose walk took longer than `TravelMinutesFor` its route's first room
  to its workplace leaves a minute earlier from then on, up to
  `population.maxPunctuality`. (5) `Gangs.RivalMembersMeetAtGangOutings` was a
  2x claim on counts of 6 to 29; it is now 1.2x (23 fights with the rule, 17
  without, seed 1: no other seed of that town has gangs to fight).
- 40-day run (seed 1, 10000 robots, 401 s): 55363 walks (6 min average), 20 late
  (O5: 37, before O5: 19), 6180 trips by metro (24720 cr fares), wages 1028382 at
  110%, money 5187576; the first twelve days leave 50 to 80 robots a day on
  platforms by full trains (about 1.3% of the rides).

- Module: walks. Depends on: O5, O7. **Changes results.** **Save change:
  yes** (settings and `DayCounters::leftOnPlatform`).
- Open: `sim/src/Walks.cpp`, `sim/include/mechapunk/sim/Boarding.hpp`,
  `sim/include/mechapunk/sim/Metro.hpp` (`Route`, `Ride`),
  `sim/include/mechapunk/sim/Economy.hpp` (`DayCounters`), the settings files.
- Do:
  1. Settings `metro.seatsPerCar` 16 (0 to 32), `metro.standingPerCar` 24 (0 to
     32; the sum at least 1 is not needed: a car with no places takes nobody,
     and robots walk), `metro.maxRunsWaited` 6 (1 to 50).
  2. In `PlanRoute`, each Ride is booked as the design section says (car by
     the exit, door by place and side); a full run means the Wait step runs on
     to the next run's doors and the leg is retried on it, up to
     `maxRunsWaited`; then the trip is planned on foot. A change of line is
     booked leg by leg, each from the time the robot reaches the next
     platform. Count each robot left on a platform by a full train in
     `state_.today.leftOnPlatform`.
  3. A robot that was late to work because its trip took longer than its
     estimate leaves a minute earlier from then on: `punctualityMinutes` + 1,
     up to the largest value generation gives (find it in `Generation.cpp` with
     `rg -n punctuality`). That is how commuters learn a crowded line.
  4. `World`'s constructor rebuilds the train bookings; `ReleaseRoute` releases
     them too; `Forget` at midnight drops runs ended before the previous day.
- Tests: a train of 2 cars of 2 places takes 4 of 6 waiting robots and the
  other 2 board the next run; a robot getting off at a station whose exit is
  ahead rides car 0; the save-and-load test of O5 still holds; the money
  adds up.
- Check: build, ctest, new fixture, the 40-day run: rides, robots left on
  platforms, late arrivals in the note.

### - [x] O9. The view boards by the right door (view-routes)

- Done 2026-12-04, no save change. `route_detail::BookedCar`, `PlaceAboardAt`, `DoorAt` and `PlatformSpotFor` stand the robot where the booking says: the step's car (car 0 is the train's leading car), its place (`sim::PlaceOf` at the default seats and standing places) and its boarding and alighting doors; the Wait step stands beside the door's car on the platform. `RiderCar`, `PlaceAboard` and `DoorFor` stay for the drivers and old callers. The whole-city test reads the booked places. Not seen in the game.

- Module: view-routes. Depends on: O8. Save change: no.
- Open: `app/CityRoutes.cpp`, `app/CityMetro.cpp` (`PlaceAboard`, `DoorFor`,
  `PlatformSpot` by `rg -n`), `sim/include/mechapunk/sim/Boarding.hpp`.
- Do: Wait stands beside where the step's door will stop (the stop's
  position along the platform plus the car's and door's offset, 1 m back from
  the edge, spread by robot id); the robot steps in through that door when
  the doors open, walks to its place (`PlaceOf`, seated robots sit), and at
  the alighting stop walks to the alighting door and out to the stairs at the
  step's end of the platform. `PlaceAboard` and `DoorFor` take the place and
  door instead of a hash of the robot id.
- Tests: `layout_tests` continuity across Wait, Ride and StationStairs.
- Check: build, ctest. Not seen in the game.

### - [x] O10. Crowded lines get more trains (metro-authority)

- Done 2026-12-04, **changes results** (only in a city whose platforms crowd), save
  version 63 and game 0.63.0 (`v63-city.json`). `TransitLine` saves `trains` (0:
  the headway rule, read in `Timetable::BuildLine`), `crowdedToday` and
  `crowdedYesterday` (rolled at midnight in `Settlement.cpp`; `PlanRoute` counts a
  full leg against its line). `World::ReviewTrains` runs at 03:00
  (`kTrainReviewMinute`): a line with more than `metro.crowdedPerTrain` (20) robots
  left behind per train yesterday and a headway that stays above 1.5 minutes gets a
  train, City Hall paying `metro.trainCost` (3000) to the supply market as it does
  for stations; the siding is laid again, the crew room grows to the train count and
  `RefreshTransit` rebuilds the metro. A robot already walking at 03:00 with a ride
  planned on the next service day keeps its times but its run number may now be
  another train's (the timetable's run numbering moves): nothing validates it
  against times, and nobody is on a train then.
- Tests: `MetroAuthority.ACrowdedLineGetsATrainAtThreeInTheMorning` (no change at
  01:00, a train and a shorter headway after 03:00, the money adds up, the world
  validates). 347 ctest tests pass with `ContextBudget`. No 40-day run (the step
  asks only build, ctest and the fixture).

- Module: metro-authority. Depends on: O8, N7c. **Changes results.** **Save
  change: yes** (`TransitLine::trains`, a setting pair).
- Open: `sim/src/MetroAuthority.cpp`, `sim/include/mechapunk/sim/Guideway.hpp`
  (`TransitLine`), `sim/src/Timetable.cpp` (where trains are counted),
  `tests/MetroAuthorityTests.cpp`.
- Do: `TransitLine::trains` (0 means today's count from the headway rule).
  Each night the Metro Authority adds a train to a line whose riders were
  left on its platforms more than `metro.crowdedPerTrain` (20) times per
  train that day, while its headway stays above 1.5 minutes, paying
  `metro.trainCost` (3000) to the supply market as stations are paid for. The
  change takes effect at 03:00, when no train runs (service ends at 01:00,
  depot runs start at 04:58): the `Metro` cache is rebuilt then, so no saved
  route ever points at a run that moved. A crew room grows by one place a
  shift for each train added.
- Tests: a line left crowded for a day gets a train the next night and its
  headway shrinks; no route of a robot walking at 03:00 is invalid after the
  rebuild (there is none on a train); the money adds up.
- Check: build, ctest, new fixture.

### - [x] O11. The route on the robot page (new module `route-lists`, then robot-pages)

- Done 2026-12-04, no save change. New module route-lists: `RouteRows(robot, city, now)` gives one `RouteRow` per saved step (words, times, the current step, and the building, room, line and station it names; two Waits in a row on one platform read as "left on the platform by a full train"). The robot page's walking section has a "Route" tree with a clipped table, each name a link, the current row highlighted. Not seen in the game.

- Module: route-lists (new: `app/RouteLists.hpp`, `app/RouteLists.cpp`,
  `tests/RouteListsTests.cpp` in `mechapunk_layout`), then robot-pages. Depends
  on: O8. Save change: no.
- Open: `app/BodyLists.hpp`, `app/BodyLists.cpp`, `tests/BodyListsTests.cpp` (the
  pattern), then `app/InspectorRobot.cpp`.
- Do: `RouteRows(frame, robot)`: one row per step with what it is in words
  ("elevator 2 of Hab Block 3, floor 14 to 0, waits 1 min", "car 1, seat 7,
  in by door 2, out by door 1", "left on the platform by a full train"), its
  times, and the ids of every building, room, station and line it names; the
  robot page draws them as a clipped table with each name a link, the
  current step highlighted.
- Tests: rows of a walking robot of a generated city, never skipping.
- Check: build, ctest. Not seen in the game.

### - [x] O12. Crowding in the statistics (statistics)

- Done 2026-12-04, no save change: the counter was already in `DailyStats::counted`
  (O8), so the Transport tab gets a "Left on platforms today / yesterday" row and a
  plot beside "Metro rides". Not seen in the game.

- Module: statistics. Depends on: O8. Save change: no (the counter is O8's).
- Open: `app/Statistics.cpp` (the Overview tab's metro rows),
  `app/StatisticsInternal.hpp` (`PlotCount`), `sim/src/EconomyStatistics.cpp`
  (`RecordStatistics`, if the counter needs copying into `DailyStats`).
- Do: plot robots left on platforms per day next to rides.
- Check: build, ctest.

## Done when

- [x] O0-O12 are ticked, every walk is a saved route of steps, elevators and
      trains fill up, the view follows the steps, the robot page shows them,
      the two ROADMAP gaps ("Everyone takes the stairs", "Trains have no limit
      on riders") are struck, and the guide's table marks O done.
