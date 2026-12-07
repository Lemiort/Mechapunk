# Task S4-S5: lots of every size, and rooms from the architect

Part of task S (`docs/tasks/S-kit-in-game.md`: the decisions and the lot
rules). Buildings get lots of their own size (S4), and their homes, stores
and workspaces become the architect's units (S5), so the sim and the view
read one description. **Between S4a and S6 the opened building still shows
the old 26 x 22 floor plans** (`app/Interior*.cpp`): expected, do not fix it
there; S6 replaces them.

Every step has: **Module**, **Depends on**, **Save change**, **Open** (the
only files to read in full; `rg` for parts of big files), **Do**, **Tests**,
**Check**. Read `docs/IMPLEMENTATION_GUIDE.md` first (build, checks, rules,
how to make room in a module). One step, one commit; tick it in this file.

## Facts (checked 2026-12-07)
- Streets run on an 80 m grid (`CityParams::blockMeters`), 10 m wide with
  1.6 m pavements; a building stands on one corner of an intersection, so a
  corner has room for a lot of at most **32 x 32 m**.
- `KitOf` / `LabStyleOf` (`app/GameKit.cpp`) give the kit's params for a
  building; the lab's `StyleRules` (`sim/src/architect/BuildingStyles.cpp`
  after S3) hold each style's lot and floor ranges; all styles the game uses
  allow lots from at most 26 x 22 m up.
- Home types: lab `Studio`, `OneBed`, `TwoBed`, `ThreeBed`, `DormRoom` are
  the sim's `ApartmentClass` `Studio`, `OneBedroom`, `TwoBedroom`,
  `Penthouse`, `Dorm`.

## Steps

### - [ ] S4a. A building's lot is saved; the view stands buildings on it (saves, city-buildings, construction, view-massing)
**Depends on:** S3b. **Save change:** yes (next version; rule 3).
**Open:** `sim/include/mechapunk/sim/City.hpp` (`Building`),
`sim/src/CityBuildings.cpp`, `app/GameKit.cpp`, `app/GameKit.hpp`;
`rg -n "\.floors = 1" sim/src/Construction.cpp` for where a site's building
is made; `rg -n "kQuadrantOffset|PlotCenter|kFootprint" app/CityView.cpp app/CityMassing.cpp app/CityStatic.cpp`.
**Do:**
1. `Building` gets `std::uint32_t lotWidth{26}` and `lotDepth{22}`
   (meters along the street and back from it). Saved; validation refuses a
   lot under the style's least or over 32.
2. Move `LabStyleOf` and `KitOf` from `app/GameKit.cpp` into new
   `sim/src/architect/BuildingPlan.cpp` (header
   `sim/include/mechapunk/sim/architect/BuildingPlan.hpp`), renamed
   `PlanParamsOf(const sim::Building&)`: the lot is the building's,
   `floorHeight` 3.2 (a constant there), `doorX` unset (the kit centres the
   portal). `app/GameKit.*` go; callers use `PlanParamsOf`.
3. New `LotFor(BuildingKind, BuildingStyle, floors, EntityId, centrality)`
   in the same file: the style's rules' least width and depth plus a share
   of the room up to 32 m: share = (hash of the id, 0 to 1) * 0.5 +
   centrality * 0.5, rounded to whole meters. Called where generation makes
   a building (`CityBuildings.cpp`; centrality as it already uses for
   floors) and where construction raises one (centrality 0.5).
4. The view: a building's centre is the node plus, per axis,
   (street / 2 + 1.6 m + its lot / 2) toward its corner (`PlotCenter` and
   the constructor's loop); picking boxes, unit signs and the scaffold use
   the building's lot, not `kFootprintWidthMeters`/`kFootprintDepthMeters`.
**Tests:** `LotFor` stays within the rules and 32 m for every style, and is
the same twice; a generated city's buildings never overlap (lot rectangles
on the ground); `GameKitTests.cpp` becomes `tests/BuildingPlanTests.cpp`:
the lot test reads the building's lot; the portal-at-lobby test goes (S5d
brings it back on the plan's lobby).
**Check:** build, ctest, the quick run; replace the save fixture.

