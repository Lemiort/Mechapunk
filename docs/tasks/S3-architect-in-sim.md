# Task S3: the architect in the simulation

Part of task S (`docs/tasks/S-kit-in-game.md`: the decisions). The building
lab's architect - the massing of a style on its lot and the floor plans
(`PlanInterior`, `PlanWorkInterior`: units and rooms as rectangles) - moves
into the sim library, so the sim can take its rooms from it in S5. The
pieces (walls, windows, ornaments, furniture as `KitPiece`, which use glm)
stay in the app. Both steps are pure moves: the lab and the game look and
run exactly as before.

Every step has: **Module**, **Depends on**, **Save change**, **Open** (the
only files to read in full; `rg` for parts of big files), **Do**, **Tests**,
**Check**. Read `docs/IMPLEMENTATION_GUIDE.md` first (build, checks, rules,
how to make room in a module). One step, one commit; tick it in this file.

## Steps

### - [x] S3a. Split the plan from the pieces (building-kit, lab-*)
**Depends on:** S2. **Save change:** no.
**Done (2026-12-07):** `KitPlan.hpp`, `KitFloorplate.hpp` and `LabPlan.hpp`
created as the step describes; `StairOf`/`StairWell` moved from
`LabInteriorWalls.cpp` to `LabInteriorPlan.cpp` (nothing else had to move;
the six planning files make no `KitPiece`s); `BuildingKit.cpp` now includes
`LabPlan.hpp` for `HasInterior`; the helper headers include only
`KitFloorplate.hpp` and `LabPlan.hpp`. `lab-interior` would have gone over
25k with both halves listed, so `LabInteriorPlan.cpp` plus the three plan
headers got their own module `lab-plan` (13k) and `lab-interior` (17k) keeps
walls and tests. Throwaway dump (every piece's exact float bits, kind,
floor, ornament, facing for `DefaultsOf` of all 18 styles, seeds 1-3):
before SHA256 `CE84B1BB…F0855`, after the same, 42,179,883 bytes -
byte-identical; the test was deleted. Build clean, ContextBudget passes,
ctest 398/398. Nothing left.
**Manager's note (2026-12-07):** every anchor above verified by rg (the
declaration lists of `BuildingKit.hpp` and `LabInterior.hpp` were compared
against this step; the four planning functions added above and `kHomeWindows`
were the gaps found). The six planning files hold no `KitPiece` at all, so
nothing has to move to `LabInteriorWalls.cpp` except possibly nothing;
`StairOf`/`StairWell` are defined in `LabInteriorWalls.cpp` (lines 394 and
431) and move to `LabInteriorPlan.cpp`. The budget passes (largest module
`lab-interior` 24.9k); splitting `BuildingKit.hpp` and `LabInterior.hpp`
keeps each module's total the same when a module lists both halves.
**Open:** `app/BuildingKit.hpp`, `app/LabInterior.hpp`; for
`app/BuildingKitInternal.hpp` only lines 1-160 (`kit::Hash`, `Rect`,
`Edge`, `Opening`, `Floorplate`, `RectsWhere`, `EdgesWhere`); the
include lines of `app/BuildingStyles.cpp`, `app/LabInteriorPlan.cpp`,
`app/LabInteriorWork.cpp`, `app/LabInteriorTower.cpp`,
`app/LabInteriorMall.cpp`, `app/LabInteriorHomes.cpp` (`rg -n "^#include|kit::|KitPiece|Builder" <file>`).
**Do:**
1. New `app/KitPlan.hpp`: move out of `BuildingKit.hpp` everything that is
   not a piece: `LabStyle`, `kLabStyles`, `FacadeKit` and `kFacadeKits`,
   `StyleRules`, `RulesOf`, `TowerShape`, `HomeWindow` and `kHomeWindows`,
   `KitParams`, `MassKind`, `Mass`, `DefaultsOf`, `Clamped`, `MassingOf`
   and the facade kit's name function. No glm include in it.
   `BuildingKit.hpp` includes it and keeps `PieceKind` and `kPieceKinds`,
   `Ornament`, `ModelSize`, `KitPiece`, `GenerateBuilding`.
2. New `app/KitFloorplate.hpp`: move `kit::Hash`, `kit::Rect`,
   `kit::Floorplate` and `RectsWhere` (with its `Keep` template parameter)
   out of `BuildingKitInternal.hpp` (which includes it). `Edge`,
   `Opening`, `EdgesWhere` stay.
3. New `app/LabPlan.hpp`: move out of `LabInterior.hpp` the plan's types
   and functions (`LabSpace`, `LabEnclosure`, `LabRect`, `LabRoomKind`,
   `LabRoom`, `LabWall`, `LabUnit`, `LabFrame`, `FrameOf`, `LabFloorPlan`,
   `LabInterior`, `PlanInterior`, `PlanWorkInterior`, `IsHome`, `IsShop`,
   `HomeType`, `HasInterior`, `CutHomes`, `LayOutHome`, the name
   functions `LabSpaceName` and `LabRoomName`, `Stair`, `StairOf`,
   `StairWell`), including only `KitPlan.hpp`. `LabInterior.hpp` includes
   it and keeps `BuildInterior` and `FurnishInterior`. `app/BuildingKit.cpp`
   includes `LabInterior.hpp` today for `HasInterior` (line 22): it
   includes `LabPlan.hpp` after the move.
