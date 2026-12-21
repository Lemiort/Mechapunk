# Task S6: the inside of a building is the lab's

Part of task S (`docs/tasks/S-kit-in-game.md`). After S5 the sim's rooms are
the architect's units (`Room::unit`). The opened building now shows the
lab's cutaway, and robots stand at its furniture and walk its corridors,
stairs and lifts. Walls, doors and furniture are **not** pickable; rooms
(units) are, as now.

Every step has: **Module**, **Depends on**, **Save change**, **Open** (the
only files to read in full; `rg` for parts of big files), **Do**, **Tests**,
**Check**. Read `docs/IMPLEMENTATION_GUIDE.md` first (build, checks, rules,
how to make room in a module). One step, one commit; tick it in this file.

## Dry-run decisions (2026-12-09)

The cutaway draws the plan, and the plan a floor's rooms were cut from must
be reproducible from the save: `Room::unit` is an index into that plan's
units, and if the view re-plans with different params the index points at
another unit, so the furniture and the robots of S6c-S6d would stand in the
wrong home. The recon of the three reads (the S4/S5b/S5c decisions above):

- A generated habitat's plan reads `HabitatPlanParams(building,
kHabitatDemand{40,30,20,10})` at the building's final height
  (CityBuildings.cpp `MakeHabitat`); a raised site's reads
  `HabitatPlanParams` at the target height with `World::HomeDemand()` read
  fresh each night (Construction.cpp `raiseFloor`). The demand drives the
  knapsack (`Architect::Homes`: `copies = min(remaining[type], ...)`, the
  values by type): a different demand cuts different units in a different
  order, so the saved `unit` indexes follow it.
- A workplace's plan reads `WorkplacePlanParams(building)` - no demand - at
  the target height, which is constant while the site rises and equals the
  building's floors once it stands. Reproducible from the save.
- A dormitory's plan ignores the demand; its read is forced by the
  building's name (`IsDormitorySite`, the `kDormitoryPrefix`). Reproducible.

So the one input the save does not carry is **the demand a raised
non-dormitory habitat's floor read the night it rose**. It varies with the
let share, and no save keeps the let share of a past night. The old step
text's "Save change: no" was wrong. The choices, in order:

1. Raise reads the fixed `kHabitatDemand` instead of `HomeDemand()` -
   rejected: it unwinds the S4/S5b design (the market steers what a new
   habitat cuts - "a class robots live in keeps being built while an empty
   one waits") and changes the city, so a 40-day balance run and reseeds
   for a view task.
2. The project freezes the demand at its start and every night reads it -
   rejected: the same behaviour change, milder.
3. The view re-plans with a fixed demand and guards the mismatch (skip the
   furniture of a room whose unit does not map) - rejected: every raised
   habitat's furniture and robots drift out of their rooms; the tests would
   pass while the feature is quietly wrong.
4. **Chosen:** `raiseFloor` records the demand its floor's plan read on the
   building - floor to demand per raised floor - and the view re-plans with
   what the save says. No simulation behaviour changes: the rooms are cut
   exactly as today, so the quick run's numbers must reproduce the S5c
   record exactly (a determinism check, not a balance one). The save format
   changes: version 72 to 73, the fixture regenerated. The city is
   unchanged, so minute 28440 still stands - the step verifies a robot
   walks at it.

The view needs two names the sim keeps to itself: `kHabitatDemand` (an
anonymous-namespace constant of CityBuildings.cpp) and `IsDormitorySite`
(sim/src/ConstructionRules.hpp). S6a exposes both in a public architect
header; the definitions stay where they are. `Clamped` (KitPlan.hpp),
`HabitatInteriorStyle`, `HabitatPlanParams` and `WorkplacePlanParams`
(PlanRooms.hpp) are already public.

Re-planning runs per floor's demand: a raised building's floors read
different demands on different nights, and one read's `remaining` runs
across the floors of that read, so a floor's units follow the read it was
cut from. The view re-plans per distinct demand (cached while the building
is open) and reads each floor off its read; a generated building re-plans
once with `kHabitatDemand`. `PlanInterior` draws no randomness (the
architect is a deterministic knapsack), so the same params give the same
plan on every machine (rule 1).

The old S6a's "`PlanInterior`/`PlanWorkInterior` of `PlanParamsOf(building)`
with `interiors` on" was naive twice over: `PlanParamsOf` sets
`interiors = false` and maps the style with `PlanStyleOf`, which is not the
read the rooms were cut from (a skyscraper habitat reads the point tower's
interior, a dormitory the lab's dorm). The step below says the reads.

## Steps

### - [x] S6a. What the plan was cut with is saved (construction) [REQ-133]

**Depends on:** S5c. **Save change:** yes - 72 to 73.
**Open:** `sim/src/Construction.cpp` (rg -n "raiseFloor|HomeDemand" for the
habitat branch), `sim/include/mechapunk/sim/City.hpp` (`Building`),
`sim/src/Save.cpp` (rg -n "Building" for the building's fields),
`sim/include/mechapunk/sim/Save.hpp`, `tests/ConstructionTests.cpp` (rg -n
"raise|HabitatPlanParams"), `tests/SaveTests.cpp`,
`tests/SaveFixtureTests.cpp`, `tests/fixtures/saves/README.md`.
**Do:**

1. `Building` gains the demands its construction-raised floors' plans read:
   a sorted list of floor to demand (`std::array<std::uint16_t, 4>`), empty
   for a generated building. `raiseFloor`'s habitat branch appends the
   floor and the `HomeDemand()` its `HabitatPlanParams` read that night -
   the very array the plan was cut with, recorded before the rooms are
   pushed. A workplace records nothing (its plan reads no demand); a
   dormitory records like any habitat (its plan ignores the demand, and the
   view's read is uniform).
2. Expose `kHabitatDemand` and `IsDormitorySite` in a public architect
   header the view can include; the definitions stay where they are.
3. Save bump (rule 3): `kCurrentSaveVersion` and
   `kOldestSupportedSaveVersion` to 73, `kGameVersion` "0.73.0", the
   fixture `v72-city.json` becomes `v73-city.json` (regenerate with the
   standing command line: seed 33, 100 robots, minute 28440 - the city is
   unchanged, so the minute still stands; verify at least one robot walks
   at it), the README's version note, and every test that names the version
   or the fixture path.
   **Tests:** a raise test: a site's raised floors record their nights'
   demands, equal to the `HomeDemand()` the raise read (recount it in the
   test); a save round-trip keeps the list; the fixture tests load v73. No
   assertion deleted or weakened.
   **Check:** build, ctest; the quick run
   `--seed 1 --robots 2000 --days 6 --quiet` reproduces the S5c Day 6 record
   exactly (9794 walks, 10 late, 161064 earned, 107472 spent, 18471 rent,
   money 984721) - the simulation does not change, so neither do its numbers.

### - [x] S6b. The cutaway draws the plan (view-interiors) [REQ-134] [REQ-135]

**Depends on:** S6a. **Save change:** no.
**Open:** `app/CityInteriors.cpp` (`SubmitInterior`, `PlanOf`, the
`roomTiles_` loop), `app/LabInterior.hpp`, `app/KitLook.hpp` (`LookOf`,
already used by CityMassing.cpp), `app/BuildingKit.cpp`
(`GenerateBuilding`'s interior path), `app/BuildingLab.cpp`
(rg -n "kCutHeight|cutaway_" for how the lab cuts);
`sim/include/mechapunk/sim/architect/PlanRooms.hpp` (`HabitatPlanParams`,
`WorkplacePlanParams`, `kHabitatDemand`, `IsDormitorySite`, `ClassOf`),
`sim/include/mechapunk/sim/City.hpp` (`Building::floorDemand`),
`sim/src/Construction.cpp` (rg -n "raiseFloor" for the read the view
mirrors).
**Do:**

1. When a building is opened, re-plan its interior the way the sim cut it,
   once per opened building and cached while it stays open:
   - the height: the building at its target height - a copy at `floors +
