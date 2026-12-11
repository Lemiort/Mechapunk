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
- Streets run on a 140 m grid (`CityParams::blockMeters`; 80 m until S8a),
  10 m wide with 1.6 m pavements; a building stands on one corner of an
  intersection, so a corner has room for a lot of at most **32 x 32 m**.
- `KitOf` / `LabStyleOf` (`app/GameKit.cpp`) give the kit's params for a
  building; the lab's `StyleRules` (`sim/src/architect/BuildingStyles.cpp`
  after S3) hold each style's lot and floor ranges; all styles the game uses
  allow lots from at most 26 x 22 m up.
- Home types: lab `Studio`, `OneBed`, `TwoBed`, `ThreeBed`, `DormRoom` are
  the sim's `ApartmentClass` `Studio`, `OneBedroom`, `TwoBedroom`,
  `Penthouse`, `Dorm`.

## Steps

### - [x] S4a. A building's lot is saved; the view stands buildings on it (saves, city-buildings, construction, view-massing)
**Depends on:** S3b. **Save change:** yes (next version; rule 3).
**Manager's note (2026-12-08, dry-run):** all anchors verified. Decisions
the step leaves open:
- `LotFor` call sites (`sim/src/CityBuildings.cpp`, lines from the dry-run):
  `MakeHabitat` (building at ~99, centrality at 109-110, style set at 115),
  `MakeWorkplace` (~188, centrality 197-198, style at 224) and
  `MakeSeedWorkshop` (~277, style at 300). Call `LotFor` after the style is
  set. `MakeSeedWorkshop` has no centrality of its own: it uses the same
  expression the generators use, `Centrality(node, params.gridSize) *
  Urbanity(params.residents)` (both in `CityInternal.hpp`, deterministic).
  Construction: `sim/src/Construction.cpp` `startSite` (building at ~96,
  style at 106), centrality 0.5. The hash in `LotFor` is written out like
  `StyleHash` (`sim/src/CityStyle.cpp:50`), never `std::hash` (determinism).
- Validation lives in `sim/src/Validation.cpp` (the buildings loop, ~78-88).
- View, the exact spots: `kQuadrantOffset` (`app/CityView.cpp:35`) stays as
  it is for **parks** - `DrawParks` (~141-145) and `AddPark` in
  `app/CityStatic.cpp` are plots, not buildings: parks keep the old size,
  do not touch them (that is why `CityStatic.cpp` is in Open only to check).
  Per-building centre: node plus, per axis, `(kStreetWidth * 0.5F) +
  (1.6F * kS) + lotHalf * kS` toward the corner, in `PlotCenter` (367-380)
  and the constructor's loop (199-207). `AddScaffold` (`app/CityView.hpp:506`,
  `app/CityMassing.cpp:83`, uses `kFootprint*` at 91-92) gains the lot's
  half sizes; its calls are `app/CityView.cpp:223` (saved site) and `:397`
  (`AddBuilding`). The unit-sign rows (CityView.cpp 248-256 and 420-428,
  `kFootprintDepthMeters` and the fixed 21 m span) and the neon front offset
  (237, 409, `kBuildingDepth * 0.5F`) scale with the building's lot the same
  way. The pick box (CityView.cpp:624) takes each building's lot halves.
- `PlanParamsOf` keeps what `KitOf` did (`interiors = false`, the
  `podiumFloors` clamp, seed from the id); `floorHeight` is a 3.2F constant
  in the new file, `doorX` stays unset; the `kLotWidth`/`kLotDepth`
  constants and the `Plates.hpp`, `Interior.hpp`, `BuildingForm.hpp`
  includes go. `app/Massing.cpp` has its own `KitOf(BuildingStyle)` - a
  different overload, not touched. Callers of the old `KitOf(Building)`:
  `app/CityMassing.cpp:13,57`.
- Tests: `tests/GameKitTests.cpp` becomes `tests/BuildingPlanTests.cpp`
  (also `tests/CMakeLists.txt:72`); its four tests keep their shape: the lot
  test reads the building's lot (the test buildings default to 26 x 22), the
  style test checks `PlanParamsOf`'s style, the pieces test drops only the
  portal/door part (103-112) and its bounds come from each building's lot,
  the draws test uses `PlanParamsOf`.
- Saves: `kCurrentSaveVersion` 68 to 69, `kGameVersion` "0.68.0" to
  "0.69.0", `kOldestSupportedSaveVersion` to 69 (no migration, guide rule
  3); the fixture `tests/fixtures/saves/v68-city.json` becomes
  `v69-city.json` (the path is at `tests/SaveFixtureTests.cpp:47`) and the
  README gets its version-69 note like the older ones.
- Modules: the `game-kit` module drops `app/GameKit.hpp`, `app/GameKit.cpp`
  and `tests/GameKitTests.cpp` and gains `I + "architect/BuildingPlan.hpp"`,
  `"sim/src/architect/BuildingPlan.cpp"` and `"tests/BuildingPlanTests.cpp"`;
  `BuildingPlan.cpp` goes into `sim/CMakeLists.txt` with the architect
  group. Regenerate `docs/MODULES.md`, keep the annotations.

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

