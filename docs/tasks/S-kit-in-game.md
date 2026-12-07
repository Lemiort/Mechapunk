# Task S: the game builds with the lab's kit

Status: planned 2026-12-07 with the user, not dispatched. Save version
before: 67. Follows task R (its file, with the lab's history, is in git history:
`git log -- docs/tasks/R-buildings.md`).

## What and why

The building lab (`mechapunk-buildings`, `app/BuildingKit.hpp`) builds
buildings from elemental pieces (slabs, piers, recessed glass, Forma
windows, ornaments, neon) and plans their interiors as an architect's
problem (`app/LabInterior.hpp`). The game still draws boxes with panes
(`app/Massing.cpp`, `app/CityMassing.cpp`). This task brings the kit into
the game in small steps, the sim untouched until the last phase.

The one rule that shapes every step: **the outside, the inside and the
robots' ways must agree** (task R's rule; guide rule "no teleporting
robots"). Robots stand at points of the game's floor plans (`PlanFloor`,
`WayOut`, `Flights`, `ElevatorDoor` in `app/Interior.hpp`), which come
from the sim's plates (`sim/include/mechapunk/sim/BuildingForm.hpp`: 26 x 22 m, 3.2 m floors,
3.5 m bays from the core). The kit works on a 1 m tile grid with its own
floor heights. So:
- The kit always builds game buildings at **3.2 m a floor**
  (`kFloorHeightMeters`), whatever its style's default.
- The kit's street door stands where the game's lobby door is (the core's
  middle), so a robot walks in through a door, not a wall.
- Until phase S3, a building that is **opened** (the cutaway) is drawn the
  old way (R4); only closed buildings in the city view wear the kit. The
  shape may change when a building is opened: accepted until S3.

User decisions (2026-12-07):
- Remove the Stacked and Staggered styles (a save change; old saves stop
  loading, rule 3: no migration).
- Exteriors first, then lots, then interiors from the architect, then the
  new venue styles.

## Steps

### - [x] S0. Remove Stacked and Staggered (generation, saves, view-massing)
**Depends on:** nothing. **Save change:** yes, v68 (oldest 68).
**Open:** `sim/include/mechapunk/sim/City.hpp` (`rg -n "enum class BuildingStyle" -A 12`),
`sim/src/CityStyle.cpp`, `sim/src/BuildingForm.cpp`, `sim/src/Save.cpp`
(`rg -n "BuildingStyle|kSaveVersion|kOldestSupported" sim/src/Save.cpp sim/include`),
`app/Massing.cpp` (`rg -n "Stacked|Staggered" app`), and the tests
`rg -ln "Stacked|Staggered" tests` lists.
**Do:**
1. Delete `Stacked` and `Staggered` from `BuildingStyle`, from both
   tables in `CityStyle.cpp` (the other entries keep their weights), from
   `StyleName`, from `Shape` and `CoreOf` in `BuildingForm.cpp`, from
   the glaze meta in `Save.cpp` and from every `switch` in `app/`.
2. Save version 68, `kOldestSupportedSaveVersion` 68, game version 0.68.0;
   replace the fixture (`tests/fixtures/`, as R1 did with `v64-city.json`)
   and the tests that name the old fixture.
3. Tests that loop over styles lose the two; a test that changed because the
   city changed is re-seeded with a comment saying so (as in R1).
**Tests:** ctest. **Check:** the quick run
`build/build/Release/mechapunk-sim.exe --seed 1 --robots 2000 --days 6 --quiet`
ends without errors.

