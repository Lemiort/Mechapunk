# Task X: streets with buildings along them

Status: planned 2026-12-12, not started. Save version at the start: 78.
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

## Steps

Each step: build, ctest, the step's check, then commit and push to master with
the step ticked. Steps run one at a time, in order.

### - [x] X1a. Street width constants; depot plot offsets follow (depot-track)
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

### - [x] X1b. Wider streets in the view (view-core, view-metro)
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

### - [x] X2. Blocks of different sizes (generation, streets)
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

### - [x] X3. The land: frontages, lots and a land map (land, new module)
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

### - [x] X4. Buildings get a frontage (saves, generation, city-buildings, validation)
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

### - [ ] X5a. Construction raises buildings on free land (construction, construction-redevelopment)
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

### - [ ] X5b. Depots on their street's land (metro-authority, depot-track)
**Depends on:** X4. **Save change:** no.
**Open:** `sim/src/MetroAuthority.cpp` (`rg -n "lots|DepotTrackFits" sim/src/MetroAuthority.cpp`),
`sim/src/DepotTrack.cpp` (`PlotCenterMm`, `DepotTrackFits`), `Land.hpp`.
**Do:**
1. A new depot takes the frontage that X4 gives generation's depots (the
   first station's node, the line's axis), on a `LandMap` of the city.
   `DepotTrackFits` is still asked.
2. `PlotCenterMm`: when the building's frontage is set, the middle of its
   `LotRect` in mm. Otherwise the old corner rule.
3. In `Lay`, `half` (the depot's half length along the line) is half the
   building's `lotWidth` in mm when its frontage is set: a frontage lot's
   width always runs along its street. Otherwise the old footprint rule.
**Tests:** `DepotTrackTests` pass. Add one: in a city grown 30 days with a
metro, every depot's track reaches its depot's lot.
**Check:** build, ctest, the quick run, and `--town --days 400 --quiet`
(depots get built).

### - [ ] X6a. Shapes face four ways (view-core, view-massing, view-interiors, view-robots)
**Depends on:** nothing. **Save change:** no. A pure refactor: nothing moves on screen.
**Open:** `app/CityView.hpp` (`struct BuildingShape`), `app/CityViewInternal.hpp`, and
the uses: `rg -n "\.turned|halfWidth|halfDepth" app/CityView.cpp app/CityMassing.cpp app/CityInteriors.cpp app/CityRobots.cpp app/CityRoutes.cpp app/CityInteriorsLights.cpp`.
**Do:**
1. `BuildingShape::turned` becomes `std::uint8_t facing{0}` (decision 6).
   `halfWidth` and `halfDepth` stay in the building's own frame (along its
   front, back from it).
2. In `CityViewInternal.hpp`, three helpers used everywhere `turned` was read:
   - `glm::vec3 ShapeToWorld(const BuildingShape&, glm::vec3 meters)`: plan
     metres rotated by `facing` quarter turns, times `kS`, plus `center`;
   - `float ShapeYawDegrees(const BuildingShape&)`: `90 * facing`;
   - `glm::vec2 ShapeHalfExtentsXZ(const BuildingShape&)`: the half sizes on
     the world axes (swapped for facing 1 and 3), for pick boxes and batches.
3. Where the code wrote `turned = X`, write `facing = X ? 2 : 0`.
**Tests:** none new. **Check:** build, ctest. Also confirm nothing moved:
`--gtest_filter=*Dump*` outputs, if any, are unchanged. The user looks in
the game.

### - [ ] X6b. The view stands buildings on their frontage (view-core)
**Depends on:** X5a, X5b, X6a. **Save change:** no.
**Open:** `app/CityView.cpp` (the constructor's building loop, `DrawParks`, and
the project shapes near line 420: `rg -n "kQuadrants|LotOffset|usedSlots" app/CityView.cpp`),
`app/CityDepots.cpp` (`rg -n "kFootprint" app/CityDepots.cpp`), `Land.hpp`.
**Do:**
1. A building with a set frontage: `center` is the middle of its `LotRect`,
   `facing` is `FacingOf`, and the half sizes are half its lot. A building
   without one keeps the corner rule.