### - [ ] S5a. Dorms are a style (city-styles, city-buildings, saves)
**Depends on:** S4a. **Save change:** yes.
**Open:** `sim/include/mechapunk/sim/City.hpp` (`BuildingStyle`),
`sim/src/CityStyle.cpp`, `sim/src/CityBuildings.cpp` (`MakeSeedDormitory`,
`rg -n "dormitory|Dorm" sim/src/CityBuildings.cpp`), `sim/src/Save.cpp` (the
style names).
**Do:** add `BuildingStyle::Dorm` (saved as `"dorm"`); every building
generation or construction fills with dorm rooms gets it, `StyleOf` never
picks it; `PlanParamsOf` maps it to `LabStyle::Dorm` and no longer reads
the rooms. `StyleName`: "dormitory".
**Tests:** the seed dormitory and generated dormitories have the style.
**Check:** build, ctest, quick run; replace the fixture.

### - [ ] S5b. Homes and stores from the plan (city-buildings, construction, saves)
**Depends on:** S5a. **Save change:** yes.
**Open:** `sim/src/CityBuildings.cpp`, `sim/include/mechapunk/sim/architect/LabPlan.hpp`,
`sim/include/mechapunk/sim/City.hpp` (`Room`); `rg -n "HomesOn|PlateOf" sim/src`.
**Do:**
1. `Room` gets `std::uint32_t unit{}`: the index of its unit in its
   floor's `LabFloorPlan::units`. Saved.
2. New `RoomsOfPlan(const Building&, const LabInterior&, demand)` in
   `sim/src/architect/PlanRooms.cpp`: per floor, per unit in order: a home
   unit becomes an `Apartment` of the class above (rent, capacity
   (`Sleeps`) and name as generation gives them now); a shop unit
   (`IsShop`) on the ground floor becomes a store: the first ones get the
   venue kinds generation picks now (`minStores`..`maxStores`), the rest
   `VacantStore`; lobby, shared kitchen, shower room, restroom, stock and
   anything else gets no room.
3. Demand: `KitParams::demand` for a generated habitat is
   `{40, 30, 20, 10}` (studios to three bedrooms); for a site raised
   because homes are short, `HomeDemand(state)` in new
   `sim/src/HousingDemand.cpp`: per class, 10 + 90 x the share of that
   class's market homes that are let.
4. Generation and construction (each new floor of a site) take the floor's
   rooms from `RoomsOfPlan` instead of `HomesOn(PlateOf(...))`.
**Tests:** every apartment's unit is a home unit of its floor of the same
class; a city generated twice is the same; homes per habitat are within 50%
of what the plates gave (write both numbers down in this file).
**Check:** build, ctest, quick run, and the 40 day run at 10000 robots:
write down rents, vacancy, wealth median and crime before and after.

### - [ ] S5c. Workspaces from the plan, plates gone (city-buildings, construction, building-form)
**Depends on:** S5b. **Save change:** yes.
**Open:** `sim/src/CityBuildings.cpp` (`FloorsFor`, workplaces),
`sim/src/architect/PlanRooms.cpp`, `sim/include/mechapunk/sim/BuildingForm.hpp`.
**Do:**
1. An open zone (`Office`, `Workshop`, `Production`, `Market`, `Racks`,
   `Ward`) becomes a `Workspace` of capacity clamp(area / 8 m², 2, 40)
   (new setting `city.deskAreaSquareMeters`, default 8, range 4-20).
   Meeting rooms, restrooms, stock, plant: no room.
2. A workplace's floors: the least count from the style's least floors
   whose plan holds the jobs generation wants (`FloorsFor` reads the plan).
3. Delete `BuildingForm` (`PlateOf`, `HomesOn`, `CorePlace`, `CoreOf`) and its
   tests once nothing in `sim/` uses them; `app/Plates.*` keeps its own
   copy of what it needs until S6c.
**Tests:** workspace capacity follows the zone's area; jobs per workplace
cover what generation asked.
**Check:** build, ctest, quick run, the 40 day run (numbers as in S5b).