daysLeft` while its project stands (`WorldFrame::projects`,
     `IsUnderConstruction`), at `floors` once it does not - since the
     params read the floors. The height is invariant through the build
     (`floors + daysLeft` never moves: a night adds one floor and drops
     one day, `raiseFloor`), so the re-plan stands at the very height the
     cut read. It must be exact: the knapsack gives the top floor's homes
     a value bonus (`top_ && type >= 2`, LabInteriorPlan.cpp:120, `top_`
     is `floor + 1 == rects.size()`), and `remaining` starts from
     `params.demand` per read and runs down the floors - a read at
     another height or with another demand cuts other homes;
   - a habitat: `HabitatPlanParams(target, demand)` where `demand` is the
     building's recorded demand for the floor being drawn
     (`Building::floorDemand`: a `FloorDemand` of the floor and the four
     shares, sorted by floor, empty for a generated building) or
     `sim::city_build::kHabitatDemand` (a generated one); a dormitory
     (`sim::construction::IsDormitorySite`) forces `LabStyle::Dorm` and
     `Clamped` the way `raiseFloor` does (Construction.cpp:183-186);
     re-plan per distinct demand and read each floor's units off its read;
   - a workplace: `WorkplacePlanParams(target)` - the copy at the target
     height, no demand;
   - the pieces: `BuildInterior(params, PlanInterior(params), pieces)` -
     it furnishes when `params.ornaments` is on, which `DefaultsOf`
     leaves on (KitPlan.hpp:169); `interiors` is `GenerateBuilding`'s
     flag, not `BuildInterior`'s. Shift the pieces by the lot's
     half-extents the way `GenerateBuilding` centres them
     (BuildingKit.cpp:27-30).
     No store override: the sim gives its stores their kinds in order
     (`kStoreOrder`, CityBuildings.cpp:200-213), so a room's kind need not
     match its unit's plan kind - the plan is drawn as it cut it and each
     unit is furnished by its plan kind. A raised site keeps its ground
     floor for its office alone (Construction.cpp:191-192), so its ground
     floor has no store rooms; a generated habitat's shopfront units are
     its stores' rooms, the units no store took standing `VacantStore`
     (CityBuildings.cpp:216-223).
2. Draw the pieces as the lab cuts them: floors under the open one whole,
   the open one cut at 1.3 m above its slab with its furniture whole,
   nothing above (BuildingLab.cpp's `Regenerate`: `cut = open *
