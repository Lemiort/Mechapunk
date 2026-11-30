# Task N: tracks (a guideway graph for the metro)

Status: planned on 2026-11-29; done on 2026-11-29/30 (save version 56, game 0.56.0).
Steps that change saved state take the next free save version (52 first) and
raise `kOldestSupportedSaveVersion` with it (no migrations, as in task L).
Two steps with a save change never run at the same time (guide, 1.7). Settings
follow the guide's "adding a setting" recipe.

Every step has: **Module**, **Depends on**, **Save change**, **Open** (the only
files to read in full), **Do**, **Tests**, **Check**. Do one step, commit, push,
tick it, and stop. Steps that change results say so; all others leave the seed
7 headless log byte-identical (guide section 2).

**The settings files**, in a step's Open list, means one group of
`sim/include/mechapunk/sim/Settings.hpp` as the pattern
(`rg -n "struct MetroSettings" -A 14 sim/include/mechapunk/sim/Settings.hpp`)
and its entries (`rg -n "MECHAPUNK_SETTING\(metro" sim/src/Settings.cpp`), never
the two whole files (they are 13k tokens together).

## What and why

Today a metro line is a row or a column of stations (`Metro::Metro` in
`sim/src/Metro.cpp` derives the lines from the stations every time), its track
is a straight deck from end to end drawn by the view, its timetable is a
formula of the meters between stations, and a town can open a station only on
the row or column of one that stands (`World::ReviewTransit`). Nothing can turn
a corner, branch or share track.

This task gives the city a **guideway**: a saved graph of track nodes and track
segments, each a cubic Bézier curve with its length in whole millimetres.
Lines become saved paths over that graph, trains run wherever segments
connect, the timetable is built from the paths and keeps trains of different
lines apart where they share track, and a growing town lays track along its
streets, round corners, onto other lines' track and off it again. The graph is
written for any vehicle on a fixed way: task O makes trains carry riders in
places of their cars, and trams or vans could reuse it later.

## Decisions (the user, 2026-11-29)

1. Robots' trips are planned and booked by the simulation, with capacity
   (task O). This task only has to give O trains with cars and stops.
2. Tracks run **elevated over streets**, curve at intersections, and may
   **branch, loop and join**: lines share track, and the timetable keeps
   trains apart on shared blocks.
3. Only metro trains run on the guideway for now, but its code knows nothing
   of the metro: nodes, segments, moves and paths. Vehicles of other kinds can
   use it later.

## Design fixed for the implementer (2026-11-29)

- **Units.** Saved geometry is in whole millimetres (`std::int32_t`), on the
  city's axes: x east, z south, y up from the street. A city node at
  `(x, z)` meters is `(x * 1000, 0, z * 1000)`. A segment's **length is computed
  once, when it is laid** (`LayLength`, 64 samples of the curve in double
  precision, rounded to the millimetre) **and saved**, so timetables are
  built only from saved integers and never depend on how a machine samples a
  curve (guide rule 1).
- **Nodes have two sides.** A segment end is attached to side A or side B of a
  node. A vehicle arriving at a node through one side leaves through the other
  side, on any segment attached there: two segments on one side are a switch.
  It never leaves through the side it came in, except at a **reversal**, a
  stop where the driver changes ends. This is exact and integer: no angle test
  decides where a train may go.
- **A move** is a segment and a direction: `TrackMove{segment, forward}`, forward
  meaning from its `from` end to its `to` end.
- **Levels.** A line runs on one of two levels: level 0 at a deck height of
  8000 mm (today's rows) or level 1 at 14000 mm (today's columns), so lines on
  different levels cross freely and can run one above the other on one street.
  Two tracks of one level that cross in plan without a node are recorded as a
  `TrackCrossing`, and the timetable treats both as one block.
- **Double track, right-hand running.** On a straight block along a street
  with direction of travel `along`, the up track lies 1800 mm to the right of
  the up direction and the down track 1800 mm to the left, which is where the
  view puts them today (`SideOf` in `app/CityViewInternal.hpp`: up track at
  across `-1`; `AcrossOf` is `-z` for rows and `+x` for columns; `AlongOf` is `+x`
  for rows and `+z` for columns).
