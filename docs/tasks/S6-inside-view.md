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

## Steps

### - [ ] S6a. The cutaway draws the plan (view-interiors)
**Depends on:** S5c. **Save change:** no.
**Open:** `app/CityInteriors.cpp` (`SubmitInterior`, `PlanOf`),
`app/LabInterior.hpp`, `app/KitLook.hpp`; `rg -n "cutaway_|kCutHeight|openFloor" app/BuildingLab.cpp`
for how the lab cuts.
**Do:**
1. When a building is opened, build its interior once:
   `PlanInterior`/`PlanWorkInterior` of `PlanParamsOf(building)` with
   `interiors` on; before `BuildInterior`/`FurnishInterior`, set each
   store unit's `LabSpace` from its room's kind (`Bar` -> `Bar`, `Diner` ->
   `Cafe`, `Shop` -> `Shop`, `ChargingBay`, `RepairShop`, `Arcade`,
   `Clinic`, `BlackMarket` -> `Shop`, `VacantStore` -> `Stock`).
2. Draw as the lab does: floors under the open one whole, the open one cut
   at 1.3 m above its slab with its furniture whole, nothing above; through
   `LookOf` and the city's materials; one set of batches per opened
   building and floor, dropped when it closes.
3. Room tiles for picking are the units' rectangles (`Room::unit`).
**Tests:** a layout test: the open floor's pieces stay under the cut but
furniture; every room of the floor has a tile inside its unit.
**Check:** build, ctest; the user looks in the game.

### - [ ] S6b. Robots at the furniture (view-robots)
**Depends on:** S6a. **Save change:** no.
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

### - [ ] S6c. Ways through the plan (view-routes, floor-plans)
**Depends on:** S6b. **Save change:** no.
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

### - [ ] S6d. The old floor plans go (floor-plans, view-massing)
**Depends on:** S6c. **Save change:** no.
**Do:** delete `app/Interior.cpp`, `app/InteriorHomes.cpp`,
`app/InteriorShell.cpp`, `app/InteriorStores.cpp`,
`app/InteriorWorkplaces.cpp`, `app/InteriorKit.hpp`, `app/Plates.*`,
`app/Massing.*` and their tests, keeping in `app/Interior.hpp` only what
`PlanWays.cpp` and the view still use. Update the modules.
**Check:** build, ctest.
