# Task S: the game builds with the lab's kit

Status: S0-S2 done 2026-12-07 (the game draws closed buildings with the
kit; not yet seen in the game); S3 done 2026-12-08 (the architect's plan
lives in the sim, `docs/tasks/S3-architect-in-sim.md`); S4a done
2026-12-08 (buildings save their lot and the view stands them on it;
`docs/tasks/S4-lots-and-rooms.md`), S5a done 2026-12-08 (a dormitory is a
style; only the seed dorm wears it until S6's rooms), S5b done 2026-12-08
(homes and stores come from the plan; rooms save their unit; empty shop
units stand until a chain opens them), S5c done 2026-12-09 (workspaces
come from the plan; the sim's plates are gone, the view's plate copy in
`app/Plates.*` until S6c), S6a done 2026-12-09 (a raised habitat's floors
record the demand their plan was cut with; save 73), S6b-S6f done
2026-12-11 (the cutaway is the lab's; the old floor plans are gone),
S7a-S7c done 2026-12-11 (demolition, moving out, the owner's rule;
`docs/tasks/S7-redevelopment.md`), S8 cut 2026-12-12 (the venue styles;
`docs/tasks/S8-venue-styles.md`), S8a-S8d done 2026-12-12 (saves 77 and 78;
not yet seen in the game) - task S is finished.
Save version: 78.
Follows task R
(its file, with the lab's history, is in git history:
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

**Steps:** cut on 2026-12-07 into their own files, in this order (each
file's steps name what they depend on):
- `docs/tasks/S3-architect-in-sim.md`: S3a split the plan from the pieces,
  S3b move it into the sim.
- `docs/tasks/S4-lots-and-rooms.md`: S4a lots, S5a dorm style, S5b homes
  and stores from the plan, S5c workspaces from the plan.
- `docs/tasks/S6-inside-view.md`: S6a the plan's cut demand is saved,
  S6b the cutaway draws the plan, S6c robots at the furniture, S6d ways,
  S6e the cutaway on the kit's massing, the lamps and the lift cars,
  S6f the old floor plans go.
- `docs/tasks/S7-redevelopment.md`: S7a demolition, S7b moving out, S7c the
  owner's rule.
- `docs/tasks/S8-venue-styles.md`: S8a bigger blocks, S8b the six workplace
  venue styles, S8c cinema and theater venue buildings, S8d those two in
  the view (cut 2026-12-12; the user's decisions are in its file).