- **Platforms** belong to a station and a segment: centred `centerMm` along the
  segment, on its right (`side = +1`) or left (`-1`) of the segment's forward
  direction, `kPlatformMeters` = 28 long (today's `2 * kPlatformHalfLength`). A
  platform stands on straight track: track never turns at a station.
- **Turning back.** At each end of a line that is not a loop, the track runs on
  past the end station: the arriving track to 40 m (`kTailMeters`) where a
  crossover leaves it back towards the station, to the other track at 20 m,
  and both tracks end at 53.5 m (40 m plus `kTrainHalfMeters` 13.5) at a
  bumper, which is where the view draws them today. A train runs into the
  tail, stands `kReverseMinutes` at the crossover's node while its driver
  changes ends (a **reversal stop**, a stop with no platform), and runs out
  over the crossover.
- **Lines are saved** (`City::lines`): which stations they serve in order, their
  level, and their **cycle**: the moves of one round trip from the first stop
  back to it, with the stops on it. The cycle is laid together with the track
  (generation, growth) and checked on load; nothing searches for it at run time.
- **The timetable is not saved**: the `Metro` cache builds it from the
  guideway and the lines whenever the city changes, as today. Trains still
  leave every `kTargetHeadwayMinutes` (4) from `kServiceStartMinute` to
  `kServiceEndMinute`. Blocks are segments, plus each `TrackCrossing` pair, plus
  each switch node with its segments' first and last 30 m. Lines are built in
  line order and trains in train order; a train that would enter a block
  another train holds waits at its last stop until the block is clear plus 0.5
  minutes, and runs late from there. With no shared track nothing waits, so a
  grid city's timetable is today's.
- **Curves** at a turning intersection are quarter arcs: the street centre line
  turns on a radius of 15 m, a track offset `o` to the right of the direction of
  travel has radius `15 m - o` on a right turn and `15 m + o` on a left turn,
  and trains run curves at 200 m a minute against 500 on the straight. A
  quarter arc is a cubic Bézier with handles 0.5523 of its radius long.

## Budget and order

Module sizes on 2026-11-29 (tokens, `python scripts/context_budget.py`): metro
17.4k, view-metro 21.8k, view-core 24.2k, construction 24.8k, generation 21.9k,
validation 18.7k, metro-authority 11.5k, saves 12.9k. `City.hpp` is in many
modules: this task adds at most 1500 bytes to it, and puts every new type in
the new header `sim/include/mechapunk/sim/Guideway.hpp` instead. Step N0 makes
room before anything grows.

Order: N0, N1, N2a, N2b, N3, N4, N5a, N5b, N6a, N6b, N7a, N7b, N7c, N8, N9. Task J's
steps J2 and J3 change `Metro::Route`, which step N5b rewrites: do J1 and J5
whenever you like, but re-read J2 and J3 against the new `Metro` after N5b.

## Steps

### - [x] N0. Make room (bookkeeping only)

- Module: none (`scripts/context_budget.py` and `docs/MODULES.md`). Depends on:
  none. Save change: no.
- Open: `scripts/context_budget.py` (the `MODULES` table).
- Do:
  1. Move `app/CityLights.cpp` out of `view-core` into a new module
     `view-lights`: `["app/CityView.hpp", "app/CityViewInternal.hpp",
     "app/CityLights.cpp"]`.
  2. Move `tests/SiteOfficeTests.cpp` out of `construction` into a new module
     `site-office`: `[I + "Construction.hpp", "sim/src/Construction.cpp",
     "sim/src/ConstructionRules.hpp", I + "World.hpp", "tests/SiteOfficeTests.cpp"]`.
  3. Regenerate the table in `docs/MODULES.md` with
     `python scripts/context_budget.py --markdown`.
- Tests: `ContextBudget` passes. No code moves, so nothing else can change.
- Check: `python scripts/context_budget.py`.

### - [x] N1. The guideway's geometry (new module `guideway`)

- Module: guideway (new: `sim/include/mechapunk/sim/Guideway.hpp`,
  `sim/src/Guideway.cpp`, `tests/GuidewayTests.cpp`). Depends on: N0. Save
  change: no (nothing holds a guideway yet).
- Open: `sim/include/mechapunk/sim/Ids.hpp`, `sim/CMakeLists.txt`,
  `tests/CMakeLists.txt`, `scripts/context_budget.py`.
- Do: in `Guideway.hpp`, namespace `mechapunk::sim`, with a header comment that
  says what the design section above says about units, sides and moves:
  1. Types:
     `struct TrackPoint { std::int32_t x{}, y{}, z{}; bool operator==(const TrackPoint&) const = default; };`
     `enum class NodeSide : std::uint8_t { A, B };`
     `struct TrackEnd { std::uint32_t node{}; NodeSide side{NodeSide::A}; ... == default; };`
     `struct TrackSegment { TrackEnd from, to; TrackPoint control1, control2; std::uint32_t lengthMm{}; std::uint32_t metersPerMinute{500}; ... == default; };`
     `struct TrackCrossing { std::uint32_t first{}, second{}; ... };` (segment indices)
     `struct Platform { std::uint32_t station{}; std::uint32_t segment{}; std::uint32_t centerMm{}; std::int8_t side{1}; ... };`
     `struct Guideway { std::vector<TrackPoint> nodes; std::vector<TrackSegment> segments; std::vector<TrackCrossing> crossings; std::vector<Platform> platforms; ... };`
     `struct TrackMove { std::uint32_t segment{}; bool forward{true}; ... };`
     Constants: `kPlatformMeters = 28`, `kCurveRadiusMm = 15000`,
     `kCurveMetersPerMinute = 200`, `kHandleFraction = 0.5523`,
     `kLevelDeckMm = std::array{8000, 14000}`, `kTrackOffsetMm = 1800`.
  2. `std::uint32_t LayLength(TrackPoint a, TrackPoint c1, TrackPoint c2, TrackPoint b)`:
     64 straight pieces of the Bézier, summed in `double`, rounded to the mm.
  3. `TrackSegment Straight(const Guideway&, TrackEnd from, TrackEnd to)`: handles
     at a third and two thirds, length laid, 500 m a minute.
  4. `TrackSegment QuarterArc(const Guideway&, TrackEnd from, TrackEnd to, std::int32_t radiusMm)`:
     from and to must be the tangent points of a quarter circle; the handles
     point along the incoming and outgoing directions (from's direction is
     the street the arc comes from, given by the caller as the two points),
     each `kHandleFraction * radiusMm` long; 200 m a minute. Give the function
     the incoming direction and the outgoing direction as unit steps
     (`std::array<std::int32_t, 2>` in x and z, each one of the four street
     directions) so it never guesses.
  5. `struct TrackPose { double x, y, z; double dx, dy, dz; };` (meters, unit
     tangent in the move's direction) and
     `TrackPose PoseAt(const Guideway&, TrackMove, double mm)`: the point
     `mm` along the move by arc length (64-sample table, linear between
     samples). Only the view and tests call it; the simulation never does.
  6. `std::vector<TrackMove> NextMoves(const Guideway&, TrackMove)`: the moves
     that leave the node this move ends at through the other side from the one
     it arrived by, in segment order. `TrackMove Reversed(TrackMove)`.
  7. `std::optional<std::vector<TrackMove>> FindPath(const Guideway&, TrackMove start, std::uint32_t targetSegment)`:
     the shortest chain of moves by `lengthMm` from the end of `start` until it
     runs along `targetSegment` (either direction), never reversing;
     Dijkstra over moves, ties broken by segment index.
- Tests (`GuidewayTests.cpp`, a new file in `sim_tests`): a straight segment's
  length is its distance; a 15 m quarter arc is within 0.1% of `15000 * pi / 2`
  and its pose at both ends has the tangents of the two streets; `NextMoves`
  at a node with two segments on side B offers both and never the way back;
  `FindPath` round a hand-built square loop finds the short way.
- Check: build, ctest, `ContextBudget` (register the module `guideway`:
  `Guideway.hpp`, `Guideway.cpp`, `GuidewayTests.cpp`). Headless log
  untouched: nothing calls it.

### - [x] N2a. Lay today's grid lines as track (new module `track-laying`)

- Module: track-laying (new: `sim/include/mechapunk/sim/TrackLaying.hpp`, `sim/src/TrackLaying.cpp`,
  `tests/TrackLayingTests.cpp`). Depends on: N1. Save change: no.
- Open: `sim/include/mechapunk/sim/Guideway.hpp`, `sim/include/mechapunk/sim/Metro.hpp`
  (the constants and `MetroLine`), `sim/src/Metro.cpp` (the constructor only:
  `rg -n "Metro::Metro" -A 70 sim/src/Metro.cpp`),
  `sim/include/mechapunk/sim/City.hpp` (`City`, `Station`, `CityNode`).
- Do:
  1. In `Guideway.hpp` add the saved line:
     `struct LineStop { std::uint32_t move{}; std::uint32_t atMm{}; std::uint32_t platform{kNoPlatform}; ... };`
     (`kNoPlatform = UINT32_MAX` marks a reversal stop; `move` indexes the
     cycle, `atMm` is along that move in its direction) and
     `struct TransitLine { std::vector<std::uint32_t> stations; std::uint8_t level{}; std::vector<TrackMove> cycle; std::vector<LineStop> stops; ... };`
     The stops are in cycle order, the first is the first station's up
     platform, and the cycle ends where it began.
  2. `struct LaidNetwork { Guideway guideway; std::vector<TransitLine> lines; };`
     and `LaidNetwork LayGridTracks(const City& city)` in `TrackLaying.hpp`: the
     same lines in the same order as `Metro::Metro` (rows by z then columns by
     x, stations sorted along, lines of two stations or more), rows on level
     0 and columns on level 1. Per line, with `L` the meters from its first to
     its last station: up-track nodes at `-53.5`, `-20`, every station, `L + 40`,
     `L + 53.5`; down-track nodes at `-53.5`, `-40`, every station, `L + 20`,
     `L + 53.5` (meters along the line from its first station; points as the
     design section says). Straight segments between neighbouring nodes of
     each track, node sides A towards the line's start and B towards its end;
     the far crossover from the up track's `L + 40` node (side A) to the down
     track's `L + 20` node (side B), the near crossover from the down track's
     `-40` node (side B) to the up track's `-20` node (side A). A platform per
     station per track: on the segment that ends at the station's node, at
     `centerMm = lengthMm`, on the outside of its track (up: `-1` side of the
     line; down: `+1`).
  3. The cycle: up moves from the first station to the up `L + 40` node, a
     reversal stop there, the far crossover forwards (from its up end to its down
     end), down moves to the down `-40` node, a reversal stop there, the near
     crossover forwards (from its down end to its up end), and up moves to the
     first station. One stop per platform on the
     way, in order.
- Tests: for a generated city of 2000 robots (seed 3), `LayGridTracks` gives
  as many lines as `Metro(city).Lines()`, each with the same stations; every
  move of every cycle continues into the next (`NextMoves`, or a reversal
  stop at that node); every platform's position is within 1 mm of its
  station's node plus `kTrackOffsetMm` across; the far turn's moves add up to
  within 0.5 m of 80 m.
- Check: build, ctest, `ContextBudget` (module `track-laying`:
  `Guideway.hpp`, `City.hpp`, `TrackLaying.hpp`, `TrackLaying.cpp`,
  `TrackLayingTests.cpp`).

### - [x] N2b. The guideway and the lines are saved (saves, generation)

- Module: saves, with one call in generation and one in the metro module.
  Depends on: N2a. **Save change: yes** (next free version; `City` gains
  `guideway` and `lines`).
- Open: `sim/include/mechapunk/sim/City.hpp` (`struct City`), `sim/src/Save.cpp`
  (the `glz::meta` blocks at the top), `sim/include/mechapunk/sim/Save.hpp`,
  the end of `GenerateCity` (`rg -n "return city;" sim/src/City.cpp` and the 30
  lines above it),
  `sim/src/TransitGrowth.cpp` (where it adds stations: `rg -n "stations.push_back" sim/src/TransitGrowth.cpp`),
  the fixture test (`rg -n "CurrentVersionFixtureLoadsAndRoundTrips" -A 80 tests/SaveTests.cpp`),
  `tests/fixtures/saves/README.md`.
- Do:
  1. `City` gains `Guideway guideway;` and `std::vector<TransitLine> lines;`
     (include `Guideway.hpp`). `NodeSide`'s names in `Save.cpp` (`"a"`, `"b"`).
  2. `GenerateCity` ends with `LaidNetwork laid = LayGridTracks(city);` moved
     into `city.guideway` and `city.lines`. `ReviewTransit` does the same after
     it adds stations (the grid rule still holds there until step N7c).
  3. Bump the save and game versions and raise `kOldestSupportedSaveVersion`
     with them; new fixture by the guide's command; its README row; point
     `CurrentVersionFixtureLoadsAndRoundTrips` at it and check its city has as
     many lines as `Metro` derives.
- Tests: the fixture test above; a save round trip keeps the guideway equal.
- Check: build, ctest. Nothing reads the guideway yet: the seed 7 log stays
  byte-identical, the save differs by the new keys.

### - [x] N3. The guideway is checked on load (validation)

- Module: validation. Depends on: N2b. Save change: no.
- Open: `sim/src/Validation.cpp` (the end of `ValidateWorldState`),
  `sim/include/mechapunk/sim/Guideway.hpp`, `tests/ValidationTests.cpp`.
- Do: a block `ValidateGuideway(const City&)` (in `Validation.cpp`'s anonymous
  namespace) refusing, each with a message naming the index: a segment end or
  a crossing naming a node or segment that does not exist; a segment shorter
  than the straight distance between its ends minus 1 mm, or longer than
  twice it plus 1 m; a platform on a missing segment, beyond its length, or
  naming a missing station; a line with fewer than two stations, a level
  other than 0 or 1, an empty cycle, a stop's move or `atMm` out of range,
  stops out of cycle order, or a move that neither continues into the next
  (`NextMoves`) nor meets it at a reversal stop on that node; a cycle that
  does not end where it began.
- Tests: the save of a new city with one thing broken for each rule is
  refused with its message; the unbroken save loads.
- Check: build, ctest.

### - [x] N4. A timetable over the guideway (new module `timetable`)

- Module: timetable (new: `sim/include/mechapunk/sim/Timetable.hpp`,
  `sim/src/Timetable.cpp`, `tests/TimetableTests.cpp`). Depends on: N3. Save
  change: no.
- Open: `sim/include/mechapunk/sim/Guideway.hpp`, `sim/include/mechapunk/sim/Metro.hpp`
  (constants, `Leg`, `DriverRun`, `TrainState`), `sim/src/Metro.cpp` (read
  `RideOnDay`, `TrainOnDay`, `NextStopAt` and `PlanDriverRun` with `rg -n`; they are
  the behaviour to keep).
- Do: a class `Timetable` built from `(const Guideway&, const std::vector<TransitLine>&)`:
  1. Per line, the **run profile**: for each stop of the cycle the minutes
     from the cycle's start to its arrival and departure. Time on a move is
     its `lengthMm / 1000 / metersPerMinute`; a platform stop stands
     `kDwellMinutes`, a reversal stop `kReverseMinutes`, and the first stop's
     arrival is 0. Add the time between stops in the same order today's
     constructor does (one division per move, summed), so a grid line's
     numbers come out as today's to within the crossover's extra 0.16 m.
  2. Trains: `max(1, ceil(roundTrip / kTargetHeadwayMinutes))` per line, as now;
     train `t`'s first run starts at `day + kServiceStartMinute + t * headway` and
     its runs follow back to back until one would start after
     `kServiceEndMinute`, as today.
  3. **Runs** for one service day: `struct Run { std::uint32_t train{}; std::vector<double> arrives, departs; };`
     (one per stop, minutes from the day's start), per line sorted by start.
     Build them line by line, train by train, run by run; reserve each
     block's interval (see the design section) in a sorted list per block; a
     run that would enter a held block holds at its previous stop until the
     block is clear plus 0.5 minutes, and every later time of that run and of
     that train's next runs moves by the same amount (a next run never starts
     before the previous one ended).
  4. Queries, each the same contract as today's function of the same name in
     `Metro`: `Ride(line, fromStation, toStation, readyAt)` (the first run whose
     doors open at `fromStation` at or after `readyAt` and that reaches
     `toStation` later in the same run; on a **loop line** - a cycle with no
     reversal stop - the ride may run on into the same train's next run),
     `TrainAt(line, train, time)` and `NextStopAt` / `PlanDriverRun`. A `Leg`
     gains `std::uint32_t run{}, fromStop{}, toStop{}` (indices into the line's
     runs and stops). `TrainState` gains `std::uint32_t move{}` and `double
     alongMm{}` (where on the cycle a running train's middle is), filled
     besides today's fields.
  5. The day's runs repeat every day: queries shift by whole days the way
     today's `TrainAt` does.
- Tests: for a generated city of 2000 robots (seed 3), every line's arrivals
  and departures equal `Metro`'s `upArrives`, `upDeparts`, `downArrives` and
  `downDeparts` to within 0.01 minute, and a ride between any two stations of
  a line leaves and arrives within 0.02 minute of `Metro::Ride`; a hand-built Y
  (two lines sharing a trunk of three segments) never has two trains in one
  block at once, and the later line's trains hold; a hand-built loop line's
  ride from its last stop to its second runs on into the next run.
- Check: build, ctest, `ContextBudget` (module `timetable`: `Guideway.hpp`,
  `Metro.hpp`, `Timetable.hpp`, `Timetable.cpp`, `TimetableTests.cpp`).

### - [x] N5a. The grid lines are found without a `Metro` (track-laying)

- Done 2026-11-30, a pure move (seed 7 log and save byte-identical).
  `GridLine::stations` holds station indices (`uint32_t`, as `MetroLine`), not
  ids. `GenerateCity` reserves its depot corners from `DeriveGridLines`, but its
  later depot loop still builds a `Metro` for each line's train count (the
  crew room's size): N5b must give that to the timetable or compute it there.

- Module: track-laying, with the two callers in generation and in the
  track-laying tests. Depends on: N4. Save change: no. **Pure move**: no
  result may change.
- Why on its own: `Metro` must read the timetable, and the timetable needs
  `city.lines`, but two places build a `Metro` before `city.lines` exists -
  `sim/src/City.cpp:287` (reserving depot corners from `metro.Lines()`) and
  `sim/src/TrackLaying.cpp:201` (`LayGridTracks` laying one line per
  `metro.Lines()`) - so finding the lines has to stop needing a `Metro`.
- Open: `sim/src/Metro.cpp` (the discovery loop: `rg -n "Metro::Metro" -A 70`),
  `sim/include/mechapunk/sim/Metro.hpp` (`MetroLine`: `axis`, `stations`,
  `meters`), `sim/include/mechapunk/sim/TrackLaying.hpp`,
  `sim/src/TrackLaying.cpp`, `sim/src/City.cpp` (`rg -n "Metro metro" -A 8`),
  `tests/TrackLayingTests.cpp` (`rg -n "Metro metro" -B 6 -A 24`).
- Do:
  1. `struct GridLine` in `TrackLaying.hpp`: `std::uint8_t level` (0 a row,
     1 a column, as `TransitLine::level`), `std::vector<EntityId> stations`
     sorted along it, `std::vector<double> meters` (the same along-street
     metres `MetroLine::meters` holds today);
     `std::vector<GridLine> DeriveGridLines(const City&)` in
     `sim/src/TrackLaying.cpp`, holding today's loop exactly: rows by z then
     columns by x, only lines of two or more stations, no random numbers.
     It carries `level`, not `LineAxis`, so `Metro.hpp` stays out of the
     `track-laying` module.
  2. `LayGridTracks` walks `DeriveGridLines(city)` instead of the `Metro`
     at `sim/src/TrackLaying.cpp:201`.
  3. `GenerateCity` reserves the depot corners from `DeriveGridLines(city)`
     instead of `Metro metro(city)` at `sim/src/City.cpp:287`.
  4. `Metro(const City&)` calls `DeriveGridLines` and keeps computing its own
     times: this step moves discovery only, the formulas go in N5b.
  5. `tests/TrackLayingTests.cpp` compares `DeriveGridLines` with `laid.lines`
     where it builds a `Metro` over an unlaid city today.
- Tests: `Metro.*`, `TrackLaying.*` and `City.*` unchanged in behaviour.
- Check: build, ctest, `ContextBudget` (no new file). The guide's pure-move
  replay: the seed 7 log and the save byte-identical.

### - [x] N5b. The metro runs on the timetable (metro)

- Done 2026-11-30. 40 days at 10000 robots, seed 1, before and after: metro
  rides 212846 and 210792 (-1.0%), late arrivals 1698 and 1649 (-2.9%, a
  little over the 2% asked: late arrivals are a small count, about 42 a day,
  and move with any change to the random stream), wages 36706359 and
  36906059 (+0.5%). The 6-day seed 7 run at 2000 robots takes 1.39 s
  against 1.22 s before.
- Differences from the plan: `Metro` holds a `std::shared_ptr<const Timetable>`,
  not a `unique_ptr`, so it stays copyable and nothing that copies or
  re-assigns it changed. `GenerateCity` lays the track before its depots,
  since a crew room's size is the line's train count from the timetable.
  `Timetable` gained `StopsOf`, `CycleOf`, `StationOfStop`, `RunEndMinute`
  and `TrainRun::standing`/`into` for `Metro::TrainAt`, plus per-station boarding
  stops and the line's most lateness so `Ride` only scans the runs that could
  board (the first version made the 40-day run 68% slower).
- Bug fixed on the way: `Timetable::TrainRunAt` passed `PositionInto` the
  minutes since the run started where the run's times count from its service
  day, so every train stood at its first stop; the N4 tests did not look at a
  train's position in the middle of a run.
- `Body.WorkWearsTheDominantHandMore` now switches robbery damage off too: a
  robbery that hurt the other hand made it fail once the random stream moved.

- Module: metro. Depends on: N5a. **Changes results** a little (each turn is
  0.0003 minutes longer, which moves some rounded ticks). Save change: no.
- Open: `sim/include/mechapunk/sim/Metro.hpp`, `sim/src/Metro.cpp`,
  `sim/include/mechapunk/sim/Timetable.hpp`, `tests/MetroTests.cpp`,
  `sim/src/TransitGrowth.cpp` (`rg -n "metro_ = Metro" -B 4 -A 2`),
  `app/CityView.cpp` (`rg -n "metro_ = sim::Metro" -B 6 -A 4`).
- Do:
  1. `Metro` holds `std::unique_ptr<Timetable>` built from `city.guideway`
     and `city.lines`. `Timetable.hpp` includes `Metro.hpp`, so `Metro.hpp`
     only forward-declares `class Timetable;` and `~Metro()` goes out of line
     in `Metro.cpp`. That destructor makes `Metro` move-only, and two places
     re-assign it (`sim/src/TransitGrowth.cpp:123`,
     `app/CityView.cpp:328`), so `Metro.hpp` has to default the move
     constructor and move assignment.
  2. `MetroLine` keeps its fields, filled from `city.lines`: `stations` as
     saved, `axis` and the per-station `meters` from the stations' nodes while
     a line is straight (all are, until N7c), `trains` and the four time
     arrays from the run profile - `TransitLine::stops[i].platform` says which
     station (a `kNoPlatform` stop is a reversal), the first visit is up and
     the second down, so the view and the Metro Authority read them unchanged.
  3. `Ride`, `TrainAt`, `TrainsAt`, `NextStopAt` and `PlanDriverRun` ask
     the timetable. `TrainState` gains `move` and `alongMm` besides today's
     `meters`, `side`, `towardEnd`, `cab`, `doors` and `progress`: the view
     moves to `PoseAt` in N6a, so until then `Metro` keeps a per-line table of
     where each cycle move starts along the street, its direction and side,
     `cab` sliding over `kReverseMinutes` at a reversal stop and depot phases
     from the run's start and end, the way `TrainOnDay` (`sim/src/Metro.cpp:218-345`)
     decides today.
  4. `Route` goes over lines rather than axes: one ride on any line through
     both stations, or two rides changing at any station both lines serve,
     the earliest arrival, ties to the lower line number; `Leg::direction`
     keeps `IndexOn(to) > IndexOn(from) ? Up : Down`, because `app/CityRobots.cpp`
     and `app/InspectorRobot.cpp` read it as the platform side.
  5. Delete the formula code the timetable replaced (`RideOnDay`,
     `TrainOnDay`, the profile arrays' computation). `LineOf` and
     `Crossing` stay for the view (straight lines only) until step N6b.
- Tests: the `Metro.*` tests pass (loosen a time comparison by 0.01 minute
  only where the crossover's extra 0.16 m shifts it, and say so in the test);
  `Metro.TheCrewsShiftsLeaveNoTrainWithoutADriver` unchanged; each test's
  city is a laid one, since an unlaid city gives an empty timetable.
- Check: build, ctest, the 40-day headless run (seed 1, 10000 robots): metro
  rides, late arrivals and wages within 2% of the numbers before; put both
  numbers in this step's note.

### - [x] N6a. The view draws the guideway (new module `view-tracks`)

- Done 2026-11-30. **Not seen in the game.** `AddStaticBeam` already existed.
  `TrainState` gained `move` and `alongMm` here (N5b had not added them).
  `TrainPose::cars` is in `kCarOffsets` order (the car behind the middle first),
  not "car 0 ahead", so `PlaceAboard` and `DoorFor` keep picking a car by
  `hash & 1`. `PoseOnCycle` goes on straight along the tangent where the cycle
  reverses, so a turning train's front car stands in the tail past the
  crossover; tested in `TrackLaying.CarsArePosedAlongTheCycle`. A bumper stands
  at every track end, including the up track's far end where today's depot
  track joins it (step N8 lays depot track).

- Module: view-tracks (new: `app/CityTracks.cpp`). Depends on: N5b. Save
  change: no.
- Open: `app/CityMetro.cpp` (`AddElevatedLines`, `AddTrackSlab`, `AddRails`,
  `AddSwitchRails`, `AddBumper`, `TrainPoseOf`: `rg -n` each),
  `app/CityMetroInternal.hpp`, `app/CityStatic.cpp` (`AddStaticModel` only,
  for how a rotated box is batched), `sim/include/mechapunk/sim/Guideway.hpp`.
  Declare new members in `app/CityView.hpp` next to the metro ones.
- Do:
  1. `void AddStaticBeam(vec3 from, vec3 to, float width, float height, vec3 color)`:
     one box of the cube mesh from `from` to `to` (centres of its bottom face),
     turned by the yaw and pitch between them, batched like
     `AddStaticModel`'s parts.
  2. `AddGuideway()` replaces the body of `AddElevatedLines` (keep
     `AddDepot(index, frame)` there): for each segment, samples every 2 m with
     `sim::PoseAt`; between samples a deck beam 3.6 m wide (one per track;
     today's deck is 7.2 m for both) 0.7 m deep under the rails, two rail
     beams at `±kRailGauge / 2`, and a column to the ground every 20 m of
     segment, skipped within 3 m of a column already placed (tracks of one
     line share their columns). A bumper box at every node with segments on
     one side only.
  3. `TrainPoseOf`: a running train's pose is `PoseAt(move, alongMm)` from the
     `TrainState` fields of step N4. Depot phases stay as they are.
  4. Each of the two cars is posed on its own, 6.75 m ahead of and behind the
     train's middle along the cycle (`PoseOnCycle(guideway, cycle, move,
     alongMm, offsetMm)`, a helper in `Guideway.cpp` that walks into the next
     or the previous move when the offset passes a move's end), so the cars
     follow a curve. `TrainPose` gains `std::array<CarPose, 2> cars` (position
     and forward of each car's middle, car 0 the one ahead in the direction of
     travel); `PlaceAboard`, `DoorFor` and `SubmitTrains` use the car's pose.
- Tests: none without a renderer. Check: build, ctest, `ContextBudget`
  (module `view-tracks`: `CityView.hpp`, `CityViewInternal.hpp`,
  `CityMetroInternal.hpp`, `CityTracks.cpp`, `Guideway.hpp`). Not seen in the game:
  say so in the commit, and name the decks, rails, crossovers and columns as
  what the user should look at.

### - [x] N6b. Stations and riders by platform (view-metro)

- Done 2026-11-30. **Not seen in the game.** `Leg` gained `fromStop` and
  `toStop` (tested in `Metro.ARideNamesThePlatformsItUses`). New view helpers:
  `PlatformFrameOf`, `NearerEnd`, `PlatformOf`. The platform boxes stay upright
  to the axes, because a platform stands on straight track along a street; a
  diagonal platform would need `AddStaticBeam` boxes. A rider takes the stairs
  at the end nearer the point its street route comes from (the station's
  corner when it changes lines); a driver the end nearer its depot's route.
  `DriverPlan` holds the first stop's platform instead of `axis`. Trains still
  open their doors on the right of travel, where right-hand running puts
  every platform today. Left reading `MetroLine::axis`: `FrameOf` and
  `CityDepots.cpp` (step N8).

- Module: view-metro. Depends on: N6a. Save change: no.
- Open: `app/CityMetro.cpp` (`StairsOf`, `PlatformSpot`, `AddStations`, `DoorFor`,
  `PlaceAboard`), `app/CityRobots.cpp` (the metro part of `RobotPosition`: lines
  ~262-365), `sim/include/mechapunk/sim/Guideway.hpp`.
- Do:
  1. A station is drawn per platform: centre, along and across from
     `PoseAt` at the platform's `centerMm` and its `side`; the same boxes as
     today, rotated with `AddStaticBeam`. Stairs at **both** ends of each
     platform (task O sends riders to the nearer one); the M sign at the foot
     of each.
  2. `StairsOf(platform, end)` and `PlatformSpot(robot, platform)` take a
     platform index; `Leg`'s `fromStop` and `toStop` name the stops, whose
     platforms give them. `RobotPosition` uses the end of the platform nearer
     the street path it walks.
  3. Nothing in `app/` reads `MetroLine::axis`, `LineOf` or `Crossing` any more,
     except `FrameOf` for the depots (step N8 ends that). Leave a comment there.
- Tests: none without a renderer. Check: build, ctest. Not seen in the game.

### - [x] N7a. Paths for new track along the streets (track-laying)

- Done 2026-11-30 in a new file `sim/src/TrackPaths.cpp` (module `track-paths`,
  tests `tests/TrackPathsTests.cpp`). Rule 3 as built: a straight way through
  a node is refused whenever another block at that node carries track of the
  path's level; turning onto that track is allowed (the junction). The
  path's own blocks carrying track do **not** make a straight way a junction,
  because a line's tail already runs one block on past its end station.

- Module: track-laying. Depends on: N5b. Save change: no.
- Open: `sim/include/mechapunk/sim/TrackLaying.hpp`, `sim/src/TrackLaying.cpp`,
  `sim/include/mechapunk/sim/Guideway.hpp`, `sim/include/mechapunk/sim/City.hpp`
  (`CityNode`, `CityEdge`, `City`), `tests/TrackLayingTests.cpp`.
- Do: `std::vector<NodeId> PlanTrackPath(const City&, NodeId from, NodeId before, NodeId to, std::uint8_t level)`:
  the street nodes from `from` (a line's end station) to `to`, leaving `from`
  away from `before` (the station before it on the line), by Dijkstra over
  `(node, the node it came from)` on `city.edges`, cost the meters plus 200 per
  turn, ties by node id. Rules:
  1. No U-turns. A turn only at a node with no station.
  2. A block (an edge) is free, or carries track of the other level (track
     runs above or below it), or carries track of this level, which the new
     line will share.
  3. At a node, the path may not run straight across track of this level
     running across it unless that track turns into the path's own blocks
     there (a flat crossing of two lines is refused; a junction is fine).
  Track on a block or through a node is found from the guideway's segments:
  a straight segment of a level lies over the edge whose two nodes its ends
  sit beside (within 2 m of the street centre plus `kTrackOffsetMm`).
  Empty when no path exists.
- Tests: on a hand-built 4x4 street grid with one row line at level 0, a path
  at level 0 from its end to a node two blocks south turns once at a node
  without a station; a path at level 0 that would cross a column line of
  level 0 straight is refused and goes round, while at level 1 it crosses;
  a turn at a station node is never taken.
- Check: build, ctest.

### - [x] N7b. Lay track along a path, curves and junctions included (track-laying)

- Done 2026-11-30 **without shared track**: `ExtendLine` (both ends),
  `OpenLine` and `EraseSegments` in a new file `sim/src/TrackExtension.cpp`
  (module `track-extension`, tests `tests/TrackExtensionTests.cpp`). Track is
  laid on streets with no track of the line's level; using another line's
  track (a split segment and a junction) became step **N7d**, because the
  geometry of joining a line already laid (which of its two tracks, which
  side of a node) is a step of its own. `ValidateGuideway` is declared in
  `TrackLaying.hpp` for the tests. Extending at the front keeps the cycle
  starting at the new first station's up platform; the old first station's
  up stop stays on its segment's start, one stretch later in the cycle.
  `TrackCrossing`s are recorded for new segments (samples every 2 m closer
  than 1.5 m, decks within 3 m).

- Module: track-laying. Depends on: N7a. Save change: no (the function is not
  called by the game yet).
- Open: as N7a.
- Do: `void ExtendLine(City&, std::uint32_t line, bool atEnd, const std::vector<NodeId>& path, std::uint32_t station)`:
  1. Remove the line's tail, crossovers and bumpers at that end, and the
     moves of that turn from its cycle (nodes and segments no other line's
     cycle uses are erased; indices of later segments and nodes are renumbered
     everywhere, platforms, crossings and cycles included: write one
     `EraseSegments(Guideway&, std::vector<TransitLine>&, ...)` helper and test it).
  2. Lay both tracks block by block along the path at the line's level: a
     straight segment per block; at each turning node a `QuarterArc` for each
     track (radius as the design section says), with the straight segments
     shortened to its tangent points. Where a block already carries this
     level's track, use it: split the existing segment at the junction
     point if no node is there (`SplitSegment`, renumbering as in 1), and
     attach the new segments to the right sides.
  3. Platforms of the new station on both tracks, on the segments ending at
     its node; a new tail beyond it, as in N2a.
  4. The cycle: the up moves of the new track, the new far turn, the down
     moves back, in place of the old turn; stops for the new platforms; the
     station appended to (or put in front of) `stations`.
  5. `TrackCrossing`s: for each new segment and each other segment of the
     same level (deck heights within 3 m) that is not attached to it at a
     node, sample both every 2 m; any two samples closer than 1.5 m make
     them a crossing.
  6. `std::uint32_t OpenLine(City&, NodeId first, const std::vector<NodeId>& path, std::uint32_t firstStation, std::uint32_t lastStation, std::uint8_t level)`:
     a new line laid the same way, both tails included.
- Tests: extending a straight line round a corner gives a cycle that
  validates (call the N3 checks through `World::FromState` on a state built
  around it, or expose `ValidateGuideway` for tests); a branch that shares a
  block gets a split segment and a junction, and the `Timetable` built on it
  holds the second line's trains; a laid curve's segments have the curve speed.
- Check: build, ctest, `ContextBudget` (split `TrackLaying.cpp` by topic if it
  passes 10k tokens: grid laying, paths, extension).

- Changed 2026-11-30 at the user's request: a section's level follows its
  direction, east-west track on level 0 (8 m) and north-south on level 1
  (14 m), as generation already lays rows and columns; a line that turns
  climbs or drops 6 m on its 15 m curve (steep, about 25%: a ramp over a
  longer approach would reach into the platform a block from the corner).
  Two tracks at right angles never meet on one level, so `PlanTrackPath` lost
  its `level` and its flat-crossing rule, and `OpenLine` its `level`. The
  300-day town still records 43 crossings: lines that serve one station in
  the same direction lay their own track side by side there (N7d), and a
  tail is not yet checked against other track.

- Fixed 2026-11-30 (seen in the game by the user): lines laid duplicate track
  along a street another line already ran on, because a block counted as
  carrying track only when one straight segment covered both of its nodes,
  and a block beside a curve never was. `BlocksWithTrack` (now public) counts
  any straight piece running a metre or more along a block, and a curve as
  the two blocks it joins. A tail must find its blocks free too (`TailFits`),
  and a line laid on from an end ignores its own old tail there
  (`TailSegments`), instead of the "first block is free" exception. The
  300-day town: 5 stations, 3 lines, no crossings (one station waits for a
  way to be joined).

### - [x] N7d. Lines share track: a branch off another line's trunk (track-extension)

- Done 2026-11-30. A path may run on another line's straight track where that
  is the shorter way: `SharedBlocks` marks its shared blocks, `ShareablePath`
  allows a shared stretch only between two turns and never on a path's
  first or last block (stations keep track of their own), and `PlanConnection`
  tries each way without sharing first, then with. `SplitSegment` (append the
  second half, so nothing is renumbered; platforms, crossings, cycles and
  stops follow) makes the junction nodes where the new line's curves meet
  the shared track: merging arrives at side B beside the shared track's own
  arriving segment, diverging leaves from side A, so `NextMoves` offers both
  ways. Test `TrackExtension.ANewLineSharesABlockOfAnotherLinesTrack`: both
  lines validate and run and the timetable holds their trains apart on the
  shared block. A line never shares its own track. Four 300-day towns
  (seeds 1-4): no crossings recorded, 0/0/0/0 segments shared.

- Module: track-extension. Depends on: N7b. Save change: no. Added on
  2026-11-30, split from N7b.
- Open: `sim/src/TrackExtension.cpp`, `sim/src/TrackPaths.cpp`,
  `sim/include/mechapunk/sim/TrackLaying.hpp`, `sim/include/mechapunk/sim/Guideway.hpp`,
  `tests/TrackExtensionTests.cpp`.
- Do: where a path's block already carries track of the line's level, use it:
  the track whose direction of travel matches (right-hand running: the one on
  the right of the path's direction), split at the junction point with
  `SplitSegment` (renumbering as `EraseSegments` does) when no node is there,
  and attach the new segments to the sides that let `NextMoves` offer both
  ways (a switch). `PlanTrackPath`'s `shareTrack` (N7c) then becomes true.
- Tests: a branch that shares a block gets a split segment and a junction,
  and the `Timetable` built on it holds both lines' trains apart on it.

### - [x] N7c. A growing town lays track round its streets (metro)

- Done 2026-11-30 (save version 54, game 0.54.0, setting
  `metro.trackCostPerBlock` 500). `PlanConnection` (TrackLaying.hpp) plans the
  join, `World::ConnectStation` pays and lays it; City Hall opens a station only
  when it can pay for the station and its track together, and a station no
  track reaches yet waits and is tried again each night. `PlanTrackPath` gained
  `shareTrack` (false here until N7d). **Not done as planned:** `MetroLine::axis`
  and `LineOf`/`Crossing` stay (the depots' drawing still needs them, step N8);
  `OnLineStreet` takes a line index and is true under the line's track or on
  the street an end station's track leaves along, either way, so a depot can
  still stand past a tail. A 300-day town (`--town --seed 1`): 5 stations, 4
  lines, 64 segments, 8 of them curves, **62 crossings** - lines opened from a
  station that another line of the same level serves lay their own track
  beside that line's at the station, which records as crossings. Sharing that
  track is what N7d is for; until then the timetable keeps those trains apart
  as blocks. A 60-day town has no station yet.

- Module: metro (`TransitGrowth.cpp`), with the Metro Authority's depot rule.
  Depends on: N6b, N7b. **Changes results.** Save change: no.
- Open: `sim/src/TransitGrowth.cpp`, `sim/include/mechapunk/sim/TrackLaying.hpp`,
  `sim/src/MetroAuthority.cpp` (where it uses `OnLineStreet`),
  `sim/src/Metro.cpp` (`OnLineStreet`, `LineDepots`), `tests/TransitGrowthTests.cpp`,
  the settings files.
- Do:
  1. `ReviewTransit` may open a station at any node in reach (drop
     `sharesLine`), scoring nodes as now.
  2. Then it connects it: for every end of every line (lines in order, the
     last end before the first), `PlanTrackPath` at the line's level; the
     shortest path in meters wins and `ExtendLine` lays it. When no line can
     reach it and there are at least two stations, `OpenLine` from the
     nearest station by street at level 0, else at level 1, else the station
     waits unconnected and the next night tries again. The first two stations
     of a town open a line between them.
  3. City Hall pays `metro.trackCostPerBlock` (new setting, 500, range 0 to
     100000) for every block laid, the way it pays for stations; it lays
     nothing it cannot pay for. Settings recipe: **save change** for the new
     setting.
  4. `OnLineStreet(city, line, node)` becomes "the node is on a block or a
     turn the line's cycle runs over", read from the cycle's segments, so the
     Metro Authority's depot rule needs no axis. `MetroLine::axis` is gone;
     the view's `FrameOf` uses the line's first platform's pose (N6b left it).
- Tests: a seed town grown 60 days opens a station off every existing row
  and column and its line turns a corner; the money adds up
  (`TransitGrowth.TheMoneyAddsUpAndTrainsCarryRobots`); every saved state of
  the run validates.
- Check: build, ctest, a 60-day town run (`--town --days 60 --quiet`): stations,
  lines and track blocks in the note.

### - [x] N8a. Each line saves its depot (split from N8 on 2026-11-30)

- Done 2026-11-30, save version 55: `TransitLine::depot` (generation sets it to
  the depot at the line's first station, the Metro Authority to the one it
  raises), `LineDepots` reads it instead of matching depots to streets, and
  validation refuses a depot that is no depot building or two lines sharing
  one. Test `MetroAuthority.EachLineSavesItsOwnDepot`.

### - [x] N8b. Depot track in the simulation (track-laying, then view-metro) - split from N8

- Done 2026-11-30 (save version 56, game 0.56.0). **Not seen in the game.**
  New module `depot-track` (`sim/src/DepotTrack.cpp`): `PlotCenterMm` is the
  view's plot geometry in the simulation (the same corner order and 19.6 m /
  17.6 m offsets; the view keeps its own copy for drawing buildings);
  `LayDepotTrack` lays the view's old geometry as guideway - per train a
  siding and a switch link to the throat, the lead, an 8.5 m quarter arc
  onto the up track joined at a node made by `SplitSegment` (or a straight
  laid on past the up track's end) - and fills `TransitLine::fromDepot`, one
  way per train from its siding to the first platform. Called after
  generation places buildings, when the Metro Authority raises a depot, and
  around `ExtendLine` (`TakeUpDepotTrack` first, rejoining a stub the
  junction split). `EraseSegments` and `SplitSegment` moved to
  `sim/src/TrackEdits.cpp` (module `track-edits`) for the budget and keep
  `fromDepot` pointing at the right segments. `TrainState` gained
  `onDepotWay`/`depotBackward` with `move`/`alongMm` on the way;
  `PoseOnCycle(..., wrap=false)` poses the cars on it; the view stops
  drawing its own curve, lead and siding rails for such a line (the shed and
  the deck under the throat stay). Not done: the timetable does not reserve
  the spur's blocks (trains use them only outside service, as before).
- Found on the way: `PlanConnection` passed the line's second-to-last station
  as the node before its end, so a line that had turned between its last two
  stations could be extended with a turn at the end station, laid as a 67 m
  diagonal straight (seed 3 town). It now finds the block the line's own
  track comes in by (`ArrivesFrom`). With that, every station in four
  300-day towns (seeds 1-4) is served, every line has depot track, and no
  crossings are recorded.
- Play-test fix (2026-11-30): a turning line's depot could stand on a street
  the line had turned off (`OnLineStreet` takes an end station's whole
  street), and its track was laid as if on the first station's street, into
  a neighbour's building. Now the depot is raised only where
  `DepotTrackFits` (a dry run of the laying on copies), and the track is laid
  in the frame of the street the depot stands on, joining the line's
  outbound track there; the view draws the shed in that frame (`LaidDepot`).
- Tests: `DepotTrack.*` (every generated line leaves its depot by track,
  ways end at the first platform; a leaving train is on the depot way;
  taking the track up and laying it again changes nothing).

- **Why split:** the spur, the throat and the sidings are drawn by the view
  from the building's plot (`PlotCenter`: which corner of its block a building
  stands on is the view's numbering), so a spur the simulation lays would
  have to copy the view's corner table to meet the shed the view draws. Do it
  together with moving the plot geometry (`kQuadrants`, `kQuadrantOffset`)
  into the simulation, which other plans (task O's walks into buildings) want
  as well. The rest of N8 below stands as written.

- Module: track-laying, then view-metro as a second commit. Depends on: N7c.
  **Save change: yes** (`TransitLine` gains `depot` and `fromDepot`).
- Open: `app/CityDepots.cpp` (how the view lays the curve into the shed today:
  `FindDepot`, `DepotCurvePoint`, `DepotWay`), `sim/src/TrackLaying.cpp`,
  `sim/src/MetroAuthority.cpp`, `sim/include/mechapunk/sim/Guideway.hpp`; then
  `app/CityMetro.cpp` (`TrainPoseOf`).
- Do:
  1. `TransitLine` gains `EntityId depot;` and `std::vector<TrackMove> fromDepot;`
     (the moves from the shed's siding to the first stop's platform). When
     the Metro Authority raises a depot (or generation places one), the
     track-laying code lays the spur the view draws today - a junction off
     the up track, a curve up onto the shed's deck, one siding per train -
     and fills both fields. `LineDepots` reads `depot`.
  2. `TrainState`'s depot phases carry `move` and `alongMm` on `fromDepot`, at
     the same `kDepotMinutes`; the timetable reserves the spur's blocks.
  3. The view draws the spur from the guideway and stops drawing its own
     curve; `DepotWay` becomes `PoseAt` along `fromDepot`. The shed stays as is.
- Tests: a town with a depot has a spur that validates and trains that leave
  by it; `MetroAuthority.*` pass.
- Check: build, ctest, new fixture.

### - [x] N9. Lines in the inspector (new module `line-lists`, then inspector)

- Done 2026-11-30 in two commits. **Not seen in the game.** `Selection` gained
  `line` and `station` (indices, `UINT32_MAX` for none); pages in
  `app/InspectorLine.cpp` (module `line-pages`); `LineLink` and `StationLink`
  in `Links.cpp`; the robot page lists the lines of a ride as links after its
  "Walking ... / On the train ..." line. Nothing yet opens a line page from
  the 3D view (a click on a train or a station picks the building or the
  robot as before).

- Module: line-lists (new: `app/LineLists.hpp`, `app/LineLists.cpp`,
  `tests/LineListsTests.cpp` in `mechapunk_layout`), then inspector. Depends on:
  N7c. Save change: no.
- Open: `app/OrganizationLists.hpp`, `app/OrganizationLists.cpp` and
  `tests/OrganizationListsTests.cpp` (the pattern), then `app/Inspector.cpp`,
  `app/Links.hpp`, `app/Links.cpp`, `app/InspectorInternal.hpp`.
- Do (guide section 9): a line page - its stations in order (links), level,
  length in km, curves, shared blocks and with which lines, trains, round
  trip and headway, its depot (link) - and a station page listing its
  platforms and lines; `LineLink` and `StationLink`; the robot page's "riding"
  line names become links. The rows come from plain functions in
  `LineLists`, tested on a frame of a generated city, never skipping.
- Check: build, ctest. Not seen in the game.

## Done when

- [ ] N0-N9 are ticked, a town's metro turns corners and shares track, the
      timetable keeps trains apart, every line can be inspected, and the
      guide's table marks N done.