### - [x] S1. A game building as kit params (new module game-kit)
**Depends on:** S0. **Save change:** no.
**Open:** `app/BuildingKit.hpp`, `app/BuildingStyles.cpp`
(`rg -n "kRules|DefaultsOf|Clamped" app/BuildingStyles.cpp` and the table
above `RulesOf`), `app/Plates.hpp`, `sim/include/mechapunk/sim/BuildingForm.hpp`,
`sim/include/mechapunk/sim/City.hpp` (`Building`, `Room`), `app/Interior.hpp`
(`kFloorHeightMeters`).
**Do:**
1. New `app/GameKit.hpp` / `app/GameKit.cpp` in `mechapunk_layout`
   (CMakeLists.txt), module "game-kit" in `docs/MODULES.md` and
   `scripts/context_budget.py`: `KitParams KitOf(const sim::Building& building)`.
2. Style: a habitat whose floor 1 holds dorm rooms is `LabStyle::Dorm`;
   otherwise habitat Slab, Setback, Terraced, Gallery, PointTower,
   Skyscraper, TwinTowers map to the lab style of the same name. Workplaces:
   Shed to Shed, Skyscraper to Skyscraper, every other style to OfficeTower.
3. Lot 26 x 22 (`lotWidth` 26 along the street, `lotDepth` 22),
   `floors` the building's, `seed` its id, `floorHeight` 3.2 (the
   constant, not a literal), `interiors` off, everything else the style's
   `DefaultsOf`.
4. Widen a style's lot or floor range in the rules table where `Clamped`
   would change 26 x 22 or the game's floor count (the game's `StyleOf`
   ranges are in `sim/src/CityStyle.cpp`).