2. Parks: on each side of each edge, walk the frontage in 1 m steps. Every
   free stretch of at least 16 m where a 16 m deep rect `Fits` the land
   (all buildings taken) gets a park on that rect. Cap at 40 m long and
   start the next one after it. Seed each park's stream from the edge
   index, the side and the offset.
3. Depots are drawn on their lot (`CityDepots.cpp` reads the shape, not
   `kFootprint*`).
**Tests:** none new. **Check:** build, ctest. The user looks in the game.

### - [ ] X7a. Construction picks land, not corners (construction-plots)
**Depends on:** X6b. **Save change:** no.
**Open:** `sim/src/Construction.cpp` (the plot choice: `rg -n "lots" sim/src/Construction.cpp`),
`sim/src/ConstructionDemolition.cpp` (`rg -n "lots|redevelopPlot" sim/src/ConstructionDemolition.cpp`), `Land.hpp`.
**Do:**
1. Candidate nodes are every node in the kind's zone (`Zoning::Allows`), in
   the order the plots were (by node id). A node is a candidate when
   `FindFrontage(..., reach 0)` finds room for the building's lot.
2. `City::lots` is still written where it was, but nothing in construction
   reads it.
**Tests:** `ConstructionPlots` tests pass (re-pick seeds by sweep if one fails;
never weaken). **Check:** build, ctest, the quick run, `--town --days 400 --quiet`.

### - [ ] X7b. More streets when the land runs out (streets)
**Depends on:** X7a. **Save change:** no.
**Open:** `sim/src/Streets.cpp`, `Land.hpp`, `tests/StreetsTests.cpp`.
**Do:** `plotsFor(kind)` counts the nodes of the kind's zone where a 24 x 24
m lot fits (`FindFrontage`, `reach 0`), stopping at `freePlotsMin`. A ring is
laid when either count is below `freePlotsMin`, as now. A new ring keeps
clear of buildings standing outside the grid: `gap` is at least the
deepest such lot plus 22 m plus 1 m.
**Tests:** `StreetsTests` pass (a ring is laid when a town fills up).
**Check:** build, ctest, `--town --days 400 --quiet` (rings are laid).

### - [ ] X7c. The corners go (saves, generation, validation, project-lists)
**Depends on:** X7b. **Save change:** yes, v80.
**Open:** `City.hpp`, `sim/src/City.cpp` (`rg -n "lots|buildingsAt|kCorners" sim/src/City.cpp sim/src/CityBuildings.cpp sim/src/CityInternal.hpp`),
`sim/src/Validation.cpp` (the free plots' check), `app/ProjectLists.cpp`,
and every other hit of `rg -n "CityLot|\.lots\b|kCornersPerNode|PlotCenterMm" sim app tests`.
**Do:**
1. Remove `CityLot`, `City::lots` and `kCornersPerNode`, and generation's
   `buildingsAt`. A node is full for generation when `FindFrontage`
   (`reach 0`) finds no room for the building's lot.
2. Every building must have a frontage: validation fails one without.
3. Remove the old corner rule in `PlotCenterMm` and in the view (X6b's
   fallback).
4. `CityParams::blockMinMeters` becomes 90.
5. Save v80, oldest v80, fixture. Since X4 the fixture is made with seed 89
   (README table): update the guide's fixture command (section on rule 3) to
   that seed, and make the README's narrative numbers (robots, items, counts it
   quotes) true for the new fixture: X4 left them stale.
**Tests:** fix the tests that used lots; seeds re-picked by sweep where a
count moved. **Check:** build, ctest, the quick run.

### - [ ] X8. A city sized for its frontage (generation)
**Depends on:** X7c. **Save change:** no.
**Open:** `sim/src/City.cpp` (`GridSizeFor`).
**Do:** `kBuildingsPerNode` (3.0, from the corner rule) becomes
`0.5 * 4.0 * (mean block - 22) / 40.0`, where the mean block is the mean of
`CityParams{}`'s range. That is half of the frontage a node's two edges have
on both sides, at about 40 m per building.
**Tests:** seed-dependent tests re-picked by sweep. **Check:** build, ctest, the
quick run, and the long run `--seed 1 --robots 10000 --days 40 --quiet`.
Write down in this file the day-40 `homes:` and `economy:` lines, and the
node count before and after.