4. The six planning files above include only `KitPlan.hpp`,
   `KitFloorplate.hpp`, `LabPlan.hpp` and their own headers
   (`LabTowerHomes.hpp`, `LabMall.hpp`, `LabWorkGrid.hpp`). A function in
   them that makes `KitPiece`s moves to `app/LabInteriorWalls.cpp`;
   `StairOf`/`StairWell` move to `app/LabInteriorPlan.cpp` if they are in
   `LabInteriorWalls.cpp` (they read only the plan).
5. Register the new headers in their modules (`scripts/context_budget.py`,
   `docs/MODULES.md`).
**Tests:** none new. Before the change, add a throwaway test that writes,
for `DefaultsOf` of every `LabStyle` and seeds 1-3, every piece of
`GenerateBuilding` (min, max, kind, floor, ornament, facing) to a file; run
it before and after; the files must be identical. Delete the test.
**Check:** build, ctest.

### - [x] S3b. Move the planning files into the sim (no new module: the topic modules follow the files)
**Depends on:** S3a. **Save change:** no.
**Done (2026-12-08):** all twelve files `git mv`ed (history follows): the six
headers to `sim/include/mechapunk/sim/architect/`, the six sources to
`sim/src/architect/`; includes are `"mechapunk/sim/architect/<name>.hpp"` in
the moved files and in `BuildingKit.hpp`, `BuildingKitInternal.hpp`,
`BuildingKit.cpp`, `LabInterior.hpp`, `LabInteriorWalls.cpp`,
`LabFurnish.hpp`; the sources moved from the root `CMakeLists.txt` to
`sim/CMakeLists.txt`. The step's rg (`glm|\.\./|app/` over the two architect
dirs) finds nothing (three comment mentions of glm reworded; header comments
naming the old topic header now name `KitPlan.hpp`/`LabPlan.hpp`). No new
module: the topic modules keep their names, only their paths moved, and every
module stays under 25k (largest `building-kit` 24.3k); `context_budget.py`
exits 0. Build clean, ctest 398/398 (the lab tests pass unchanged), and the
seed 7 replay is byte for byte: the save JSON identical (SHA256
`227730062e8915510a97fe587e703c7da1b5780f8a14bd4c08105905ab9890d1`,
13,854,999 bytes) and the `--all` logs identical over all 286,524 lines
except the last two (timing and save path). Nothing left.
**Manager's note (2026-12-08):** dry-run verified: the six sources are in
the root `CMakeLists.txt` (lines 34, 40, 43-45, 47), `mechapunk_layout`
links `mechapunk::sim` PUBLIC so app files keep including the moved
headers by their new path, no moved file includes glm or an app header
(the "glm" hits in the three headers are comments only), and the helper
headers include only `KitFloorplate.hpp` and `LabPlan.hpp`. App-side
files whose includes change: `BuildingKit.hpp`, `BuildingKitInternal.hpp`,
`BuildingKit.cpp`, `LabInterior.hpp`, `LabInteriorWalls.cpp`,
`LabFurnish.hpp` (plus every moved file).
**Open:** `sim/CMakeLists.txt`, `CMakeLists.txt` (the `mechapunk_layout`
source list), `scripts/context_budget.py` (the lab modules).
**Do:**
1. `git mv` into `sim/include/mechapunk/sim/architect/`: `KitPlan.hpp`,
   `KitFloorplate.hpp`, `LabPlan.hpp`, `LabTowerHomes.hpp`, `LabMall.hpp`,
   `LabWorkGrid.hpp`; into `sim/src/architect/`: `BuildingStyles.cpp`,
   `LabInteriorPlan.cpp`, `LabInteriorWork.cpp`, `LabInteriorTower.cpp`,
   `LabInteriorMall.cpp`, `LabInteriorHomes.cpp`. Keep the namespace
   `mechapunk` and every name.
2. Includes become `"mechapunk/sim/architect/<name>.hpp"` everywhere
   (`rg -l "KitPlan.hpp|KitFloorplate.hpp|LabPlan.hpp|LabTowerHomes.hpp|LabMall.hpp|LabWorkGrid.hpp" app tests sim`).
3. Move the six sources from the root `CMakeLists.txt` to
   `sim/CMakeLists.txt`. The sim must not include anything from `app/`
   or glm: `rg -n "glm|\.\./|app/" sim/src/architect sim/include/mechapunk/sim/architect`
   finds nothing.
4. In `scripts/context_budget.py` every module that lists a moved file gets
   the new path (`I + "architect/<name>.hpp"` or `sim/src/architect/<name>.cpp`;
   the `I` prefix is already in the script). Do **not** make one module that
   lists all twelve moved files: the six sources alone are about 31k tokens,
   over the 25k budget. The existing topic modules (`lab-plan`,
   `building-kit`, `lab-interior`, `lab-work`, `lab-mall`, `lab-tower`,
   `lab-homes`, `building-features`, `building-ornaments`,
   `building-windows`, `building-lab`, `game-kit`, `lab-panels`, `lab-rooms`,
   `lab-shops`, `lab-work-rooms`) already split the lab code by topic and
   keep their sizes; only their paths move. `docs/MODULES.md`: the moved
   files appear under their new paths in the same modules; give the sim
   section a line saying the architect group (styles and floor plans) now
   lives there. File header comments that still name the old header as
   their topic ("LabInterior.hpp" in `LabInteriorWalls.cpp`, `KitPlan.hpp`
   and others; S3a left them) get the new header named as part of this
   move; comments must also not name old `app/` paths, or the rg in item 3
   finds them.
**Tests:** the lab tests (`LabInterior*`, `LabWork*`, `BuildingKit*`,
`GameKit*`) stay in `layout_tests` and pass unchanged.
**Check:** build, ctest; the seed 7 replay byte for byte (guide, section 2).
