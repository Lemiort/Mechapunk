# Task X: streets with buildings along them

Status: done 2026-12-13 - every step below is done. Save version at the start: 78, at the end: 82.
Follows task S (lots per style) and the building lab's 1 m tile grid (task R).

## What and why

Every building stands on a corner of an intersection today: 4 corner slots
per node (`kCornersPerNode`), at most 4 buildings per block whatever its size,
the middle of every block edge empty. Every block is 140 m. Streets are 10 m
wide, building fronts stand 6.6 m from a street's centre line, and the metro
overpass's curves at the intersections (15 m radius, 7.2 m deck) cut into
the corner buildings.

The real-city dynamic: a city is a set of streets, and buildings line them.
How many stand along a street depends on how much frontage there is and how
wide each lot is. This task makes the land between the streets a 1 m grid,
as in the building lab. A building takes a rectangle of it fronting a street,
its size from its style (`LotFor`, task S4a). Blocks come in different
sizes, and streets are wide enough for the overpass.

## Decisions (2026-12-12, with the user)

1. **Streets are 22 m wide everywhere**: a 16 m carriageway and 3 m pavements.
   `kStreetWidthMeters = 22` and `kPavementMeters = 3` in `City.hpp`, read by
   the sim and the view. A building's front stands on the street line, 11 m
   from the centre line (`kStreetHalfMeters = 11`).
2. **Blocks differ in size.** The street network stays a lattice (rows and
   columns of nodes, so `DeriveGridLines` and the metro planner keep working),
   but every column gap and every row gap is drawn on its own from
   `[blockMinMeters, blockMaxMeters]`. Irregular networks are a later task.
3. **The 1 m land grid.** Coordinates are whole metres. Streets cover a
   rectangle 11 m either side of each edge's centre line, running 11 m past
   both its nodes, so the intersection square is covered too. A building's
   lot is a rectangle of whole metres. Land is derived and never saved
   (`LandMap`, step X3); only each building's frontage is saved.
4. **A frontage** (`sim::Frontage`) is where a building stands:
   - the street edge, as its `from` and `to` node ids in the order
     `City::edges` stores them;
   - `side`: +1 is the right of the direction from `from` to `to`, -1 the
     left. Right of a direction (dx, dz) is (-dz, dx) in the x-east, z-south
     plane;
   - `offset`: metres along the edge from `from`'s centre to the lot's
     first metre.

   The lot runs along the street over `[offset, offset + lotWidth)` and back
   from it over `[11, 11 + lotDepth)` on its side.
5. **Buildings stand right next to the street**, their entrance on it.
   Passages to lots set back from the street, and buildings deep inside a
   block, are later tasks. The entrance node stays as it is (`Building::entrance`,
   the nearer end of its edge), so walking in the sim does not change.
   Walking along the street to the door is a later task.