5. The street door: find where the kit puts the front door
   (`rg -n "Portal" app/BuildingOrnaments.cpp app/BuildingKitInternal.hpp`).
   Add `std::optional<float> doorX` to `KitParams` (lot meters, unset: the
   kit's own choice) and use it there; `KitOf` sets it to
   `CoreMiddle(sim::CoreOf(style))` moved into lot meters (+13).
**Tests** (new `tests/GameKitTests.cpp` in `layout_tests`): for every style,
kind and 1 to 40 floors that `StyleOf` can give: `Clamped(KitOf(b))` keeps
the lot, floors and 3.2 m; the same building gives the same pieces twice;
the portal's middle x is within 0.5 m of the game's lobby door; no piece
stands outside the 26 x 22 footprint by more than 1.5 m (signs, sills).
**Check:** ctest.

**Done (2026-12-07):** the home and office styles' rules now take in 26 x 22
and 1 to 40 floors (skyscraper from 16, twin towers from 8, deck access to
16, sheds to 3); a setback or terraced block whose lot is too shallow for
another step keeps its last tier to the roof (a terrace no shallower than
12 m) instead of stopping short. Blade signs and their frames hang 2 m out,
so the footprint test allows 2 m, not 1.5.

### - [x] S2. The city view draws closed buildings with the kit (view-massing)
**Depends on:** S1. **Save change:** no.
**Open:** `app/CityMassing.cpp`, `app/CityView.hpp` (`rg -n "MassingBlocks|AddFacade|AddRoof|BuildingShape" app/CityView.hpp`),
`app/GameKit.hpp`, `app/BuildingLab.cpp` only for how pieces become draws
(`rg -n "KindColor|Ornament|OrnamentName|LoadModel" app/BuildingLab.cpp`).
**Do:**
1. Move the lab's piece colours (`KindColor` and the neon colour) into
   `app/KitLook.hpp` / `app/KitLook.cpp`, used by the lab and the game.
2. For a finished building, `GenerateBuilding(KitOf(building))` replaces
   `MassingBlocks`, `AddFacade` and `AddRoof`: each piece turned with
   `Place` (pieces are centred on the lot with +z toward the street, as the
   plans), ornaments as their meshes (`assets/models/deco/`, loaded once).
   Lit windows at night: a hash of building, floor and piece index, as
   `AddFacade` does now.
3. Cost: a building has thousands of pieces. Merge each building's plain
   boxes of one material into one mesh, and draw each ornament mesh
   instanced, so a building costs at most one draw per material plus one
   per ornament kind. Build a building's meshes once, when it is finished
   (not every frame).
4. Opened buildings (the cutaway, `SubmitInterior`) and sites under
   construction stay as they are.
**Tests:** a layout test counts draws per building for every style (at
most materials + ornament kinds). **Check:** ctest; the user looks at it in
the game (no screenshots without their word); load time of seed 1 at 2000
robots no more than 1.5 times what it was (time the start-up in the log).

**Done (2026-12-07):** `KitLook` (module game-kit) holds the colours, the
neon, the lit windows and the ornament fitting, used by the lab and the
view; `LookOf` turns a building's pieces into draws. The view pushes them as
statics owned by the building, so the existing batching makes one instanced
draw per mesh and material a building (at most 27 for seed 1; the test
holds every style to materials + ornament meshes and 40). Instancing, not
merged meshes: the same vertices drawn, less memory. Seed 1 at 2000 robots:
118 buildings, 142 000 pieces, 1 812 batches, 45 ms to generate and dress
them all (measured in a test, not the game's log; the user times the game).
The building's high sign panel went (it stood on the old massing); its neon
light stays. `Massing.cpp` now only gives the cutaway's blocks and the sign
height, until S3. Not seen in the game yet.

### S3 and later (decided 2026-12-07, steps not cut yet)

**Decisions (the user, 2026-12-07):**
- One description for sim and view: the architect's units are the sim's
  rooms. The game's inside view becomes the lab's cutaway. It switches
  when the sim's rooms come from the units, not before.
- Lots of varied size come in the same pass as the rooms (the user left
  it to Claude; chosen so homes per building are re-balanced once, not
  twice).
- The home mix of a new building comes from the housing market (what is
  short), not the lab's sliders.
- **Redevelopment:** an owner demolishes an old building and builds a
  newer, higher one when it pays. Demolition and construction both cost
  money. The rule: the extra rent the new building earns, while demand
  for it holds, covers demolition, construction and the rent lost while
  the plot stands empty and the new floors go up. Residents and workers
  of the old building move out first.
- Architecture is not selectable: no picking of walls, doors or
  furniture. Robots and their belongings may become selectable later
  (not now).

**Lot rules (the user, 2026-12-07, from task R):** a building takes a
rectangle of 1 m tiles, like a lot in a city builder. Each style has a
least lot (no 1 x 1 buildings); some have one fixed size (the police
station); simple blocks such as dorms take any size from their least; the
architect decides the layout (a luxury tower in the middle of a podium
that fills the lot). The lab's `StyleRules` hold the ranges.

**Outline (to be cut into steps, each with a dry run):**
- **S3. The architect in the sim:** the planning half of the kit (masses,
  `PlanInterior`, `PlanWorkInterior`, units and room rectangles) moves to
  the sim library with plain structs instead of glm; pieces and furniture
  stay in the app. A pure move: the lab looks the same.
- **S4. Lots:** buildings on lots of varied size on the 1 m grid, each style
  within its lot rules; plots can be joined for big styles. Save change.
- **S5. Rooms from units:** a building's homes, dorm beds, shops and
  workspaces come from the architect's units floor by floor; the home mix
  from the housing market; the plates (`BuildingForm`, `HomesOn`) go.
  Save change; the 40 day run at 10000 robots.
- **S6. The inside view is the lab's cutaway:** walls, doors, stairs,
  railings and furniture of the open floor, cut at sill height; robots
  stand at the units' furniture and walk the plan's corridors, stairs and
  lifts; the old `Interior*.cpp` and `Plates` go. Rooms (units) stay
  pickable as now; architecture is not.
- **S7. Demolition and redevelopment:** demolition as a project with a
  price and nights; the owner's rule above; tenants and workers moved out;
  a taller building raised in its place. Save change; the 40 day run.
- **S8. New venue styles in the game:** mall, mini-market, cinema, theater,
  police station, hospital, warehouse, factory, with the lab's interiors.