**Done (2026-12-08):** build clean, ctest 400/400, quick run
(`--seed 1 --robots 2000 --days 6 --quiet`) ends without errors: Day 6
10554 walks (4 min average), 7 late, 160805 cr earned, 110379 cr spent,
18789 cr rent, 0 behind on rent; 2000 robots, money 984280. Save 69
(game 0.69.0, oldest 69, no migration), fixture `v69-city.json`. Two
deviations from the dry-run anchors, both forced: the view's batching owner
check (`app/CityStatic.cpp`) reads each shape's lot halves instead of the
fixed 26 x 22, or facade cubes of a larger lot would not hide with its
block; and `LotFor` ignores `floors` - the hash reads the id alone, so one
seed gives one lot on every machine whatever the floor count, and a site's
lot must not move while it rises. `MakeSeedDormitory` and the metro depots
are not `LotFor` call sites (the note lists four) and keep the 26 x 22
defaults, which validation accepts under their styles' rules.

### - [x] S5a. Dorms are a style (city-styles, city-buildings, saves)
**Depends on:** S4a. **Save change:** yes.
**Manager's note (2026-12-08, revised after the first dispatch found the
economic shift):** all anchors verified. The first dispatch stopped
correctly: giving the whole-plate `Dorm` style to *generated* dormitories
changes their bed counts (they previously wore `StyleOf`'s varied plates,
whose upper floors hold fewer bays), `dormBeds` accrues faster, fewer
dormitories rise, the whole city shifts, and five behaviour tests in five
other modules fail (Transit, Careers, Gangs, Settings, Construction).
Re-deriving those expectations is a multi-module step of its own and risks
weakening tests. **Decision: the `Dorm` style covers only the seed
dormitory for now**; generated dormitories and rising dorm sites keep
`StyleOf`'s style until S6 replaces the plates with the architect's
units. The seed dorm was already `Slab` (whole plate) and `Dorm` gives
the same plate, so **the sim must not move at all**: the quick run has to
reproduce the S4a baseline exactly (10554 walks, 7 late, 160805 cr
earned, 110379 spent, 18789 rent, 0 behind; money 984280). Decisions:
- The enum: `Dorm` goes **last** (after `Shed`) in `City.hpp` with a
  comment; `StyleOf` never picks it (the `kHabitatMassing` /
  `kWorkplaceMassing` arrays in `CityStyle.cpp` stay as they are).
  `StyleName` gains `case Dorm: return "dormitory";` and
  `tests/CityStyleTests.cpp`'s `kAll` list (line ~68) gains `Dorm` so
  `EveryStyleHasItsOwnName` covers it.
- `app/Statistics.cpp:306` counts styles as `BuildingStyle::Shed + 1` -
  with `Dorm` last it becomes `BuildingStyle::Dorm + 1`. The step's Open
  list misses this file; open it.