6. **Facing.** A building faces its street. In quarter turns about +y,
   yaw = 90 degrees x facing:
   - 0: front toward +z (the view's plans unturned);
   - 1: toward +x;
   - 2: toward -z (the view's old `turned`);
   - 3: toward -x.
7. **Corners go away.** `CityLot`, `City::lots` and `kCornersPerNode` are
   removed in X7. Until then they keep counting as before, so each step builds
   and passes on its own.
8. **Saves.** v79 in X4 (`Building::frontage`), v80 in X7c (`City::lots`
   gone). Old saves are not read (guide, rule 3), so no migration.
9. **Ranges.** `blockMinMeters` is 150 and `blockMaxMeters` 230 while corner
   lots remain (two 60 m malls on the corners of one edge need 142 m). From
   X7c, the minimum is 90.

## State so far (updated at each review; read this before your step)

After X5a (2026-12-12):
- `City.hpp` has `kStreetWidthMeters` 22, `kPavementMeters` 3, `kStreetHalfMeters` 11.
  `Building::frontage` (`Frontage`, `IsSet()`) is the last field of `Building`
  (save v79).
- `Land.hpp`/`Land.cpp` (module `land`) provide `LandRect`, `Overlaps`,
  `LotRect`, `FacingOf`, `EntranceOf`, `LandMap` (`Take`/`Fits`, 64 m buckets)
  and `FindFrontage`. `FindFrontage` keeps lots 11 m back from the end nodes
  on the outward side of the city's edge streets (`FacesAway`): that is where
  a future ring's spokes run.
- Generation: `StandOnStreet` (CityBuildings.cpp) puts each building on
  `FindFrontage` near its corner node and sets `entrance = EntranceOf`. The
  depots' frontage is in `GenerateCity` (City.cpp, `rg -n "FindFrontage" sim/src/City.cpp`).
  `buildingsAt` and `City::lots` still count corners as before.
- Construction (`startSite`, Construction.cpp) and redevelopment
  (ConstructionRedevelopment.cpp, struct `Redevelopment` in Construction.hpp)
  build a `LandMap` with every set frontage taken and call `FindFrontage`.
  They keep `entrance = plot.node` (two tests pin it). X7c2 moves every
  entrance to `EntranceOf`.
- Validation checks set frontages: on an edge, no overlap.

After X7c1 (2026-12-12): the view draws buildings on their frontage (`facing`,
`ShapeToWorld`, `ShapeYawDegrees`, `ShapeHalfExtentsXZ` in CityViewInternal.hpp),
parks on free street front, depots on their lot. Construction picks nodes
(`nodesInOrder`) but still needs a free plot at the node (removed in X7c2).
Streets count free land. Demolition and redevelopment use `Redevelopment::node`;
MetroAuthority picks nodes, not plots.
- Not yet: depots built later (MetroAuthority.cpp) get no frontage; the view
  still draws corners; parks are per corner.
- The `turned` in `FloorRooms.cpp`, `LabFurnish.hpp`, `PlanWays.cpp`,
  `LabInteriorWalls.cpp` and `KitLook.cpp` is a unit's or piece's turn
  inside a plan, not the building's: never touch it in this task.

After X8a (2026-12-13): `sim::CentralityOf(city, node)` (City.hpp, CityPlacement.cpp)
is the only centrality; `GridSizeOf` is gone. Generation lays the metro
depots right after the streets, before any other building, so a depot's
land by its station is always free. Mall kiosks are rooms' units in the view
(`RoomUnitsOf`, FloorRooms.cpp). `Careers.DebtorsAreEvicted` became the
staged `StagedCity.DebtorsAreEvictedToTheCheapestFreeHome`.

After X8b-X8d (2026-12-13, save version 82): a generated city starts at a
4 x 4 grid and grows until its lots fit within `builtFrontagePercent` (60) of
its frontage: 300 and 2000 robots stand on 4 x 4 (about 0.5 km across),
3000 to 5000 on 5 x 5, 10000 on 7 x 7; mean lot 36-44 m. Lots follow
`LotRangeOf`, the overlap of the drawn style's rules and, for a habitat, its
interior's (a dormitory plans as the dorm, a skyscraper's homes as a point
tower), so the plan always stands inside its shell; validation checks the
same range. Bugs the bigger lots showed, fixed: a short spiral megatower
wrapped a body's floors below its base (MassingTests.cpp); the view's way
out ignored a tower's spine hall when the core stood behind a link, and cut
a shallow diagonal along a long corridor into the core's wall
(app/PlanWays.cpp). Tests that read a generated city and moved with it were
restated on what they claim (rent budget per sharer, fights over seeds 1-10,
jobs lost rather than still out of work, metro riders read while trains
run). Functional claims: classes 13 -> 20 of 20, beds and plans 20, grid 19;
**the planned metro grows mostly 2 lines in 15 days (0 of 20 reach 3, was
3)**: a compact town's commuters save little by a third line - for the
user to decide (stations in metres, or the claim scaled to the city).

## Steps

Each step: build, ctest, the step's check, then commit and push to master with
the step ticked. Steps run one at a time, in order.

### - [x] X1a. Street width constants; depot plot offsets follow (depot-track) [REQ-163]
**Depends on:** nothing. **Save change:** no.
**Open:** `sim/include/mechapunk/sim/City.hpp` (near `kCornersPerNode`),
`sim/src/DepotTrack.cpp` (lines 1-60 and `rg -n "kPlotOffset|kFootprint" sim/src/DepotTrack.cpp`),
`tests/DepotTrackTests.cpp`.
**Do:**
1. In `City.hpp`, after `kCornersPerNode`, add with a comment (decision 1):
   `inline constexpr std::int32_t kStreetWidthMeters = 22;`,
   `inline constexpr std::int32_t kPavementMeters = 3;`,
   `inline constexpr std::int32_t kStreetHalfMeters = kStreetWidthMeters / 2;`.
2. In `DepotTrack.cpp`, derive the plot offsets from them: the middle of a
   corner plot stands half a street plus half the footprint from the node.
   `kPlotOffsetXMm = (kStreetHalfMeters * 1000.0) + (kFootprintXMm / 2)`
   (24000) and `kPlotOffsetZMm = (kStreetHalfMeters * 1000.0) + (kFootprintZMm / 2)`
   (22000). Move the footprint constants above them. The pavement is inside
   the 22 m now, so no extra 1.6 m.
3. `kThroatMm`, `kSidingsFromMm` and `kSidingsToMm` are measured across the
   line from the street's centre line: add 4400 mm to each (15400, 23400,
   50900), how far the street line moved (6.6 m to 11 m). Write that in a
   comment. `kSidingInsetMm`, `kCurveRadiusDepotMm` and `kSidingSpacingMm`
   are measured along the plot and stay.
**Tests:** `DepotTrackTests` must pass. If one checks positions in mm, update
the expected numbers by the same 4400 mm, never loosen a tolerance.
**Check:** build, ctest, and the quick run (`--seed 1 --robots 2000 --days 6 --quiet`):
the metro runs (metro trips are not 0) and money adds up.

### - [x] X1b. Wider streets in the view (view-core, view-metro) [REQ-163]
**Depends on:** X1a. **Save change:** no.
**Open:** `app/CityViewInternal.hpp` (lines 30-50), `app/CityView.cpp` lines
30-110 (`kQuadrantOffset`, `LotOffset`, `kQuadrants`), `app/CityStatic.cpp`
(`rg -n "kStreetWidth|0.6F \* kS" app/CityStatic.cpp`), `app/CityMetroInternal.hpp` (`kStairsAcross`).
**Do:**
1. `kStreetWidth = static_cast<float>(sim::kStreetWidthMeters) * kS`.
2. `kQuadrantOffset` and `LotOffset`: drop the `+ (1.6F * kS)`. The street
   half (11 m) already holds the pavement.
3. The pavement paths in `CityStatic.cpp` (half a street plus 0.6 m) now run
   in the middle of the pavement: half the carriageway (8 m) plus half the
   pavement, i.e. `kStreetWidth * 0.5F - (sim::kPavementMeters * 0.5F * kS)`.
   Street lamps stand 0.5 m inside the street line.
4. `kStairsAcross`: the metro stairs stand on the pavement, 1 m inside the
   street line: `kStreetWidth * 0.5F - (1.0F * kS)`.
**Tests:** none new. **Check:** build, ctest. The user looks in the game.