floorHeight + slabThickness + kCutHeight`); through `LookOf` and the
   city's materials; one set of batches per opened building and floor,
   dropped when it closes. The pieces replace the old plan's wall boxes
   and props in the drawing; the massing walls, the slab, the lamps, the
   elevator cars and the robots standing stay as they are until their
   steps (S6c-S6e).
3. Room tiles for picking are the units' rectangles: every room saves its
   unit (`Room::unit` - `RoomsOfPlan` for the homes, CityBuildings.cpp's
   store loop for the stores), and the re-planned floor's units give the
   rectangles.
   **Tests:** a layout test: the open floor's pieces stay at or under the
   cut, its furniture whole; every room of the floor has a tile inside its
   unit; and the alignment: every saved home room's `unit` indexes its
   floor's re-planned units with `ClassOf(unit.kind)` the room's class, and
   every saved store room's `unit` indexes the re-planned ground floor's
   units with `IsShop(unit.kind)` - the alignment S6c's robots stand on.
   **Check:** build, ctest; the user looks in the game.

### - [x] S6c. Robots at the furniture (view-robots) [REQ-136]

**Depends on:** S6b. **Save change:** no.
**Open:** `app/CityRobots.cpp` (`AssignSpots`), `app/Interior.hpp`
(`Spot`, `RoomPlan`), `app/LabInterior.hpp`, `app/BuildingKit.hpp`
(`Ornament`, `KitPiece`, `ModelSizeOf`), `app/Props.hpp` (`Pose`);
`rg -n "room.spots|SpotFor|homeWalk" app/CityInteriors.cpp` for the
drawing that consumes the spots and `rg -n "FurnishInterior"
app/LabInteriorRooms.cpp` for the per-unit furnish.
**Do:** a room's spots come from its unit's furniture pieces, collected
as the unit is furnished (`FurnishInterior` furnishes unit by unit;
`KitPiece::index` is a mesh-variant hash, not the unit index - do not use
it to map pieces to rooms):

- `Bed`, `BedSingle`, `HospitalBed` lying on the bed; `Sofa`, `Chair`,
  `Stool`, `SeatRow`, `CafeTable` (a chair's place beside it), `Bench`
  sitting; `Desk`, `Workbench`, `Machine` working - `Pose::Standing` at
  the piece, as the old workplace spots stood (there is no working pose,
  Props.hpp:102); `ShopCounter`, `BarCounter`, `FoodCounter` staff
  standing behind it (the room's `staffSpots`).
- The spot stands at the piece: its box, `y` from `ModelSizeOf`'s lift
  and height (a lying robot on the bed's top, a sitting one on the
  seat), yaw from the piece's `facing` (a quarter turn: 0 +z, 1 +x,
  2 -z, 3 -x, BuildingKit.hpp:126-128).
- `approach` feeds `homeWalk` (an apartment's bed-and-sofa walk,
  CityInteriors.cpp) and the old `WayOut` (Interior.cpp) until S6d
  replaces it - the furniture spots must fill it so both keep working (a
  home's runs from the unit's door, `LabUnit::doorX` with its door wall,
  LabPlan.hpp:155, to the piece).
- An apartment's first spot is the bed and the second the sofa
  (Interior.hpp's note; `homeWalk` reads indices 0 and 1) - keep that
  order.
- A room with fewer spots than robots stands the rest in its free floor,
  0.6 m apart.
  `AssignSpots` keeps its shape (kept spots, the favourite hash, the staff
  range); so does the drawing loop.
  **Tests:** every spot of a furnished home lies inside its unit and
  outside every wall; residents asleep stand on beds.
  **Check:** build, ctest; the user looks.

### - [x] S6d. Ways through the plan (view-routes, floor-plans) [REQ-137]

**Depends on:** S6c. **Save change:** no.
**Open:** `app/Interior.cpp` (`WayToCore`, `Flights`, `ElevatorDoor`,
`WayOut` at :51-130 — the contract to reproduce over the plan, with the
old constants at :35-42), `app/CityRobots.cpp` (`WaysOf` :40-92),
`app/RouteWalks.hpp` (the `RouteWalks` comment :208-216, `LandingOf`
:243-254), `app/LabInteriorWalls.cpp` (`LayOut` :85-129 — where the
plan's real openings are cut), `sim/include/mechapunk/sim/architect/LabPlan.hpp`
(`LabUnit` :142-164, `LabFrame` :168-181, `LabFloorPlan` :183-201,
`Stair`/`StairOf` :229-244).
**Do:** a new `app/PlanWays.cpp` (with a small header; the floor-plans
module is near its budget — give it to the module that fits and update
`docs/MODULES.md`) with the three functions over the plan:

- A way runs from the spot, through the unit's door and the floor's
  openings to the core, down the stair floor by floor to the lobby, and
  out to the pavement. The plan cuts its openings for real
  (LabInteriorWalls.cpp `LayOut`): a unit's door is `doorX` ± half
  `kDoorWidth` in its `doorOnPlusZ` wall (with `turned`, the unit's x and
  z swap — `LabUnit` :155-161, `FrameOf`/`DoorU` :168-181); the corridor
  stands open to the core's hall at `coreMiddle ± 1.2` (:102-108); the
  Lobby unit is open to the corridor whole (:111-112); **shops open on
  the street** (:113-114 — no corridor wall in front, so a ground shop's
  way leaves through its own street frontage, as the old `streetDoor`
  way left through its door, Interior.cpp:64-65,114-117); a floor whose
  core is under 1 m wide has no stair at all (:87-88). Deck access
  (Gallery, `plan.corridor = false`, LabInteriorPlan.cpp:470,495): the
  units open on the deck, which is the way to the core.
- The stair is `StairOf(params, interior)` (LabInteriorPlan.cpp:537-571):
  two flights, a half landing east of the run, the same on every floor —
  the way down takes the landing at each floor, each flight, the half
  landing, in the order the old `Flights` does (Interior.cpp:73-98), and
  its geometry is `Stair`'s x0/run/band/z1/z2 with `flipped`.
- The pavement: the street face is +z in lot space (`ToWorld` flips x and
  z for a turned building, CityInteriors.cpp:50-58; the old ways left at
  z = +kHalfDepth + 0.8, Interior.cpp:37) — the way's last point stands
  just outside the plan's `inside` rect at +z, `outside` true, floor 0.
- Lift doors at the plan's shafts, east end of the core (LabInteriorWalls.cpp
  `Core` :363-380: shafts from `core.x1 - 0.2`, `kShaft` wide, doors toward
  the hall at `middle ± 0.55`). Note the counts can differ: the sim's
  `CarsOf` gives 2 cars past 10 floors (Elevators.cpp:77-82) while the
  plan gives 2 shafts past 6 floors and not a dorm (LabInteriorPlan.cpp:473,
  workplaces LabInteriorWork.cpp:170) — door points come from the plan's
  shafts, a car clamps to them (`CityRoutes.cpp` already clamps
  `std::min(step.car, cars - 1U)` at :81).
- `CityView` uses the new functions instead of the old ones: `WaysOf`
  (CityRobots.cpp:40-92) stops calling `PlanFloor` (S6f deletes it) and
  re-plans on demand through the cache S6b built; `ElevatorDoor`'s users
  are CityRoutes.cpp:81 and CityInteriors.cpp:212; update the
  `RouteWalks` comment (RouteWalks.hpp:208-216). Keep its contract:
  `LandingOf` (:243-254) reads the LAST point labelled with a floor as
  that floor's landing at the core, the ground floor's as the pavement,
  and consecutive floors differ by one (the tests assert it).
  **Tests:** re-source the old ways' tests onto the new functions, keeping
  their assertions (LayoutTests.cpp `WaysOutPassThroughDoors` :63-113 and
  `VenuesInWorkplacesHaveStreetDoors` :117+, `LayoutStyleTests.cpp` :200,
  `RouteWalksTests.cpp` :179-206 — walls now from the plan's pieces or
  `LabUnit::walls`); add the step's own: for every style and 4 seeds, every
  home's way reaches the pavement, each step under 2 m long and none
  crossing a wall.
  **Check:** build, ctest; the user follows a robot home.

### - [x] S6e. The cutaway on the kit's massing, the lamps and the lift cars (view-interiors, view-robots, view-lights) [REQ-138]

**Depends on:** S6d. **Save change:** no.
**Open:** `app/CityInteriors.cpp` (`SubmitInterior` — the cutaway's
massing walls and slab, its lamps, its elevator-car loop),
`app/CityMassing.cpp` (`KitItems`' cache, `GenerateBuilding` with
`interiors` off), `app/LabInteriorWalls.cpp` (`Core`'s shafts),
`docs/MODULES.md` (the view-interiors row).
**Dry-run amendment (2026-12-10):** the original S6e ("the old floor
plans go") deleted `Interior.cpp`, the `Interior*` family,
`InteriorKit.hpp`, `Plates.*`, `Massing.*` and three test files.
Session K1's gate proved that list stale: the old pipeline is still
alive and load-bearing — `PlanOf` builds every building's `FloorPlan`
(rooms/spots/tiles/`elevatorCars`/lamps), `WaysOf` falls back to the
old `WayOut`+`CoreOf` for a room without a plan unit and for every
room of a non-open building, `CityRoutes.cpp` falls back to
`ElevatorDoor`, `SignHeightMeters` lives in `Massing.cpp`, and the
DF-3 fix (2d) reads `RectsOf(PlateOf, CoreOf)` in `FurnitureSpots.cpp`.
Re-sourcing all of that is **S6f** (the next step); this step lands the
parts that stand on their own. Nothing is deleted here.
**Do:**

1. Massing: the cutaway's walls and slab — drawn today from
   `MassingOf`/`PlateOf`/`RectsOf`/`CoreOf` (line refs as of `1528eee`;
   verify by symbol) — come from the building's kit pieces instead: the
   ones `KitItems` already builds and caches per building
   (`CityMassing.cpp`, `GenerateBuilding` with `interiors` off),
   filtered by `KitPiece::floor`: the floors under the open one whole,
   the open one cut by the lab's formula, nothing above. The re-planned
   interior pieces of S6b stand inside them, as the lab's cutaway does.
2. Lamps: the cutaway's lamps re-source from the re-planned floor: a
   grid of pendants over each room like the old `LampGrid`
   (`InteriorKit.hpp` — shade at 2.3 m, the bulb 5 cm under it), room
   lamps keeping their occupancy rule and corridor lamps no room, always
   on (`Interior.hpp`'s constants). Keep `Lamp`. `plan.lamps` is still
   produced by `PlanFloor` (the old plan stays until S6f) — the cutaway
   just stops reading it.
3. Lift cars: the car loop's fixed z span and half widths
   (`SubmitInterior`'s car loop, :323-341 as of `1528eee`) give way to
   standing each car in its plan shaft when the floor's read gives one
   (`LabInteriorWalls.cpp`'s `Core`: x from S6d's door point, z inside
   the shaft's rect); a car of a floor without a read keeps today's box
   until S6f. Its floor is still the sim's `CarFloorAt`.
4. `docs/MODULES.md`: no files move; a row changes only if a budget
   moves. **Watch view-interiors' headroom (24,538/25,000 at
   `1528eee`):** if the edit grows a module over its cap, split files by
   topic per `docs/MODULES.md` before growing past it.
   **Do NOT:** delete a file or a test; drop an include a surviving caller
   needs (`CityView.hpp`'s `Massing.hpp` — `SignHeightMeters`;
   `Interior.hpp`'s `Plates.hpp` — `PlanFloor`; `CityInteriors.cpp`'s
   `Plates.hpp` only if item 1 removes its last direct use); change any
   `sim/` file (zero); touch `tests/`.
   **Tests:** build, ctest — 415/415, no test changes; `python
