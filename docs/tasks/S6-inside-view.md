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

### - [ ] S6a. What the plan was cut with is saved (construction)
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

### - [ ] S6b. The cutaway draws the plan (view-interiors)
**Depends on:** S6a. **Save change:** no.
**Open:** `app/CityInteriors.cpp` (`SubmitInterior`, `PlanOf`),
`app/LabInterior.hpp`, `app/KitLook.hpp`; `rg -n "cutaway_|kCutHeight|openFloor" app/BuildingLab.cpp`
for how the lab cuts.
**Do:**
1. When a building is opened, rebuild its interior the way the sim cut it,
   once per opened building:
   - the height: the building at its target height - a copy at `floors +
     daysLeft` while its project stands (the snapshot's `projects`), at
     `floors` once it does not - since the params read the floors;
   - a habitat: `HabitatPlanParams(target, demand)` where `demand` is the
     building's recorded demand for the floor being drawn (a raised floor)
     or `kHabitatDemand` (a generated one); a dormitory (`IsDormitorySite`)
     forces `LabStyle::Dorm` and `Clamped` the way `raiseFloor` does;
     re-plan per distinct demand, cached while the building is open, and
     read each floor's units off its read;
   - a workplace: `WorkplacePlanParams(target)`;
   - `interiors` on (`PlanParamsOf` leaves it off) before
     `BuildInterior`/`FurnishInterior`; set each store unit's `LabSpace`
     from its room's kind (`Bar` -> `Bar`, `Diner` -> `Cafe`, `Shop` ->
     `Shop`, `ChargingBay`, `RepairShop`, `Arcade`, `Clinic`,
     `BlackMarket` -> `Shop`, `VacantStore` -> `Stock`).
2. Draw as the lab does: floors under the open one whole, the open one cut
   at 1.3 m above its slab with its furniture whole, nothing above; through
   `LookOf` and the city's materials; one set of batches per opened
   building and floor, dropped when it closes.
3. Room tiles for picking are the units' rectangles (`Room::unit`); the
   store rooms save their `unit` too (CityBuildings.cpp's store loop).
**Tests:** a layout test: the open floor's pieces stay under the cut but
furniture; every room of the floor has a tile inside its unit; and the
alignment: every saved room's `unit` indexes the re-planned floor's units
and the unit's kind maps (`ClassOf`) to the room's class - the alignment
S6c's robots stand on.
**Check:** build, ctest; the user looks in the game.

### - [ ] S6c. Robots at the furniture (view-robots)
**Depends on:** S6b. **Save change:** no.
**Open:** `app/CityRobots.cpp` (`AssignSpots`), `app/Interior.hpp` (`Spot`),
`app/LabInterior.hpp`.
**Do:** a room's spots come from its unit's furniture pieces: `Bed`,
`BedSingle`, `HospitalBed` lying; `Sofa`, `Chair`, `Stool`, `SeatRow`,
`CafeTable` (a chair's place beside it), `Bench` sitting; `Desk`,
`Workbench`, `Machine` working; `ShopCounter`, `BarCounter`,
`FoodCounter` staff (behind it). Facing: the piece's `facing`. A room
with fewer spots than robots stands the rest in its free floor, 0.6 m apart.
**Tests:** every spot of a furnished home lies inside its unit and outside
every wall; residents asleep stand on beds.
**Check:** build, ctest; the user looks.

### - [ ] S6d. Ways through the plan (view-routes, floor-plans)
**Depends on:** S6c. **Save change:** no.
**Open:** `app/Interior.hpp` (`WayOut`, `Flights`, `ElevatorDoor`),
`app/RouteWalks.hpp` (only the comment of `RouteWalks`),
`sim/include/mechapunk/sim/architect/LabPlan.hpp` (`Stair`, `StairOf`, `LabFloorPlan`).
**Do:** new `app/PlanWays.cpp` with the same three functions over the plan:
a way runs from the spot to the unit's door (`doorX`, its door wall), along
the corridor's middle (`corridorZ0`..`corridorZ1`) to the core, down the
stair (`StairOf`: the landing, each flight, the half landing) floor by floor
to the lobby, out of the lobby's street door to the pavement; lift doors at
the plan's lift shafts. Every point of a way stands in a corridor, a stair
or a unit, never in a wall. `CityView` uses them instead of the old ones.
**Tests:** for every style and 4 seeds, every home's way reaches the
pavement, each step under 2 m long and none crossing a wall.
**Check:** build, ctest; the user follows a robot home.

### - [ ] S6e. The old floor plans go (floor-plans, view-massing)
**Depends on:** S6d. **Save change:** no.
**Do:** delete `app/Interior.cpp`, `app/InteriorHomes.cpp`,
`app/InteriorShell.cpp`, `app/InteriorStores.cpp`,
`app/InteriorWorkplaces.cpp`, `app/InteriorKit.hpp`, `app/Plates.*`,
`app/Massing.*` and their tests, keeping in `app/Interior.hpp` only what
`PlanWays.cpp` and the view still use. Update the modules.
**Check:** build, ctest.