### - [x] X2. Blocks of different sizes (generation, streets) [REQ-164]
**Depends on:** X1a. **Save change:** no (`CityParams` is not saved).
**Open:** `sim/include/mechapunk/sim/City.hpp` (`struct CityParams`), `sim/src/City.cpp`
lines 205-275 (`GenerateCity`'s nodes and edges), `sim/src/Streets.cpp`,
`tests/CityStreetTests.cpp` (`rg -n "blockMeters" tests`), `tests/TransitTests.cpp` line 48.
**Do:**
1. `CityParams`: replace `blockMeters{140}` with `blockMinMeters{150}` and
   `blockMaxMeters{230}`, with a comment on decision 9.
2. `GenerateCity`: before placing nodes, draw `size - 1` column gaps and then
   `size - 1` row gaps, each `random.UniformInt(blockMinMeters, blockMaxMeters)`.
   Node x is the sum of the column gaps before it (z: the row gaps). An edge's
   `lengthMeters` is the distance between its nodes. Keep every other draw in
   its order after these.
3. `ReviewStreets` (`Streets.cpp`): the grid's columns and rows are the
   distinct node x and z values. The side count for `maxGridSize` is the
   number of distinct x values. The new ring stands `gap` beyond the grid on
   every side, where `gap = state_.random.UniformInt(blockMinMeters, blockMaxMeters)`
   with `CityParams{}`'s range (one draw per ring). Ring nodes take the
   grid's own column x and row z values, plus the 4 ring corners. Edge
   lengths are distances. Keep everything else, the lots included.
4. Tests: `CityStreetTests` checks that every gap is in range and every
   edge's length is its nodes' distance, instead of fixed multiples.
   `TransitTests` line 48 uses `blockMaxMeters`.
**Tests:** add `CityStreets.BlocksDifferInSize`: a seed 1, 2000 robot city has
at least two different column gaps, all in range. Seed-dependent tests that
now fail: re-pick their seed with a sweep (guide, section 5). Never weaken an
expectation.
**Check:** build, ctest, the quick run (money adds up, metro trips not 0).
Also `--town --days 200 --quiet`: the town grows a ring (nodes grow).

### - [x] X3. The land: frontages, lots and a land map (land, new module) [REQ-165]
**Depends on:** X1a. **Save change:** no.
**Open:** `sim/include/mechapunk/sim/City.hpp` (`CityNode`, `CityEdge`, `NodeId`),
`sim/CMakeLists.txt`, `tests/CMakeLists.txt`, `scripts/context_budget.py` (the
module table).
**Do:** new `sim/include/mechapunk/sim/Land.hpp` and `sim/src/Land.cpp`
(namespace `mechapunk::sim`), with a header comment summing up decisions 3-6.
1. `struct Frontage { NodeId from; NodeId to; std::int32_t side{1}; std::uint32_t offset{}; bool operator==(const Frontage&) const = default; };`
   An unset frontage has `from == to`. Add `[[nodiscard]] bool IsSet() const { return from != to; }`.
2. `struct LandRect { std::int32_t x0{}, z0{}, x1{}, z1{}; }`: whole metres,
   half-open (`x0 <= x < x1`). `[[nodiscard]] bool Overlaps(const LandRect& a, const LandRect& b) noexcept;`
3. `[[nodiscard]] LandRect LotRect(const City& city, const Frontage& frontage, std::uint32_t width, std::uint32_t depth);`
   The edge must be axis-aligned; throw `std::invalid_argument` otherwise.
4. `[[nodiscard]] std::uint8_t FacingOf(const City& city, const Frontage& frontage);`
   The quarter turns of decision 6. The front faces the street, opposite the
   side's direction.
5. `[[nodiscard]] NodeId EntranceOf(const City& city, const Frontage& frontage, std::uint32_t width);`
   The end node nearer the middle of the lot along the street (`from` on a tie).
6. `class LandMap`: `explicit LandMap(const City& city)` covers the streets
   (decision 3); `void Take(const LandRect& rect)`; `[[nodiscard]] bool Fits(const LandRect& rect) const`
   is true when the rect overlaps no street and nothing taken. Index the
   rects in buckets of 64 m squares (`std::unordered_map` keyed by bucket x
   and z), so `Fits` checks only nearby rects.
7. `[[nodiscard]] std::optional<Frontage> FindFrontage(const City& city, const LandMap& land, NodeId near, std::uint32_t width, std::uint32_t depth, std::uint32_t reach, const std::function<bool(const CityEdge&)>& street = {});`
   - Edges touching `near` (in `City::edges` order, skipping those `street`
     rejects when it is set), side +1 then -1. Offsets go in 1 m steps from
     the end at `near` outward: up from 0 when `near` is `from`, down from
     `length - width` when it is `to`. The first that `Fits` wins.
   - If none fits, the same over nodes 1 to `reach` edge hops away
     (breadth first, nodes in id order at each hop).
   - Deterministic: no random draws.
8. Add both files to `sim/CMakeLists.txt` and a module `land` to
   `context_budget.py` and `docs/MODULES.md`.
**Tests:** new `tests/LandTests.cpp` (sim_tests) on a hand-made 3x3 city with
150 m gaps:
- a lot's rect stands 11 m from its street, on the right side;
- `FacingOf` gives all four values on the four sides of a block;
- `LandMap` refuses a rect in a street and in an intersection square;
- two lots found one after the other near one node don't overlap;
- a corner region claimed by one street's lot refuses the crossing street's
  lot there;
- `FindFrontage` returns nothing for a 200 m wide lot, and finds the same
  answer twice.
**Check:** build, ctest.

### - [x] X4. Buildings get a frontage (saves, generation, city-buildings, validation) [REQ-166]
**Depends on:** X2, X3. **Save change:** yes, v79 (guide, rule 3: fixture and tests).
**Open:** `City.hpp` (`struct Building`), `sim/src/CityInternal.hpp`,
`sim/src/City.cpp` (`rg -n "buildingsAt|PickNode|depotNode" sim/src/City.cpp`),
`sim/src/CityBuildings.cpp` (`rg -n "buildingsAt|lotWidth" sim/src/CityBuildings.cpp`),
`sim/src/Validation.cpp` (the buildings' checks), `Save.hpp`, `Land.hpp`.
If `generation` or `city-buildings` would go past 25k, first move whole
functions out (guide, section 1, step 7) in their own commit.
**Do:**
0. Fix from the X3 review: `LandMap::Index` and `Fits` already hold bucket
   coordinates (`rect.x0 / 64` ...) but pass them to `BucketOf`, which divides by
   64 again, so every rect lands in one 4 km bucket and `Fits` scans all of them.
   Make `BucketOf` pack the bucket coordinates it is given, with no division.
   Use floor division for the bucket coordinates (`std::floor`-like for
   negatives, e.g. `(x >= 0 ? x : x - 63) / 64`), so a bucket is 64 m on
   either side of 0. Commit this fix on its own first (LandTests must pass).
1. `Building`: add `Frontage frontage;` as the last field, with a comment.
   It is saved by reflection like the other fields.
2. `GenerateCity` builds a `LandMap land(city)` once the edges are laid, and
   passes it to every `Make*` next to `buildingsAt`.
   - After a building's lot is known, each one calls
     `FindFrontage(city, land, building.entrance, lotWidth, lotDepth, 2)`.
   - Found: set `frontage`, set `entrance = EntranceOf(...)`, and `land.Take`
     the rect.
   - Not found: count the node as full in `buildingsAt` and pick again, the
     way the code already picks another node when one is full.
   - `buildingsAt` and `City::lots` keep working as before.
3. Depots: the same, near the first station's node, with `reach 0` and
   `street` accepting only the edges along the line's axis (a row line's
   edges have equal z). Their corner stays reserved in `buildingsAt` as now.
4. `Validation`: every building with `frontage.IsSet()` stands on an edge of
   the city, and its `LotRect` overlaps no street and no other building's
   lot.
5. Save v79, oldest v79, `kGameVersion` 0.79.0, new fixture, old fixture
   removed (guide, rule 3).
**Tests:** `CityBuildings.EveryBuildingHasAFrontage` (seed 1, 2000 robots:
all set, no overlaps). The save tests round-trip a frontage.
**Check:** build, ctest, the quick run (money adds up, metro trips not 0).

### - [x] X5a. Construction raises buildings on free land (construction, construction-redevelopment) [REQ-167]
**Depends on:** X4. **Save change:** no.
**Open:** `sim/src/Construction.cpp` (`rg -n "lots|plot|entrance" sim/src/Construction.cpp`),
`sim/src/ConstructionRedevelopment.cpp`, `Land.hpp`. Construction is at 24.8k:
first move whole functions out (guide, section 1, step 7) in their own commit.
**Do:**
1. A building site placed on a plot's node first builds a `LandMap` of the
   city, taking every building's set frontage. It then calls
   `FindFrontage(city, land, node, lotWidth, lotDepth, 1)`.
   - Found: set the frontage and the entrance as in X4.
   - Not found: skip this plot and try the next one, as for a plot of the
     wrong zone.
2. Redevelopment: the new building keeps the old building's frontage when
   its lot fits on the land without the old lot. Otherwise
   `FindFrontage` near the old entrance, `reach 1`.
**Tests:** `ConstructionPlots.SitesStandOnFreeLand`: run a 2000 robot city 10
days; every site has a frontage and validation passes.
**Check:** build, ctest, the quick run.

### - [x] X5b1. One land map and the depot's frontage (land, depot-track) [REQ-167]
**Depends on:** X5a. **Save change:** no.
**Open:** `sim/include/mechapunk/sim/Land.hpp`, `sim/src/Land.cpp` (only to add), `sim/src/DepotTrack.cpp` lines
25-60 and 180-195, `sim/include/mechapunk/sim/TrackLaying.hpp` (`PlotCenterMm`'s declaration), and the
depot part of `GenerateCity` (`rg -n -B3 -A20 "FindFrontage" sim/src/City.cpp`).
**Do:**
1. `Land.hpp`/`.cpp`: `[[nodiscard]] LandMap LandOf(const City& city);`. The
   streets plus the `LotRect` of every building whose frontage is set.
2. `TrackLaying.hpp`/`DepotTrack.cpp`: `[[nodiscard]] std::optional<Frontage> DepotFrontageAt(const City& city, const LandMap& land, std::uint32_t line, NodeId node);`
   Move the `FindFrontage` call and its `alongLine` filter out of
   `GenerateCity` (City.cpp lines ~340-372) into it unchanged (the depot's lot,
   reach 0, only edges along the line's axis), and call it from
   `GenerateCity`. The `buildingsAt` check, `EntranceOf` and `Take` stay in
   `GenerateCity`. Generated cities must come out byte-identical: compare
   `--seed 1 --robots 2000 --days 1 --quiet` output before and after.
3. `PlotCenterMm`: if `building.frontage.IsSet()`, return the middle of its
   `LotRect` in mm; else the old corner rule.
4. In `Lay`, `half` = `building.lotWidth * 500.0` when the depot's frontage is
   set (a frontage lot's width runs along its street); else the old rule.
**Tests:** `DepotTrackTests` pass. Add `DepotTrack.ATrackReachesItsDepotsLot`:
in a generated city (seed 1, 2000 robots), every depot's track ends within
its `LotRect` (the last siding node).
**Check:** build, ctest, the quick run (metro trips not 0, money adds up).

### - [x] X5b2. Depots built later get a frontage (metro-authority) [REQ-167]
**Depends on:** X5b1. **Save change:** no.
**Open:** `sim/src/MetroAuthority.cpp` lines 105-175 (the depot loop), `Land.hpp`
(`LandOf`), `TrackLaying.hpp` (`DepotFrontageAt`).
**Do:** in the depot loop, a plot is a candidate only when
`DepotFrontageAt(state_.city, land, line, plot->node)` finds one, as well as
the checks it has. `land = LandOf(state_.city)` once before the loop; `Take`
the new depot's rect after it is placed. The new depot's `frontage` is set.
Its `entrance` stays the plot's node.
**Tests:** `MetroAuthority` tests pass. Add `MetroAuthority.ANewDepotHasAFrontage`
(a town grown until it opens a line: `--town` settings, run until a depot
stands; every depot's frontage is set).
**Check:** build, ctest, `--town --days 400 --quiet` (depots are built, metro runs).

### - [x] X6a1. Shapes learn four facings (view-core) [REQ-168]
**Depends on:** nothing. **Save change:** no. Nothing moves on screen.
**Open:** `app/CityView.hpp` (`struct BuildingShape`), `app/CityViewInternal.hpp`, `app/CityView.cpp`
(`rg -n "turned" app/CityView.cpp`).
**Do:**
1. `BuildingShape` gains `std::uint8_t facing{0}` (decision 6) next to
   `turned`. Where `CityView.cpp` sets `.turned = X`, also set
   `.facing = X ? 2 : 0`.
2. In `CityViewInternal.hpp`, three inline helpers, each with a comment:
   - `glm::vec3 ShapeToWorld(const CityView::BuildingShape& shape, glm::vec3 meters)`:
     `meters` rotated by `facing` quarter turns about +y (decision 6: a
     quarter turn maps +z to +x), times `kS`, plus `shape.center`. For facing 2
     this equals today's `turned` code (`-x, y, -z`).
   - `float ShapeYawDegrees(const CityView::BuildingShape& shape)`: `90.0F * facing`.
   - `glm::vec2 ShapeHalfExtentsXZ(const CityView::BuildingShape& shape)`:
     `{halfWidth, halfDepth}`, swapped for facing 1 and 3.
3. The reads of `turned` in `CityView.cpp` use the helpers.
**Tests:** none new. **Check:** build, ctest.

### - [x] X6a2. Massing, robots and statics use the facing (view-massing, view-robots) [REQ-168]
**Depends on:** X6a1. **Save change:** no. Nothing moves on screen.
**Open:** `app/CityViewInternal.hpp` (the helpers), and the reads:
`rg -n "turned|halfWidth|halfDepth" app/CityMassing.cpp app/CityRobots.cpp app/CityStatic.cpp app/CityRoutes.cpp app/CityInteriorsLights.cpp`.
**Do:** every read of `shape.turned` there uses `ShapeToWorld` or
`ShapeYawDegrees`. Every use of `halfWidth`/`halfDepth` as world x/z extents
uses `ShapeHalfExtentsXZ`. Plan-space uses (along the front, back from it)
stay.
**Tests:** none new. **Check:** build, ctest.

### - [x] X6a3. The cutaway uses the facing; `turned` goes (view-interiors) [REQ-168]
**Depends on:** X6a2. **Save change:** no. Nothing moves on screen.
**Open:** `app/CityInteriors.cpp` (`rg -n "turned|halfWidth|halfDepth|kFootprint" app/CityInteriors.cpp`),
`app/CityViewInternal.hpp`, `app/CityView.hpp`.
**Do:** as X6a2 for `CityInteriors.cpp`. Then remove `BuildingShape::turned`
and the `.turned =` lines. `rg -n "shape.turned|\.turned =" app` must find nothing
(units' `turned` stay, see "State so far").
**Tests:** none new. **Check:** build, ctest. The user looks in the game.

### - [x] X6b1. Buildings stand on their frontage in the view (view-core) [REQ-168]
**Depends on:** X5b2, X6a3. **Save change:** no.
**Open:** `app/CityView.cpp` (the constructor's building loop, `rg -n "usedSlots|LotOffset|kQuadrants" app/CityView.cpp`,
and the shape made for a new project, `rg -n "centerOnGround.z" app/CityView.cpp`), `Land.hpp`.
**Do:** for a building whose frontage is set: `center` = the middle of its
`LotRect` (metres times `kS`, on the ground), `facing` = `FacingOf`,
`halfWidth`/`halfDepth` = half its lot. Its neon sign and unit signs hang on
its front: use `ShapeToWorld` with the front at `+halfDepth` in plan metres.
A building without a frontage keeps the corner rule.
**Tests:** none new. **Check:** build, ctest.

### - [x] X6b2. Parks on free street front (view-core) [REQ-168]
**Depends on:** X6b1. **Save change:** no.
**Open:** `app/CityView.cpp` (`DrawParks`, `AddPark`'s signature), `Land.hpp`.
**Do:** replace the per-corner parks.
- On each side of each edge (edge index i, side +1 then -1), walk offsets in
  1 m steps.
- Every stretch of at least 16 m where a lot `LotRect(..., width, 16)` fits
  `LandOf(city_)` gets a park on that rect. Stretches are capped at 40 m;
  the next one starts after the cap.
- Each park's stream: `kDecorationStream + 1 + (i * 2 + (side > 0 ? 0 : 1)) * 4096 + offset`.
- Parks outside the grid's bounding box are skipped, as now.
**Tests:** none new. **Check:** build, ctest.

### - [x] X6b3. Depots drawn on their lot (view-metro) [REQ-168]
**Depends on:** X6b1. **Save change:** no.
**Open:** `app/CityDepots.cpp` lines 70-110 (`PlotCenter`, `kFootprint*`), `app/CityView.hpp` (the shapes map).
**Do:** a depot with a frontage is drawn from its shape (`shapes_`): centre,
facing, its lot's half sizes. `half` along the line is `lotWidth / 2`. Without
a frontage, the old rule.
**Tests:** none new. **Check:** build, ctest. The user looks in the game.

### - [x] X7a. Construction picks nodes by land (construction) [REQ-167]
**Depends on:** X6b3. **Save change:** no.
**Open:** `sim/src/Construction.cpp` lines 50-160 (`plotsInOrder`, `startSite`'s plot loop).
**Do:**
- Candidates are the nodes in the kind's zone (`Zoning::Allows`), nearest the
  middle first, then every node. The order is that of `plotsInOrder`, on
  nodes instead of plots.
- A node is taken when `FindFrontage(..., reach 0)` fits the lot.
- `City::lots` is still updated (the consumed plot erased when the node has
  one), but no longer chosen from.
**Tests:** `ConstructionPlots` tests pass. Re-pick seeds by sweep if one fails;
never weaken. **Check:** build, ctest, the quick run, `--town --days 400 --quiet`.

### - [x] X7b. More streets when the land runs out (streets)
**Depends on:** X7a. **Save change:** no.
**Open:** `sim/src/Streets.cpp` (`plotsFor` at lines 33-45, the ring's `gap`), `Land.hpp`, `tests/StreetsTests.cpp`.
**Do:**
- `plotsFor(kind)` counts the nodes of the kind's zone where a 24 x 24 lot
  fits (`FindFrontage` on `LandOf(city)`, reach 0), stopping at
  `freePlotsMin`.
- The ring's `gap` is at least the deepest lot standing outside the grid's
  bounding box plus 23 m.
- The ring still pushes its corner lots (X7c1 removes that).
**Tests:** `StreetsTests` pass. **Check:** build, ctest, `--town --days 400 --quiet` (rings are laid).

### - [x] X7c1. Demolition, redevelopment and depots stop using plots (construction-demolition, construction-redevelopment, metro-authority) [REQ-167]
**Depends on:** X7b. **Save change:** no.
**Open:** `sim/src/ConstructionDemolition.cpp` (`rg -n "lots|redevelopPlot|CityLot" sim/src/ConstructionDemolition.cpp`),
`sim/src/ConstructionRedevelopment.cpp` lines 60-150, `Construction.hpp` (`struct Redevelopment`), `World.hpp`
(`rg -n "CityLot" sim/include/mechapunk/sim/World.hpp`), `sim/src/MetroAuthority.cpp` lines 105-175.
**Do:**
1. Demolition no longer inserts a plot. `redevelopPlot` becomes the erased
   building's entrance node and frontage (`Redevelopment` holds `NodeId node`
   and `Frontage oldFrontage`, no `CityLot`).
2. Redevelopment stands the new building on `oldFrontage` or `FindFrontage`
   near `node` as now, and erases no plot.
3. MetroAuthority: candidate nodes are the nodes on the line's street
   (`OnLineStreet`) where `DepotTrackFits` and `DepotFrontageAt` succeed,
   nearest the first station. It erases no plot.
**Tests:** the redevelopment and depot tests pass (update ones that read `lots`).
**Check:** build, ctest, `--town --days 400 --quiet`.

### - [x] X7c2. Generation and construction without corner counts; entrances follow the frontage (generation, city-buildings, construction) [REQ-166]
**Depends on:** X7c1. **Save change:** no.
**Open:** `sim/src/CityBuildings.cpp` (`StandOnStreet` and its callers), `sim/src/CityInternal.hpp`, `sim/src/CityPlacement.cpp`,
`sim/src/City.cpp` (`rg -n "buildingsAt|lots|kCorners" sim/src/City.cpp sim/src/CityPlacement.cpp`), `sim/src/Construction.cpp`
(`rg -n "entrance|lots" sim/src/Construction.cpp`).
**Do:**
1. Remove `buildingsAt` and the corner cap: a node is full for generation
   when `FindFrontage(..., reach 0)` finds no room for the lot. Generation
   writes no `City::lots` (leave the field empty).
2. Every new building's `entrance` is `EntranceOf` its frontage: generation
   (as now), construction sites, redevelopment and later depots. Update the
   tests that pin `entrance == plot.node` to expect `EntranceOf`.
3. Construction no longer erases plots. X7a kept a node a candidate only
   while it held a free plot (`nodesInOrder` in Construction.cpp); drop that
   condition: every node in order is a candidate, and `FindFrontage(..., reach 0)`
   decides. Streets' ring trigger (X7b) already counts land, so growth still
   lays rings when the land runs out: check that `--town --days 400` still
   grows past 9 nodes and builds homes.
**Tests:** seeds re-picked by sweep where counts moved. **Check:** build, ctest, the quick run, `--town --days 400 --quiet`.

### - [x] X7c3. The corner type goes (city-streets, validation, streets, project-lists, view-core) [REQ-169]
**Depends on:** X7c2. **Save change:** the field goes, so the save changes, but the bump is X7c4: commit both on the same day, X7c4 right after.
**Open:** every hit of `rg -n "CityLot|\.lots\b|kCornersPerNode" sim app tests`, `sim/src/Validation.cpp` lines 140-205, `app/ProjectLists.hpp`/`.cpp` (`corner`).
**Do:**
- Remove `CityLot`, `City::lots`, `kCornersPerNode` and the free-plot check
  in validation. Validation fails a building without a frontage.
- `ProjectLot` drops `corner`.
- The view's corner fallbacks (X6b1, X6b3) and `PlotCenterMm`'s corner rule
  go.
- Tests that read `lots` count free land instead (`FindFrontage`) or are
  removed when they only checked plot bookkeeping.

The old fixture no longer loads after this; mark the fixture test skipped
until X7c4 replaces it.
**Tests:** ctest passes, apart from the fixture test skipped until X7c4.
**Check:** build, ctest.

### - [x] X7c4. Save v80 and blocks from 90 m (saves, generation) [REQ-164] [REQ-169]
**Depends on:** X7c3. **Save change:** yes, v80.
**Open:** `Save.hpp`, `tests/SaveFixtureTests.cpp`, `tests/fixtures/saves/README.md`, `docs/IMPLEMENTATION_GUIDE.md`
(`rg -n "fixtures/saves" docs/IMPLEMENTATION_GUIDE.md`), `City.hpp` (`CityParams`).
**Do:**
1. Save v80, oldest v80, game 0.80.0. New fixture with the README's seed (89).
   Unskip the fixture test.
2. Update the guide's fixture command to seed 8. Make the README's narrative
   numbers true for the new fixture (X4 left them stale).
3. `blockMinMeters` becomes 90.
**Tests:** ctest passes; seeds re-picked by sweep where the smaller blocks moved
counts. **Check:** build, ctest, the quick run.

### X8. Density measured in metres (2026-12-13, with the user)

The user's call: density is defined by real distance, not by blocks or
crossings. A generated city today builds on only about 13 % of its street
frontage (seeds 1-3, 300 to 10000 robots), so it looks empty; the old guess
`GridSizeFor` sized it at 3 buildings per crossing, and `Centrality` counts
rows and columns from the middle node, whatever the blocks measure. Lots are
also capped at the old corner's 32 m (`kLotCornerMeters`), so every building
looks 32 x 32.

Decisions:
- **D1. Centrality in metres.** 1 at the middle of the box round every node
  of the city, falling straight to 0 at half that box's diagonal, measured in
  metres. Uneven blocks and the rings a town lays count as they measure.
- **D2. Density is the share of street frontage built.**
  `CitySettings::builtFrontagePercent`, default 60: generation stops a city
  from building more than that share of its frontage. The frontage of an edge
  is both its sides, the street's length less 11 m at each end
  (`2 * max(0, length - 2 * kStreetHalfMeters)`); a building uses its lot
  width plus its margins (`lotWidth + 2 * kLotMarginMeters`).
- **D3. A city grows until its buildings fit.** No guess from crossings:
  generation tries a 4 x 4 grid and, whenever the land runs out (a building
  finds no frontage, or the built share would pass D2's), starts again from
  the same seed on a bigger grid. The next size is the current one times
  `sqrt(1 / progress)` (frontage grows with the square of the size), at
  least one more and at most double; `progress` is how much of the city was
  placed when the land ran out.
- **D4. Lots by style.** A lot is drawn within its style's own rules
  (`minWidth` to `maxWidth`, `minDepth` to `maxDepth`), with no 32 m corner
  cap. A lot already saved keeps its size (no save change).
- Not in X8: stations of a generated city still stand every
  `city.stationSpacing` nodes; construction's new sites still use
  centrality 0.5 for their lot. Later steps if the user asks.

Order: X8a, X8b, X8c1, X8c2, X8c3, X8d. X8b comes before X8d, so bigger lots
can never hang generation. Expect smaller cities after X8c3: tests about the
metro or commuting may then fail (on the 2026-12-13 try: TransitGrowth,
MetroAuthority.EachLineSavesItsOwnDepot, Transit.RidersPayAndBrokeRobotsWalk,
CityWorkplaces.AWorkplacesHeightIsTheLeastThatCovers). **Do not change those
tests and do not commit X8c3 if any fail**: stop, and list them with their
failure lines under "State so far" for the reviewer.

### - [x] X8a. Centrality in metres (city-buildings, construction-redevelopment) [REQ-170]
**Depends on:** X7c4. **Save change:** no.
**Open:** `sim/include/mechapunk/sim/City.hpp` (near `GenerateCity`), `sim/src/CityInternal.hpp`, `sim/src/CityPlacement.cpp`,
`tests/CityWorkplacesTests.cpp` (`rg -n "Centrality" tests/CityWorkplacesTests.cpp`),
and the callers only through `rg -n "Centrality\(|GridSizeOf|gridSize" sim/src/CityBuildings.cpp sim/src/ConstructionRedevelopment.cpp`.
**Do:**
1. Delete `double Centrality(NodeId node, std::uint32_t gridSize)` from
   `CityInternal.hpp` and declare in `City.hpp`, namespace `mechapunk::sim`
   (tests cannot include `sim/src` headers):
   `[[nodiscard]] double CentralityOf(const City& city, NodeId node);`,
   commented with D1.
2. Define it in `CityPlacement.cpp` (outside `city_build`, in `mechapunk::sim`): the box is the least and greatest `x` and `z` over
   `city.nodes`; `middle` its centre; `half` half its diagonal,
   `0.5 * sqrt(w*w + d*d)` in metres (doubles). Return 1.0 when `half` is 0,
   else `std::clamp(1.0 - distance(node, middle) / half, 0.0, 1.0)`, the node
   being `city.nodes[node.value]`. Drop `<numbers>` if it is no longer used.
3. `CityBuildings.cpp`: the calls become `CentralityOf(city, building.entrance)`
   or `CentralityOf(city, node)`; every `Make*` already has `const City& city`.
4. `ConstructionRedevelopment.cpp`: the two calls become
   `CentralityOf(state_.city, node)` and
   `CentralityOf(state_.city, candidate.entrance)`. Delete the
   `gridSize` locals and the anonymous `GridSizeOf` there once unused. If
   `rg -n "GridSizeOf" sim` still finds a declaration with no other user, delete it too.
5. `tests/CityWorkplacesTests.cpp` has its own copy of the old formula
   (`double Centrality(std::uint64_t node, std::uint32_t gridSize)`, line 42):
   delete it and call `sim::CentralityOf(city, sim::NodeId{...})` instead.
**Tests:** add to `tests/CityTests.cpp` `TEST(City, CentralityIsMeasuredInMetres)`:
a hand-made `sim::City` of 3 x 3 nodes at x = 0, 100, 400 and z = 0, 100, 400
(ids row-major) - the node at (100, 100) is not the middle in metres. Expect
`sim::CentralityOf(city, sim::NodeId{4})` (100, 100) to be about
`1 - hypot(100, 100) / (0.5 * hypot(400, 400))` (EXPECT_NEAR 1e-9), the corner
(400, 400) 0, and (0, 0) 0.
**Check:** build, `ctest -LE functional`, `python scripts/context_budget.py`.
The quick run may differ from before (regular grids keep their centrality,
uneven blocks do not).

### - [x] X8b. Generation gives up when the land runs out (city-buildings) [REQ-171]
**Depends on:** X8a. **Save change:** no.
**Open:** `sim/src/CityInternal.hpp`, `sim/src/CityBuildings.cpp` (`rg -n "for \(;;\)" sim/src/CityBuildings.cpp`).
**Do:**
1. In `CityInternal.hpp` add `struct OutOfLand {};` with a comment: thrown
   by a `Make*` whose building finds no land; `GenerateCity` catches it (X8c3).
2. In `CityBuildings.cpp` add `constexpr std::uint32_t kPicksPerBuilding = 200;`.
   Each `for (;;)` loop that picks a corner and calls `StandOnStreet`
   (MakeHabitat, MakeWorkplace, MakeVenueBuilding) becomes
   `for (std::uint32_t pick = 0;; ++pick)` with, before the draw,
   `if (pick == kPicksPerBuilding) { throw OutOfLand{}; }`. Every draw stays as
   it was, so cities that fit are unchanged.
3. Update the comments that said another corner is picked "until".
**Tests:** `tests/CityTests.cpp` `TEST(City, ACityTooSmallForItsBuildingsThrows)`:
`sim::Pcg32 random = sim::Pcg32::FromSeed(1)`,
`sim::EntityIdAllocator ids`, `EXPECT_ANY_THROW(sim::GenerateCity({.gridSize = 2, .residents = 3000}, random, ids))`
(designated initializers in `CityParams`'s field order)
- today that call never returns.
**Check:** build, `ctest -LE functional`, budget, and the quick run is
byte-identical to before the step (`--seed 1 --robots 2000 --days 6 --quiet`).

### - [x] X8c1. The frontage of a city (land) [REQ-171]
**Depends on:** X8b. **Save change:** no.
**Open:** `sim/include/mechapunk/sim/Land.hpp`, `sim/src/Land.cpp`, `tests/LandTests.cpp`.
**Do:** add `[[nodiscard]] std::uint64_t FrontageMeters(const City& city);` to
`Land.hpp` (after `LandOf`), commented with D2: the sum over `city.edges`
of `2 * max(0, lengthMeters - 2 * kStreetHalfMeters)`. Implement in `Land.cpp`.
**Tests:** `TEST(Land, FrontageIsBothSidesOfEveryStreetLessTheCrossings)`:
a city of 3 nodes in a row 100 m and 15 m apart with two edges (lengths 100
and 15) gives `2 * 78 + 0 = 156`.
**Check:** build, `ctest -LE functional`, budget.

### - [x] X8c2. The density setting (settings) [REQ-171]
**Depends on:** X8c1. **Save change:** no (settings are listed once in `Settings.cpp`
with the `MECHAPUNK_SETTING` macro, which saving and range checks read).
**Open:** `sim/include/mechapunk/sim/Settings.hpp` (`struct CitySettings`), `sim/src/Settings.cpp`, `tests/SettingsTests.cpp`.
**Do:** add `std::int64_t builtFrontagePercent{60};` to `CitySettings` after
`marketHomesPercent`, commented with D2, and in `Settings.cpp`
`MECHAPUNK_SETTING(city, builtFrontagePercent, 5, 95),` after the
`marketHomesPercent` line. Nothing reads it yet.
**Tests:** `Settings.EveryNameIsKnownAndRangeChecked` covers it; run it.
**Check:** build, `ctest -LE functional`, budget; quick run byte-identical.

### - [x] X8c3. A city grows until its buildings fit (generation) [REQ-171]
**Depends on:** X8c2. **Save change:** no.
**Open:** `sim/src/City.cpp`, `sim/include/mechapunk/sim/City.hpp` (`CityParams`,
the comment over `GenerateCity`), `tests/CityTests.cpp`.
**Do:**
1. Delete `GridSizeFor` and its `kBuildingsPerNode`.
2. Move the body of `GenerateCity` into
   `City GenerateAt(const CityParams& params, Pcg32& random, EntityIdAllocator& ids, double& progress)`
   in the anonymous namespace; `params.gridSize` is set on entry. Inside it:
   - after the edges are laid: `const std::uint64_t frontage = FrontageMeters(city);`
     and `std::uint64_t built = 0;`;
   - after every building pushed by the habitat loop, the workplace loop and
     the venue loop: `built += lotWidth + 2 * kLotMarginMeters`, and when the
     city is not a seed town and `built * 100 > builtFrontagePercent * frontage`,
     `throw OutOfLand{}`;
   - after every habitat and workplace pushed: `progress = (min(dormBeds, residents)
     + min(marketBeds, marketGoal) + min(jobs, residents)) / (residents + marketGoal + residents)`
     as a double (0 when the denominator is 0).
3. `GenerateCity`: a seed town, or `requested.gridSize != 0`, calls `GenerateAt`
   once; an `OutOfLand` from it becomes
   `std::runtime_error(std::format("{} residents do not fit a {}x{} grid", ...))`.
   Otherwise, from `n = 4`: copy `random` and `ids`, call `GenerateAt` with the
   copies and `gridSize = n`; on success assign the copies back and return the
   city; on `OutOfLand`, `n = clamp(ceil(n * sqrt(1 / max(progress, 0.05))), n + 1, 2 * n)`
   and try again; past `n = 256` throw `std::runtime_error`.
4. Rewrite the comment over `GenerateCity` in `City.hpp` (it still speaks of
   four corners per intersection) with D2 and D3.
**Tests:** `tests/CityTests.cpp`:
- `TEST(City, BuildsNoMoreThanItsShareOfFrontage)`: seeds 1 to 5, 3000
  robots, default settings: the sum of `lotWidth + 2 * kLotMarginMeters` over
  buildings with a set frontage is at most 60 % of `FrontageMeters`.
- `TEST(City, ADenserCityIsSmaller)`: seed 1, 3000 robots, with
  `builtFrontagePercent` 60 has fewer nodes than with 15.
**Check:** build, `ctest -LE functional` (see the warning above X8a: stop on
failures, do not commit), budget, quick run (it will differ: report its
`homes:` and `economy:` lines and the number of nodes printed by a 3000-robot city).

### - [x] X8d. Lots by style (game-kit, validation) [REQ-172]
**Depends on:** X8c3. **Save change:** no.
**Open:** `sim/include/mechapunk/sim/architect/BuildingPlan.hpp`,
`sim/src/architect/BuildingPlan.cpp` (`LotFor`), `tests/BuildingPlanTests.cpp` (`rg -n "kLotCornerMeters" tests`),
`sim/src/Validation.cpp` (`rg -n "kLotCornerMeters" sim/src/Validation.cpp`), `tests/CityVenueStyleTests.cpp`.
**Do:**
1. `LotFor`: `most` is the style's own `maxWidth`/`maxDepth` for every style
   (never below `least`); the `venue` special case and the corner go.
   Delete `kLotCornerMeters`; rewrite `LotFor`'s comment (D4).
2. Validation: a building's lot lies within its style's `[min, max]` each way
   (the check at the `kLotCornerMeters` lines).
3. The tests that compare with `kLotCornerMeters` compare with the rules' max.
**Tests:** `BuildingPlanTests`: over ids 1 to 200 and centralities 0 and 1,
some apartment-slab lot is wider than 32 m.
**Check:** build, `ctest -LE functional`, budget, quick run (report the lines
as in X8c3).

**Follow-up (2026-12-19):** the concrete looked like one solid colour at city distances: Poly Haven's concrete_wall_008 has only thin formwork seams and tie holes, which average away when minified to a facade's on-screen size (lightness stddev ~1.6/255 at 64 px). `scripts/make_concrete_mottle.py` composites a seeded, seamless large-scale mottle (broad stains, mid patches, fine grain) onto the pristine scan's diffuse lightness - a touch warm where lighter, cool where darker - and its arm roughness, so walls and the land read as weathered concrete at any distance (stddev 4.9 at 64 px) while the scan's seams stay close up. The script is rerunnable: it refetches the pristine scan by md5 when the local file is already mottled.