scripts/context_budget.py` exits 0; the quick run reproduces the record
   exactly (view-side only — the sim binary does not link app; run as
   proof).
   **Check:** build, ctest; the user looks at the open building's cutaway.

### - [x] S6f. The old floor plans go (floor-plans, view-massing) [REQ-139]

**Depends on:** S6e. **Save change:** no — if the re-sourcing forces one,
STOP; that is a different step.
**Open:** K1's mapping below (line refs as of `1528eee`, verify by
symbol), `app/CityInteriors.cpp`, `app/CityRobots.cpp`,
`app/CityRoutes.cpp`, `app/FurnitureSpots.cpp`, `app/Interior.cpp` and
its `Interior*` family, `app/Plates.*`, `app/Massing.*`,
`tests/WaySources.hpp`, the test files T1-T5 below, `CMakeLists.txt`
(the `mechapunk_layout` library), `tests/CMakeLists.txt`,
`docs/MODULES.md`.
**Design first — no deletion until the design is proven and the manager
accepts it.** The old pipeline is alive and load-bearing. K1's gate
mapping (session K1's record in `s6e-progress.md`; manager-verified
2026-12-10):

- Production consumers: G1 `PlanOf` -> `PlanFloor`
  (`CityInteriors.cpp:68`); G2 the car count from `plan.elevatorCars`
  (:323); G3 the room tiles, the sofa-to-bed `homeWalk` and
  `room.spots` read `plan.rooms` (:379-439 — a room without a unit falls
  back to the plate rect `PlanFloor` gave); G4 `WaysOf` takes its spots
  from `PlanOf` (`CityRobots.cpp:61`); G5 `WaysOf`' fallback — a room
  without a plan unit (Workspace/CrewRoom/PoliceStation/SiteOffice,
  `HasPlanUnit` false) and every room of a non-open building — calls the
  old `WayOut`+`CoreOf` (:106-112); G6 `CityRoutes.cpp:97-98`'s
  `ElevatorDoor`+`CoreOf` fallback ("until S6e deletes them", :84-85);
  G7 `SignHeightMeters` (`Massing.cpp:323`) called at
  `CityView.cpp:243,427`; G8 the OnPlate spot filter reads
  `RectsOf(PlateOf, CoreOf)` (`FurnitureSpots.cpp` — the DF-3 fix, 2d).
- Surviving tests: T1 `LayoutTests.cpp` (`PlanFloor` x4, the old
  `WayOut`/`WayOf`, `CoreOf`, `plans[floor].boxes` — the bed check's
  C1/C2/C4 source); T2 `FurnitureSpotsTests.cpp` (`PlanFloor` x2); T3
  `PlanWaysTests.cpp` (`PlanFloor`); T4 `RouteWalksTests.cpp`
  (`PlanFloor`, the old `WayOut`, `CoreOf`); T5 `WaySources.hpp`
  (`WayOf`'s fallback to the old `WayOut`, the `CorePlace`).
- `LayoutStyleTests.cpp`'s coverage classes: (a) the style/kind/floors
  sweep + `Filled()` — partial: PlanWaysTests sweeps the ways but no
  surviving test checks `Filled()` across the sweep; (b) OnPlate (:200 —
  the DF-3 assertion) — no surviving equivalent; (c) walkability/legs —
  equivalent (LayoutTests + PlanWaysTests); (d) the Gallery deck outline
  (`Massing`'s `OutlineOf`) — the subject goes; (e) PointTower stair
  placement — the subject goes.
  The design decisions to record (in this step's progress file) before any
  deletion: where rooms/spots/tiles/`elevatorCars` come from for EVERY
  building (a plan-based `FloorPlan` source, a slimmed builder, or the
  view reading the units directly); the ways for unit-less rooms and
  non-open buildings (re-plan every building, or keep a plate-ways
  source); where `SignHeightMeters` is rebuilt from kit data; whether
  `Plates.*` stays for G8/(b) — if it stays, the deletion list shrinks;
  and where coverage classes (a)/(b)/(d)/(e) land (kit-based equivalents
  or an explicit retirement with evidence). The manager may cut this step
  into parts, as S6d was cut — each part one commit.
  **Design (2026-12-11, accepted by the main developer; done in two commits,
  see Outcome):**
- D1 rooms, spots, tiles: the view reads the units directly. `RoomsOfFloor`
  (app/FloorRooms._, the old FurnitureSpots._ renamed) builds a floor's
  `RoomPlan`s from the re-plan alone: per sim room its unit's rect for the
  tile, its spots off the unit's furniture (the S6c patch, now the only
  source), the free floor for the rest. `FloorPlan` and `PlanFloor` go;
  `RoomPlan` carries the unit it stands in. The car count is
  `sim::CarsOf(building.floors)` - what `PlanFloor` set it from.
- D2 the unit of every room, no save change: `RoomUnitsOf` (FloorRooms.*)
  replaces `HasPlanUnit`. A room's saved `unit` is kept when its space
  fits the room (a home unit for an apartment, a shop or an open zone for
  any other room) and no earlier room of the floor holds it; every other
  room - a workplace's workspaces, crew rooms and site offices save none,
  and a ground-floor room keeps a stale index through CloseUnit/OpenUnit
  kind changes (Units.cpp, Construction.cpp) - takes the floor's next free
  open zone, then its next free shop, in room order. A workplace's
  workspaces come out on `WorkspaceRoomsOfFloor`' zones in order, the
  way generation and the raise cut them. Police stations, which take a
  store's unit, now keep it (`HasPlanUnit` said no).
- D3 the ways: every building is re-planned. The open one keeps its full
  read (pieces and all); any other is re-planned without pieces, cached per
  building (`CityView::replans_`, keyed like the open interior by floors
  and recorded demands), its rooms without spots, so their ways start at
  the door - the consumers already take `fromDoor` when `fromSpot` is
  empty, and the building is closed, so its inside is not drawn. A room
  with a unit walks `WayOut`; a room no unit is left for walks from its
  floor's core (`WayFromCore`, PlanWays.*); a lift door the plan has no
  shaft for stands at the core (`CorePoint`). The view keeps the frame's
  projects (`projects_`) so a closed site re-plans at its target height.
- D4 the sign: `SignHeightMeters(const KitParams&)` (KitLook.*) over the
  kit's massing - 60% of the height, never above the floors whose street
  face is whole within 4 m of the lot's middle - after the old plates' rule.
- D5 `Plates.*` goes whole: G8's OnPlate becomes "on the drawn massing's
  floor" - the masses of `PlanParamsOf(building)` that hold the floor,
  lot-centred - the massing the cutaway draws since S6e.
- Coverage: (a) the sweep moves to FloorRoomsTests.cpp over
  `RoomsOfFloor` with `Filled` (every room has a tile, a unit, and spots
  on the drawn floor); (b) re-sourced onto the kit massing there; (c) stays
  in PlanWaysTests + the re-sourced LayoutTests; (d) the Gallery deck
  outline and (e) the PointTower plate stairs retire with their subject:
  the kit's own outline and stairs are BuildingKitTests' and
  PlanWaysTests' (StairPoints). MassingTests' sign test moves onto D4;
  its massing/facade/roof tests and PlatesTests retire with their subject
  (the kit's are BuildingKitTests').
- Parts: part 1 (f1+f2 merged) adds D1-D5's functions and re-sources
  G1-G8 and T1-T5 onto them; part 2 deletes the old files, tests and
  includes and updates the docs.

**Do (once the design is accepted):** re-source G1-G8 and T1-T5 per the
design, keeping every assertion class alive (no silent loss); THEN
delete `app/Interior.cpp`, `app/InteriorHomes.cpp`,
`app/InteriorShell.cpp`, `app/InteriorStores.cpp`,
`app/InteriorWorkplaces.cpp`, `app/InteriorKit.hpp`, `app/Massing.*`
(and `app/Plates.*` only if the design says so) from
`CMakeLists.txt`'s `mechapunk_layout`, and the tests of the deleted code
from `tests/CMakeLists.txt` with their files (`MassingTests.cpp`,
`PlatesTests.cpp`, `LayoutStyleTests.cpp` — only once the coverage gate
clears); drop the now-dead includes (`Interior.hpp`'s `Plates.hpp`,
`CityView.hpp`'s `Massing.hpp`, `CityInteriors.cpp`'s `Plates.hpp`);
update `docs/MODULES.md` (the plates and floor-shell modules may go
whole). Careful: the `mechapunk::MassingOf(params)` of
BuildingKitTests.cpp is the kit's own overload
(BuildingKitInternal.hpp), not the deleted
`MassingOf(const sim::Building&)` — leave it be. Grep gate: zero stale
references in app/, tests/, scripts/, docs/.
**Tests:** build; ctest — every surviving test green, the count = 415
minus the deleted files' entries plus any new ones (state the
arithmetic); `python scripts/context_budget.py` exits 0; the quick run
reproduces the record exactly (the sim binary does not link app — proof
`sim/` is untouched); the coverage mapping recorded.
**Check:** build, ctest; the user looks at the cutaway.

**Outcome (2026-12-11, commits 3f30e2e and part 2):**

- Coverage as recorded: G1-G3 `RoomsOn`/`ReplanOf`/`OpenInteriorOf`
  (CityInteriors.cpp), the cars from `sim::CarsOf`, the tiles from
  `RoomPlan::minimum/maximum`; G4/G5 `WaysOf` calls `WayOutOf`
  (FloorRooms.*), which the tests call too (WaySources.hpp's `WayOf`); G6
  `LiftDoors`/`LiftCars` shifted by the read's lot half-extents, the core's
  hall (`CorePoint`) where the floor has no shaft; G7 `SignHeightMeters`
  over `PlanParamsOf`; G8 `OnFloor` over the drawn massing. T1 LayoutTests
  (ways and venues over the plan's pieces, the plate-box clauses gone;
  `ShaftsFollowTheCarsOfTheBuilding` over `LiftDoors`/`LiftCars`/
  `CorePoint`; `Flights`' test restated as
  `WaysFromTheCoreShareTheStairsOfAWayOut` over `StairPoints`), T2
  FloorRoomsTests (plus (a)/(b) as `EveryStyleIsLaidOutOnTheDrawnFloorAndWalkable`,
  D2 as `RoomsKeepTheirUnitsAndShareNone`, the sign as
  `TheSignHangsOnAWholeStreetFace`), T3-T5 on `RoomsOfFloor`/`WayOutOf`,
  InteriorCutTests on `RoomUnitsOf`. `Filled` moved to WaySources.hpp.
- Found by the new sweep and fixed: a workplace's rooms now walk their
  zones, so a way across an open floor ran through the rooms cut out of it
  (meeting rooms, the core's neighbours). `StopsInsideUnit` became
  `StopsRound` (app/PlanDetours.*, split off PlanWays.cpp for the budget):
  an open zone's spot rounds the walls standing in the zone to its middle,
  and the walk to the core keeps the old north-then-along L where it is
  clear, else rounds every other closed room and the core. A synthetic
  workplace whose core fits nowhere (`PlaceCore`) has no stair: its ways
  drop a floor at once, which the sweep allows only there.
- Known soft spot (visual only): a room without a valid saved unit gets the
  next free one in room order; after kind changes this can put a robot in
  the next unit. Look at the workplaces' ground floors.
- Tests: 415 - 2 (LayoutStyleTests) - 6 (MassingTests) - 3 (PlatesTests)
  - 3 (FloorRooms) = 407, all green; context_budget.py exits 0; the quick
    run reproduces the record (money 984721); no save change. The user has
    not yet looked at the cutaway.
