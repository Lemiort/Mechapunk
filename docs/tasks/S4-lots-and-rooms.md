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