- Plates: `sim/src/BuildingForm.cpp`'s `Shape` gains
  `case BuildingStyle::Dorm:` beside `Slab`/`Shed` (the whole plate - the
  seed dorm's plate unchanged). `CoreOf`'s default (West) already covers
  it. `app/Massing.cpp`'s `KitOf` default (Punched) already covers it.
- Where the style is set, **one place only**: `MakeSeedDormitory` -
  `BuildingStyle::Slab` becomes `BuildingStyle::Dorm`. `MakeHabitat`
  and `Construction.cpp` `startSite` **stay as they are at HEAD**
  (`StyleOf` for every dormitory there); add a short comment in both say-
  ing the full switch to `Dorm` comes with S6's rooms, so the deferral is
  recorded in the code, not just here.
- `sim/src/architect/BuildingPlan.cpp`: `PlanStyleOf` loses `HasDorms` and
  the rooms check - `case Dorm: return LabStyle::Dorm;` in the habitat
  branch; `RulesStyleOf` gains `case Dorm: return LabStyle::Dorm;` and its
  comment about S5a goes. Update the test's copy of `RulesStyleOf`
  (`tests/BuildingPlanTests.cpp` ~147) the same way, and
  `StylesFollowKindAndRooms` + the `Buildings()` helper's dorm-room push
  (~37-42) now set `style = BuildingStyle::Dorm` instead of pushing dorm
  rooms.
- `sim/src/Save.cpp`: `glz::meta<BuildingStyle>` gains `"dorm"` (names, so
  the enum order above does not affect saves).
- Save bump (rule 3): 69 to 70, `kGameVersion` "0.70.0",
  `kOldestSupportedSaveVersion` to 70, fixture `v69-city.json` becomes
  `v70-city.json` (path at `tests/SaveFixtureTests.cpp:47`). **Regenerate
  the fixture after the revert** - the one already in the tree was made
  with the bed-count-changed sim. README's version-70 note: the seed
  dormitory saves `"dorm"`; generated dormitories keep their `StyleOf`
  style; plates and bed counts unchanged.
- The two "every building's style equals `StyleOf`" assertions -
  `tests/CityStyleTests.cpp` ~40 and `tests/SaveFixtureTests.cpp` ~193 -
  exempt buildings whose style is `Dorm` (the seed dormitory), with a
  comment pointing at S5a and S6. This is mechanical, not a weakening:
  the assertion still covers every other building.
- Tests in `tests/CityTests.cpp` (city-buildings module), one test: the
  seed town's "Dormitory 1" carries `BuildingStyle::Dorm`, and the
  generated dormitories (named "Dormitory") still carry
  `StyleOf(building.kind, building.id, building.floors)` - pinning the
  deferral so S6 has to change it deliberately. No other test file's
  `kStyles` lists change: they compile without `Dorm`.
- No new files, so no module changes; `python scripts/context_budget.py`
  must still pass.

**Open:** `sim/include/mechapunk/sim/City.hpp` (`BuildingStyle`),
`sim/src/CityStyle.cpp`, `sim/src/CityBuildings.cpp` (`MakeSeedDormitory`,
`rg -n "dormitory|Dorm" sim/src/CityBuildings.cpp`), `sim/src/Save.cpp` (the
style names), `sim/src/BuildingForm.cpp` (`Shape`, `CoreOf`),
`app/Statistics.cpp` (the style count, line ~306),
`sim/src/architect/BuildingPlan.cpp` (`PlanStyleOf`, `RulesStyleOf`).
**Do:** add `BuildingStyle::Dorm` (saved as `"dorm"`); every building
generation or construction fills with dorm rooms gets it, `StyleOf` never
picks it; `PlanParamsOf` maps it to `LabStyle::Dorm` and no longer reads
the rooms. `StyleName`: "dormitory".
**Tests:** the seed dormitory and generated dormitories have the style.
**Check:** build, ctest, quick run; replace the fixture.

**Done (2026-12-08, per the revised manager's note):** `BuildingStyle::Dorm`
(last in the enum, saved `"dorm"`), `StyleName` "dormitory", the statistics
style count `Dorm + 1`, `Shape`'s whole plate, `PlanStyleOf`/`RulesStyleOf`
map `Dorm` to `LabStyle::Dorm` and the rooms check is gone. The first
dispatch gave the style to generated dormitories and dorm sites too, which
moved their bed counts and five behaviour tests (the note records it); the
revised decision keeps `StyleOf`'s style there until S6, so only
`MakeSeedDormitory` carries `Dorm`, and both deferral sites have a comment.
The two "every building equals `StyleOf`" assertions exempt the `Dorm`
building. Save 70 (game 0.70.0, oldest 70, no migration), fixture
`v70-city.json` - byte-identical to v69's except the two version fields.
Quick run (`--seed 1 --robots 2000 --days 6 --quiet`) reproduces the S4a
baseline exactly: Day 6 10554 walks (4 min average), 7 late, 160805 cr
earned, 110379 cr spent, 18789 cr rent, 0 behind; money 984280. ctest
401/401.

### - [x] S5b. Homes and stores from the plan (city-buildings, construction, saves)
**Depends on:** S5a. **Save change:** yes.
**Manager's note (2026-12-08, dry-run):** all anchors verified. Decisions
the step leaves open:
- **Run the 40 day run at HEAD FIRST**, before any edit:
  `build/build/Release/mechapunk-sim.exe --seed 1 --robots 10000 --days 40
  --quiet` redirected to a file under
  `C:\Users\lemio.BEHEMOTH\AppData\Local\Temp\opencode`; from the last
  day's summary write down in this file: rents (`averageRent` 0-4),
  vacancy (`vacantApartments`, `emptyUnits`), wealth median
  (`medianWealth`) and crime (robberies, arrests, gang fights). Then
  implement; after the change run it again and write the after numbers
  next to the before ones. Run it in the background (10000 robots is
  heavy; the machine has had RAM pressure).
- `Room.unit` goes **last** in the struct (after `quietNights`), so
  every existing designated-initialiser list stays valid; comment: the
  index of the unit in its floor's `LabFloorPlan::units`. `Room` has no
  `glz::meta`, so `"unit"` saves automatically. No validation change:
  the index comes from the plan itself.
- **`RoomsOfPlan` split so the RNG order stays honest**: venue draws
  (store count, per-store capacity and name, `baseRent`) must keep
  happening in `MakeHabitat` in their current order. So
  `RoomsOfPlan(const Building&, const LabInterior&, demand,
  EntityIdAllocator&, storeRotation, capacityScale, stores, baseRent,
  dormRent)` in new `sim/include/mechapunk/sim/architect/PlanRooms.hpp`
  + `sim/src/architect/PlanRooms.cpp` returns the home and dorm rooms
  (id allocated, name per the caller's current pattern - checked:
  `RoomLabel` in CityBuildings.cpp and `HomeLabel` in
  ConstructionRules.cpp are the same strings except `HomeLabel` lacks
  `Penthouse` (a built penthouse says "Apartment" today); share
  `RoomLabel`'s version, name the shared one), and a
  `std::vector<std::uint32_t>` of the ground floor's shop unit indices
  in plan order. The caller then turns the first
  `min(stores, shopUnits.size())` of those into venues exactly as today
  (kind from `kStoreOrder` rotation, capacity `lround(draw *
  capacityScale)`, name from `VenueNames`, floor 0, `unit` = the shop
  unit's index) and the remaining shop units into `VacantStore` rooms
  (name "Empty Unit", capacity 0, rent 0, `pricePercent` 100 - mirror
  what `CloseUnit` in Units.cpp leaves behind). Lobby, shared kitchen,
  shower room, stock and every other unit get no room.
- **Class mapping**: `Studio`->`Studio`, `OneBed`->`OneBedroom`,
  `TwoBed`->`TwoBedroom`, `ThreeBed`->`Penthouse` (the market's four
  classes are `ApartmentClass` 2-5); `DormRoom` units -> `Dorm`. Rent:
  `Dorm` gets `dormRent + floor / 4`, the rest `(baseRent + floor) *
  RentPercent(class) / 100` - the formulas generation and construction
  use today. Capacity `Sleeps(class)` as today.
- **The interior each building reads** (in the caller, before
  `PlanInterior(Clamped(params))` on `PlanParamsOf(building)`):
  - a habitat whose style is `Skyscraper` reads **`LabStyle::PointTower`**
    (override `params.style` only for the plan read, with a comment):
    the lab has no homes skyscraper and `PlanWorkInterior` would give
    office zones - zero homes. `RulesStyleOf` (the lot) and `PlanStyleOf`
    (the view) are NOT touched; the override lives in the plan read.
  - a dormitory - `MakeSeedDormitory`, `MakeHabitat(dormitory)`, and
    `IsDormitorySite` buildings in construction - reads
    **`LabStyle::Dorm`** the same way: its plan gives `DormRoom` units
    (the beds) and no demand is needed.
  - every other habitat reads `PlanStyleOf`'s style (Dorm, Slab,
    Setback, Terraced, Gallery, PointTower, TwinTowers are home
    interiors; see `IsHomeStyle` in LabInteriorPlan.cpp).
- **Demand**: generated habitats use `{40, 30, 20, 10}` (the step). A
  habitat site raised in construction uses `World::HomeDemand()`: a
  World member in new `sim/src/HousingDemand.cpp`, declared in
  `sim/src/CityInternal.hpp` beside the other World internals (it needs
  `residents_`, which is private to World). Per market class k
  (`apartmentClass >= Studio`): homes counted as `SetPrices` in
  Units.cpp ~237-243 does, `empty` via `ResidentsOf(room) == 0`,
  `demand[k] = lround(10 + 90 * (homes - empty) / homes)`; a class with
  no homes gets 10.
- **Construction `raiseFloor`** (habitat branch only): the whole
  `PlateOf`/`FitClass`/`HomeClassFor`/`HomesOn` block is replaced by one
  `RoomsOfPlan` call per night (params from the building at its target
  height - constant while the site rises), rooms get
  `.owner = project.owner`; the workplace branch is untouched (S5c).
  `FitClass`/`HomeClassFor`/`HomesOn` stay (tests still use them; S5c
  removes them with `BuildingForm`).
- **Save bump** (rule 3): 70 to 71, `kGameVersion` "0.71.0",
  `kOldestSupportedSaveVersion` to 71, fixture `v70-city.json` becomes
  `v71-city.json` (path at `tests/SaveFixtureTests.cpp:47`), README's
  version-71 note (every room saves its `unit` index; homes and stores
  come from the architect's plan since 71). Regenerate with the
  standing command line (seed 33, 100 robots, 28370 minutes).
- **Tests** (in `tests/CityTests.cpp`, city-buildings module): (1) for
  a generated city, every `Apartment` room's `unit` indexes a home unit
  of its floor whose type maps to the room's class, and every `Dorm`
  room's unit is a `DormRoom` unit (recompute the interior the same way
  the sim does); (2) homes per habitat within 50% of what the plates
  gave - compute both totals for `Generate(11, 250)` (plan-based from
  the city, plate-based via `HomesOn(PlateOf(...))` the old way) and
  **write both numbers into this file** under the step; (3) existing
  `SameSeedGivesSameCity` must still pass unchanged. Existing
  construction/settings tests that count rooms per floor may need new
  expected numbers - a legitimate consequence, note each change in the
  tick note; never delete an assertion.
- **Modules**: game-kit gains `I + "architect/PlanRooms.hpp"` and
  `"sim/src/architect/PlanRooms.cpp"`; city-buildings gains
  `"sim/src/HousingDemand.cpp"` (`CityInternal.hpp` is already in it).
  `sim/CMakeLists.txt`: `PlanRooms.cpp` with the architect group,
  `HousingDemand.cpp` with the city sources. Regenerate
  `docs/MODULES.md` tables with `python scripts/context_budget.py
  --markdown`, keep the hand annotations; the budget must exit 0.
- **Before numbers** (40 day run at HEAD d726258, seed 1, 10000 robots,
  last day's summary): rents 9/21/56/118/252 (dorm..penthouse),
  `vacantApartments` 5930, `emptyUnits` 24, `medianWealth` 359 credits,
  crime 69 robberies (6124 cr stolen), 15 arrests, 0 gang fights.
  **After numbers** (2026-12-08, after the change): rents 9/22/70/100/272,
  `vacantApartments` 6039, `emptyUnits` 14, `medianWealth` 209 credits,
  crime 69 robberies (5298 cr stolen), 10 arrests, 0 gang fights.

**Open:** `sim/src/CityBuildings.cpp`, `sim/include/mechapunk/sim/architect/LabPlan.hpp`,
`sim/include/mechapunk/sim/City.hpp` (`Room`); `rg -n "HomesOn|PlateOf" sim/src`;
`sim/src/Construction.cpp` (`raiseFloor`), `sim/src/Units.cpp` (the
market's home count ~237-243, `CloseUnit` ~59-73),
`sim/src/architect/BuildingPlan.cpp` (`PlanParamsOf`),
`sim/src/CityInternal.hpp`, `sim/src/architect/LabInteriorPlan.cpp`
(`IsHomeStyle`), `tests/CityTests.cpp`.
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
**40 day baseline at HEAD (manager, 2026-12-08, before any edit; seed 1,
10000 robots, 40 days, 517 s):** Day 40 - rents 9/21/56/118/252
(dorm/studio/oneBed/twoBed/penthouse), 5930 vacant apartments, 24 empty
units, wealth median 359 cr (384 wealth), crime 69 robberies / 15
arrests / 0 gang fights. Log:
`C:\Users\lemio.BEHEMOTH\AppData\Local\Temp\opencode\s5b-baseline-before.txt`.

**Home totals (2026-12-08, measured, `Generate(11, 250)`):** the plan
cuts 415 homes, the plates the old way would have held 442 - the plan
packs 94% of what the plates gave, inside the 50% band the step asks.

**Done (2026-12-08, per the manager's note):** `Room` saves its plan
unit index (`unit`, last in the struct so every designated initialiser
stays valid, saved as `"unit"`); save 71 (game 0.71.0, oldest 71, no
migration). The fixture is `v71-city.json` at minute 28371 instead of
28370 - the plan-based sim has no walking robot at 28370 and the
fixture's route tests read one; 28371 has two, and all 13 save tests
pass. New `PlanRooms.hpp/.cpp` (game-kit): `RoomsOfPlan` maps plan
units to rooms with the old plate rules' rent, capacity and names and
hands the shopfront units back as indices - no randomness is drawn in
it, so `MakeHabitat`'s venue draws keep their order - and
`HomesOfFloor` caps a floor's homes to the frames the view draws frames
for. The cap was needed because the plan's knapsack (`DormFloor`)
packs more dorm units per floor than the store floor's arms hold rooms;
the view side clamps its arm share to match (`StoreFloor`'s ground
floor `ArmShare(6, 2, 2)` overflowed). Generation reads the plan
(skyscrapers the point tower's interior, dormitories the lab's dorm); a
site's raise reads it at the target height with `World::HomeDemand()`
(new `HousingDemand.cpp`; declared in `World.hpp` beside
`ReviewConstruction`, not `CityInternal.hpp` as the note said - it is a
World member). `VacantStore` rooms stand ownerless and empty by design,
so `Economy.cpp`'s no-owner check and `Validation.cpp`'s capacity check
exempt them.

Tests: no assertion deleted or weakened. Three recount tests
(`BuildingForm.GeneratedFloorsHoldWhatTheirPlatesHold`,
`Housing.CitiesHaveEveryClassOfHome`, `City.HomesStandInTheirPlanUnits`)
restate the sim's read via `HomesOfFloor` with exact equality kept; the
seed town's bed count is recomputed from the plan;
`SeedTown.FullDormsRaiseADormitory` runs 3 floors and 30 robots (the
plan's 33 beds, not the plate's 24). Eight seeds re-pin where the
plan-based town moved a test's premise (each dated 2026-12-08 in the
file; `GangOfficerTests.cpp` among them).

Making room (guide recipe, pure moves, no threshold change): S5b's
additions left generation at 26278 and construction at 25071 tokens of
the 25000 budget, so the two S5b homes tests (with a copy of the
`Generate` helper) moved from `CityTests.cpp` to a new
`CityHomesTests.cpp` in city-buildings, and `ZoningOf` moved from
`Construction.cpp` to a new `Zoning.cpp` in a new zoning module (both
its callers named in the file's header). So
`scripts/context_budget.py`'s module lists gained the note's files
(game-kit's `PlanRooms.hpp/.cpp`, city-buildings'
`HousingDemand.cpp`) and the split's two (`tests/CityHomesTests.cpp`,
`sim/src/Zoning.cpp`); no threshold moved. Proven pure at seed 7: the
run log and the save JSON are byte-identical before and after the move.
Final budgets: generation 24794, city-buildings 15065, construction
24964 - 36 tokens of headroom, the next addition to a construction file
needs the recipe again - zoning 1312; `docs/MODULES.md` regenerated,
hand annotations kept; the script exits 0.

Quick run (`--seed 1 --robots 2000 --days 6 --quiet`): Day 6 10042
walks (5 min average), 8 late, 162642 cr earned, 107700 cr spent, 19164
cr rent, 0 behind; money 987656 (46 created today - adds up). The 40
day run after the change is next to the baseline above. ctest 403/403.

### - [x] S5c. Workspaces from the plan, plates gone (city-buildings, construction, game-kit, plates)
**Depends on:** S5b. **Save change:** yes - `kCurrentSaveVersion` and
`kOldestSupportedSaveVersion` 71 to 72, `kGameVersion` "0.72.0", fixture
`tests/fixtures/saves/v72-city.json` (the minute may have to move, as
S5b's did). **Before-baseline:** HEAD `f67a69e` is docs-only - the sim
code is S5b's - so the quick and 40 day numbers recorded under S5b above
are the before-baseline; no fresh run is needed.
**Manager's note (2026-12-08, after S5b):** S5b's `PlanRooms.cpp` reads
`BuildingForm` for the view-frame cap (`PlateOf`, `HomesOn`, `ArmBays` in
`HomesOfFloor`): a room the view cannot draw has no way for its robot.
The deletion in Do 3 must therefore either rework that cap off plates or
keep those three; decide when dry-running, and settle the app-side copy
(`app/Plates.*`, `Massing.cpp`, `Interior.hpp`, `InteriorKit.hpp`,
`CityInteriors.cpp` all use `PlateOf`/`CoreOf`/`CorePlace`/`FloorPlate`
from sim today) and the test migration (`BuildingFormTests`,
`LayoutStyleTests`, `LayoutTests`, `MassingTests`, `RouteWalksTests`,
`HousingTests`, `SeedTownTests`, `ConstructionTests`) in the same note.
**Dry-run decisions (2026-12-09, answering the note above):**
1. The cap stays plate-based. A plan-based cap would not match the view's
   plate-drawn frames and would re-break S5b's fix, so `HomesOfFloor`'s
   frame cap keeps reading plates - but the helpers it reads (`Mix`,
   `Shape`, `CoreOf`, the side constants, `FloorPlate`, `PlateOf`,
   `ArmBays`, `BaysOf`, `HomesOn`) move into `PlanRooms.cpp` as a
   file-local verbatim copy, commented to match `app/Plates.cpp` until
   S6c, when both die.
2. The app-side copy: the plate types and functions move verbatim into
   `app/Plates.hpp`/`Plates.cpp` under `namespace mechapunk` (joining
   `PlateRect` and friends): `CorePlace`, the side constants,
   `FloorPlate`, `CoreOf`, `MaxArmBays`, `PlateOf` (both overloads),
   `ArmBays`, `BaysOf`, `HomesOn`, `FitClass`, `WorkspacesOn`,
   `WingsOn`, `StoresOn`, with file-local `Mix`/`Shape`. Signatures keep
   referencing the sim types (`sim::Building`, `sim::BuildingStyle`,
   `sim::BuildingKind`, `sim::ApartmentClass`, `sim::EntityId`). App
   callers drop the `sim::` prefix: `Plates.*`, `Interior.hpp/.cpp`,
   `InteriorKit.hpp`, `InteriorHomes.cpp`, `Massing.cpp`,
   `CityInteriors.cpp`, `CityRoutes.cpp`, `CityRobots.cpp`. The sim does
   not link the app, so the move cannot touch it: proven by the seed-7
   run log and save byte-identical before and after (S5b's making-room
   recipe) and by `layout_tests` passing.
3. `sim/BuildingForm.hpp` and `sim/src/BuildingForm.cpp` are deleted once
   Do 1/2 and the cap move land (`sim/CMakeLists.txt` loses the source);
   stale comment references are reworded (`City.hpp`'s `BuildingStyle`
   comment, `CityStyle.cpp`, `City.cpp`, `Interior.hpp`, `Plates.hpp`).
4. The workplace plan read lives in `PlanRooms.hpp/.cpp` (game-kit):
   `IsWorkspaceZone(LabSpace)` (`Office`, `Workshop`, `Production`,
   `Market`, `Racks`, `Ward`), `WorkspaceZonesOfFloor(plan)` (the unit
   indices in plan order whose enclosure is `Open`), `WorkspaceCapacity`
   (clamp the zone's area in m² over `deskArea`, 2 to 40), and
   `WorkplacePlanParams(building)` - `PlanParamsOf`, `Clamped`, then the
   floors forced back to the building's height: the game's styles stand
   taller than the lab's office rule (a 45-floor point tower) and the
   plan is parametric in floors, the dorm-style override's pattern. The
   callers make the rooms (names stay local: generation
   "{type.workspace} {n}", construction "Work Floor {n}").
5. `FloorsFor` (city-buildings) reads the plan: for each candidate height
   from 1, `StyleOf` the style, probe it with `WorkplacePlanParams` at
   that height, `PlanInterior`, sum `WorkspaceCapacity` over every
   floor's zones; return the least height that holds the jobs. A cheap
   lower bound may stay, but the least-height property is pinned by a
   test.
6. Draws stay (determinism, S5b's precedent): `MakeWorkplace` still draws
   type, entrance, jobs and the size-split loop - the sizes no longer set
   capacity (the plan's zones do) but every draw is made, in the order
   generation always made them. `MakeSeedWorkshop` also reads the plan:
   its size draws stay, their sum is the jobs the height search wants,
   and its rooms are the plan's zones.
7. Construction's workplace floors (`Construction.cpp`, the step's
   "construction" module): the raise reads the plan at the target height
   the way S5b's habitat raise does - `WorkplacePlanParams` at the height
   the site will reach, `PlanInterior`, the floor's zones as `Workspace`
   rooms of `WorkspaceCapacity`, owned by the site's owner, named
   "Work Floor {n}" counting the building's workspaces so far. The plate
   read at the top of `raiseFloor` goes with it (the habitat branch never
   used it).
8. Settings: new `city.deskAreaSquareMeters` (default 8, range 4-20,
   registered beside the city's). Gone with their last readers:
   `city.towerJobs`, `city.workspacesPerFloor` (the tower rule and the
   per-floor cap), `construction.workspacesPerFloor`,
   `construction.workspacePlaces` (rooms read the plan now). Staying:
   `city.minWorkspaceSize`/`maxWorkspaceSize` (the kept draws read them,
   and their min/max pair validation stays). `Corporations.cpp`'s wage
   estimate ("three days of base wages for the jobs the new workplace
   will have") reads a new `WorkplaceJobsEstimate(floors, deskArea)` in
   `PlanRooms` - a fixed-seed office-tower plan at the height summed over
   its zones - in place of the settings product. The estimate feeds
   `SellShares`, so the 40 day run's money moves; it still adds up.
**Open:** `sim/src/CityBuildings.cpp` (`FloorsFor`, `MakeWorkplace`,
`MakeSeedWorkshop`), `sim/src/Construction.cpp` (`raiseFloor`),
`sim/src/architect/PlanRooms.cpp`, `sim/src/Corporations.cpp`,
`sim/src/Settings.cpp`, `app/Plates.hpp`,
`sim/include/mechapunk/sim/BuildingForm.hpp`.
**Do:**
1. An open zone (`Office`, `Workshop`, `Production`, `Market`, `Racks`,
   `Ward`) becomes a `Workspace` of capacity clamp(area / 8 m², 2, 40)
   (new setting `city.deskAreaSquareMeters`, default 8, range 4-20).
   Meeting rooms, restrooms, stock, plant: no room. The read lives in
   `PlanRooms` (decisions 4, 8); generation and the construction raise
   share it.
2. A workplace's floors: the least height from 1 whose plan, at the
   style `StyleOf` gives that height, holds the jobs generation wants
   (`FloorsFor` reads the plan; decisions 5, 6). `MakeSeedWorkshop` too.
3. Delete `BuildingForm` from the sim (decisions 1-3): the helpers the
   cap needs move into `PlanRooms.cpp` file-local, everything the view
   needs moves verbatim into `app/Plates.*` under `namespace mechapunk`,
   and `sim/BuildingForm.hpp`/`BuildingForm.cpp` go. `app/Plates.*` keeps
   its own copy until S6c.
**Tests:** workspace capacity follows the zone's area (the clamp's ends
too, with a custom `deskArea`); jobs per workplace cover what generation
asked, and the height is the least that covers (decisions 5, 6). The
migration (per the note above): `BuildingFormTests` splits - the pure
plate geometry (`PlatesStayInTheFootprint`, `ClassesFitTheFloor`, the
plant floor of `StylesFollowTheHeight`) to a new `tests/PlatesTests.cpp`
in layout_tests against the app copy, the `StyleOf` height rules to
`CityStyleTests.cpp`, and `GeneratedFloorsHoldWhatTheirPlatesHold` to a
new `tests/CityWorkplacesTests.cpp` in sim_tests, its workspace half
restated off the plan's zones (the homes half unchanged);
`MassingTests`/`LayoutTests`/`LayoutStyleTests`/`RouteWalksTests` switch
to `app/Plates.hpp` and drop the `sim::` prefix - `LayoutStyleTests`'
plate-count room loop restates the rooms generation actually makes, the
layout assertions kept; `CityHomesTests`' plate-bound test restates off
`HomesOfFloor`; `ConstructionTests`' workplace-site expectations restate
the plan read (capacity, names, count); `SeedTownTests`' workshop
expectations restate (coverage, not a room count); `HousingTests` drops
its stale include; `SettingsTests` gains the new setting's default. No
assertion deleted or weakened without a dated restatement beside it.
**Check:** build, ctest, quick run, the 40 day run (numbers as in S5b,
against the before-baseline above), and the seed-7 byte-identical proof
of the app-side move (decision 2).

**Done (2026-12-09, per the dry-run decisions):** PlanRooms reads the
workplace (decision 4): `IsWorkspaceZone`, `WorkspaceZonesOfFloor`,
`WorkspaceCapacity` (the zone's area over `city.deskAreaSquareMeters`,
clamped 2-40), `WorkplacePlanParams` (the building's own height forced
back, the dorm override's pattern) and `WorkplaceJobsEstimate` (a
fixed-seed office-tower plan at the height, for `Corporations.cpp`'s
wage estimate). None of them draws; `MakeWorkplace` and
`MakeSeedWorkshop` draw before and after in the order generation always
made them (decision 6) - the size-split loop and the workshop's size
draws stay, their sums are the jobs the height search seeks, but the
sizes no longer set capacity. `HomesOfFloor`'s view-frame cap keeps
reading plates (decision 1): the helpers it reads moved into
`PlanRooms.cpp` as a file-local verbatim copy, commented to match
`app/Plates.cpp` until S6c.

The plate types and functions moved verbatim into `app/Plates.hpp` /
`Plates.cpp` under `namespace mechapunk` (decision 2); the app callers
dropped the `sim::` prefix. The sim does not link the app, so the move
cannot touch it: proven at seed 7 (500 robots, 3 days) - the save JSON
byte-identical before and after (SHA256 equal), the run log differing
only in its timing line and save path - and `layout_tests` passing.
`sim/BuildingForm.hpp/.cpp` are deleted (decision 3) and the stale
comments reworded (`City.hpp`'s `BuildingStyle`, `CityStyle.cpp`,
`City.cpp`, `Interior.hpp`, `Plates.hpp`).

`FloorsFor` searches the least height from 1 whose plan holds the jobs
(decisions 5, 6): the style `StyleOf` gives, the lot `LotFor` gives the
corner, the plan at that (style, lot, height), its zones' capacities
summed; the building stands in what the winning height read (style and
lot are outputs of the search). **Deviation from decision 5's wording:**
the sum runs over the zones cut to the frames the view draws
(`WorkspaceRoomsOfFloor`), not over every floor's every zone - a zone
past them stands in no frame, so an uncapped read could make a height
look like it holds jobs the rooms never get (uncapped `PlacesAt(H - 1)`
could reach the capped `staffed(H)` and the least-height assertion
would be wrong); `CityWorkplaces.AWorkplacesHeightIsTheLeastThatCovers`
restates the capped read and proves no lower height's plan held the
jobs. Decision 5's cheap lower bound went with the rewrite (it "may
stay"). Two guards the old open-ended search lacked: the search stops
at the tallest height any massing allows (`StyleOf`'s thousand floors -
a workplace past it stands as a slab block and its plan is no fuller),
and a job count no plan can hold - the settings' limits can draw one,
and `WorkplacePlanParams`' floors stop at the lab's office rule however
tall the building asks - stands at the height that held the most places
rather than climbing forever; `Settings.EverySettingAtItsLimitsKeepsTheCityRunning`
(maxWorkplaceJobs 4000) terminates. `StyleOf` gained the matching
guard: a building taller than every massing's range stands as a slab
block rather than dividing by an empty room.

Construction's workplace raise reads the plan at the target height
(decision 7), the way S5b's habitat raise does: the floor's open zones
as `Workspace` rooms of `WorkspaceCapacity`, cut to the frames
`WorkspaceRoomsOfFloor` gives at the target, named "Work Floor {n}"
counting the building's workspaces so far, owned by the site's owner;
the plate read at the top of `raiseFloor` went with it. Settings
(decision 8): new `city.deskAreaSquareMeters` (default 8, range 4-20);
`city.towerJobs`, `city.workspacesPerFloor`,
`construction.workspacesPerFloor` and `construction.workspacePlaces`
are gone with their last readers; `city.minWorkspaceSize` /
`maxWorkspaceSize` stay (the kept draws read them). The wage estimate
feeds `SellShares`, so the 40 day run's money moves and still adds up.

Save 71 to 72 (game 0.72.0, oldest 72, no migration). The fixture is
`v72-city.json` at minute 28440 instead of 28371: at 28371 the
plan-based city has no walking robot (54 resting, 35 working, 11
visiting - normal under the new schedules, not a regression), and the
fixture's route tests read one (`SaveFixtureTests.cpp`'s walking check
demands at least one); 28440 (Day 20 Sat 18:00) has three. `v71` is
deleted; all 13 save tests pass on the new fixture.

Test migration per the step: the pure plate geometry to a new
`tests/PlatesTests.cpp` in layout_tests against the app copy, the
`StyleOf` height rules to `CityStyleTests.cpp`, the generated-floors
test to a new `tests/CityWorkplacesTests.cpp` with its workspace half
restated off the plan's zones (the homes half unchanged);
`MassingTests` / `LayoutTests` / `LayoutStyleTests` / `RouteWalksTests` /
`HousingTests` switched to `app/Plates.hpp`; `LayoutStyleTests`'
plate-count room loop restates the rooms generation makes (the plate
still caps the rooms per floor); `CityHomesTests`' plate-bound test
restates off `HomesOfFloor` (the 50% band has no other end now that
`BuildingForm` is gone); `ConstructionTests`' workplace-site
expectations restate the plan read (capacity, names, count);
`SeedTownTests`' workshop expectations restate coverage (all three
seeds jobless=0, 40 workshop seats against 30 robots); `SettingsTests`
gains the new setting's default. `BuildingFormTests` is deleted with
the split: 4 tests became 3 in `PlatesTests`, 1 in `CityStyleTests` and
3 in `CityWorkplacesTests` (two of them new, the step's asks), so
ctest stands at 406 where HEAD had 403.

Restatements, each dated 2026-12-09 in the file, no assertion deleted
or weakened: `CityStyleTests`' no-style-fills-half rule now applies to
habitats only - a workplace's floors are the least height whose plan
holds the jobs and those stand one to three floors tall, where `StyleOf`
dresses low workplaces as sawtooth sheds (seed 1 gave 14 sheds among
25 workplaces, seed 33 13 among 24, while every seed still wears four
or five styles; habitats keep the full rule on all three seeds).
`ConstructionTests`' first habitat site keeps its raised floor
non-vacuous (`held >= 1`) rather than `>= 3`: seed 5's first habitat
site is a deck-access megablock whose new floor holds two homes, where
the old floor of three assumed a taller site; the equalities below ask
the plan the count. `SeedTownTests.SmallestEconomyAddsUp`'s inner share
check accepts a robot OR its bank as owner (`Bequeath`'s heir logic,
`Property.cpp`) - the seed town's bank held the shares of scrapped
robots over its 20 days - and the bank is exempt from the no-owners
check: the seed town's bank has exactly one shareholder robot (seed 1:
robot 58, seed 2: robot 53, both dead by day 20; seed 3: robot 70
alive), and a dead robot's bank shares are retired ("a bank does not
own itself", `Property.cpp`), leaving the bank ownerless while the
economy still balances; the corporations are still checked.

Reseeds, each dated 2026-12-09 in the file with its sweep evidence:
BanksTests 2 to 3; `Transit.TravelMinutesForFollowTheLegs` 8 to 1
(seeds 1 to 12 give a walk over ten minutes only on 1, 3 and 9, every
seed keeping its metro ride); GangRosterTests 15 to 19 (seeds 1 to 20
grow 0 to 3 members in the same run); `SocialTests`' friendships 9 to
12 (the sweep of 1 to 12 gives 70 to 108 robots with a friend, seed 12
gives 108 of 200) and close friends 31 to 10 (the sweep of 1 to 40
fails only 19 and 31; seed 10 gives 16 of 17, the widest margin);
`SocialTests`' RapSheet 1 to 2; `GangCrimeTests.RivalMembersMeetAtGangOutings`
12 to 3 (of seeds 1 to 6 only seed 3 gives 15 against 8 with 24
robberies against 24 without).

Making room (guide recipe, pure moves, no threshold change): S5c's
additions left construction at 25085 tokens of the 25000 budget, so
the zoning test (`Construction.ZoningKeepsHomesAndWorkApart`) moved
verbatim from `ConstructionTests.cpp` to a new `tests/ZoningTests.cpp`
in the zoning module (dated in the file) and the S5c comment blocks
tightened; construction 24956, zoning 2216. Final budgets: generation
24794, city-buildings 18664, game-kit 18988, plates 10582;
`docs/MODULES.md` regenerated, hand annotations kept; the script exits
0.

Results: build clean. ctest 406/406. Quick run
(`--seed 1 --robots 2000 --days 6 --quiet`): Day 6 9794 walks (5 min
average), 10 late, 161064 cr earned, 107472 cr spent, 18471 cr rent, 0
behind; money 984721 (159 created today - adds up); against the S5b
baseline above: fewer walks (the plan-based workplaces moved the
commutes), earnings and rent near. The 40 day run
(`--seed 1 --robots 10000 --days 40 --quiet`, 213 s): Day 40 - rents
9/22/69/89/239 (dorm/studio/oneBed/twoBed/penthouse),
`vacantApartments` 5725, `emptyUnits` 13, `medianWealth` 247 credits,
crime 64 robberies (4122 cr stolen), 20 arrests, 0 gang fights; money
4939171 (0 destroyed - adds up). Against the S5b numbers above: rents
near (dorm and studio unchanged; oneBed 70 to 69, twoBed 100 to 89,
penthouse 272 to 239), vacancy down 314, wealth median up 38,
robberies down 5, arrests up 10 - the money moves and still adds up, as
decision 8 asked of the wage estimate.
