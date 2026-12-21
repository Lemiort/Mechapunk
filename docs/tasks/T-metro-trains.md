# Task T: detailed metro trains, inside and out

The user (2026-12-07): generate with Forma, and use in the game, detailed
and realistic metro trains, including their interiors. Reference: modern
Berlin underground trains - a **yellow** body with a **black front mask**
and **black doors**. Take the look, not a copy: no operator logos,
lettering or route signs of a real network.

Independent of task S (no file in common); no save change. Steps T1 and T2
can run at the same time; T3 needs both.

Every step has: **Module**, **Depends on**, **Save change**, **Open** (the
only files to read in full; `rg` for parts of big files), **Do**, **Tests**,
**Check**. Read `docs/IMPLEMENTATION_GUIDE.md` first (build, checks, rules,
how to make room in a module). One step, one commit; tick it in this file.

## Facts (checked 2026-12-07)
- A train is two cars (`sim::kCarsPerTrain`), their middles 6.8 m ahead of
  and behind the train's middle (`kCarOffsets`, `app/CityViewInternal.hpp`).
  A car is 13.0 m long (ends at ±6.5 m), 2.8 m wide, its floor 0.45 m over
  the rail (`kCarFloorMeters`), the roof at about 3.25 m.
- The sim books **two doors a side**, their middles 3.4 m ahead of and
  behind the car's middle (`sim::kDoorAlongMm`, `sim/include/mechapunk/sim/Boarding.hpp`);
  robots get on and off there (`DoorAt`, `app/RouteWalks.hpp`). Today's car
  (`PropKind::TrainCar`, `app/Props.cpp`) has one door a side in the
  middle: the new model fixes that.
- Seats and standing places: `PlaceOf` (`sim/src/Boarding.cpp`): seats along
  both walls 1.1 m off the middle line, every 0.4 m from -6.0 to +6.0 m, none
  within 0.6 m of a door's middle; standing places in the aisle. The view
  draws 16 seats and 24 standing places a car (`kDrawnSeats`, `kDrawnStanding`).
- Drivers stand 11.5 m from the train's middle (`kCabMeters`, `app/CityDrivers.cpp`).
- The game's metro is elevated, with power from a third rail: no pantograph.
- Forma: `D:\Projects\forma`; write models straight in the game's axes
  (y up, x across, z along the car, the cab toward +z, the rail at y = 0),
  as the building ornaments are (guide, section 2). Export only with
  `python scripts/export_forma.py` (it adds normals and UVs; plain
  `forma eval --out` renders black).

## Design (fixed for the implementer)
One car model, its cab at +z; the car behind is the same model turned half
round, so each end of the train is a cab. Meshes, one material each:

| File (`assets/forma/`) | What | Colour |
| --- | --- | --- |
| `metro_body.forma` | the shell: sides with window and door openings, roof with low equipment boxes, the inner end with a gangway opening, the cab end behind the mask | yellow (0.95, 0.72, 0.05) |
| `metro_mask.forma` | the black front: the mask round the windscreen and lamps, wrapping 0.3 m onto the sides; a dark band along the windows | black (0.03) |
| `metro_door.forma` | one door leaf, 0.65 x 1.95 m, a window in its upper half | black (0.03) |
| `metro_glass.forma` | side windows, door windows (as their own pieces), windscreen | glass, drawn transparent |
| `metro_underframe.forma` | two bogies with wheels and brake discs, skirts, the third-rail shoes, couplers | dark grey (0.12) |
| `metro_interior.forma` | floor, ceiling, walls' inner face, grab poles and handrails, the cab's wall with its door, the driver's desk and seat, the gangway bellows | grey (0.45); poles yellow |
| `metro_seat.forma` | one seat, 0.45 wide, back to the wall, its front toward the aisle (+x) | dark blue (0.08, 0.1, 0.25) |
| `metro_lights_accent.forma` | light strips along the ceiling, info screens over the doors | glowing white |
| `metro_headlights_accent.forma`, `metro_taillights_accent.forma` | the lamps in the mask | glowing white / red |

Sizes: outside within x ±1.45, y 0 to 3.3, z ±6.55; door openings 1.3 m
wide, 1.95 m high from the floor, middles at z = ±3.4 on both sides; the
cab the last 1.7 m at +z (z 4.8 to 6.5), its wall with a door; the inner end
open in a gangway 1.1 m wide. Seats are not in the car model: the view puts
one at each seated place.

## Steps

### - [x] T1. The models (assets, scripts) [REQ-155]
**Depends on:** nothing. **Save change:** no.
**Open:** `scripts/export_forma.py`; one ornament for the style:
`assets/forma/door.forma`; the Forma skill (`~/.agents/skills/forma/SKILL.md`).
**Do:**
1. `export_forma.py`: models named `metro_*` export to
   `assets/models/metro/` (others stay in `assets/models/deco/`).
2. Write the eleven models of the table above, with real detail: rounded
   (bevelled) body edges, the mask's raked windscreen, recessed door pockets,
   rivets of the skirts left out, window frames, bogie frames with springs,
   poles at every door and between seat bays, handrails along the ceiling,
   a destination screen in the mask (glowing, in the lights accent).
3. Export all; render each and the assembled car (front three-quarter,
   side, and cut open from above) with `forma eval --render` into
   `build/renders/` (not committed) to look at them.
**Tests:** new `tests/MetroModelTests.cpp` (`layout_tests`, with
`MECHAPUNK_MODEL_DIR` set to `assets/models` as `MECHAPUNK_FIXTURE_DIR` is
set): read the `v` lines of each OBJ; every model stays within the sizes
above; the body has no vertex in the four door openings; the door leaf is
0.65 x 1.95 m within 2 cm.
**Check:** ctest.

**Outcome (2026-12-12):**
- Twelve models in `assets/forma/`, exported to `assets/models/metro/`
  (`export_forma.py` sends `metro_*` there): the table's ten files plus
  `metro_door_glass` (the door leaf's window, in the leaf's own axes, so it
  slides with the leaf - the table's "door windows as their own pieces") and
  `metro_poles` (the yellow poles and handrails, apart from the grey
  interior: one material a mesh).
- Leaf-local and seat-local axes, for T3: `metro_door` and
  `metro_door_glass` have the leaf's middle at x = 0, z = 0, its foot at
  y = 0 (the car's floor, 0.45 m over the rail) and its faces toward +-x,
  0.04 m thick; the view stands it at x = +-1.405 (the opening's middle in
  the shell) and slides it along z. `metro_seat` has its foot at y = 0, the
  wall at x = -0.25 and its front toward +x; turn it 180 degrees about y for
  the +x wall. The seats are wall-hung (no legs).
- The body is an open-bottomed shell (the floor is `metro_interior`'s), its
  walls 7 cm, a rounded roof; the interior's lining covers the walls' inner
  face 1.5 cm in, so the inside reads grey. The car floor is low (0.45 m), so
  the wheels are small (0.2 m radius) and stay under the body's 0.40 m line.
- All meshes watertight (`forma eval --strict`); `MetroModel.*` (3 tests)
  check the sizes, the free door openings and the leaf. Renders looked at
  (iso, front, side, cut from above), not committed; the game has not drawn
  them yet (T3).

### - [x] T2. Places fit the car (boarding) [REQ-157]
**Depends on:** nothing. **Save change:** no (places are not saved
geometry; bookings are rebuilt from routes).
**Open:** `sim/src/Boarding.cpp` (lines 1-90), `sim/include/mechapunk/sim/Boarding.hpp`,
`rg -n "PlaceOf" tests`.
**Do:** in `Boarding.cpp`: `kDoorClearMm` 900 (a seat's middle 0.9 m
from a door's, so its edge clears the 1.3 m opening); seats and standing
places end at 4600 mm both ways (`kEndMm`, `kStandEndMm`: the cab takes the
last 1.7 m at one end, the gangway the other; the same at both ends keeps a
turned car right). Update the header's comment and the tests' numbers.
**Tests:** every seat is 0.9 m or more from a door's middle and within
±4.6 m; 16 seats and 24 standing places still fit at least 0.4 m apart.
**Check:** build, ctest, the quick run.

**Outcome (2026-12-12):** `kDoorClearMm` 900; seats end at 4400 mm and
standing places at 4000 mm, not 4600 (the task's number): 4600 is off the
400 mm and 800 mm grids through the middle, so the places would have stood
lopsided, and a seat at 4600 would reach 4825 mm, into the cab's wall at
4800. That leaves 15 seat slots a row, so `metro.seatsPerCar` runs 0-30
(was 0-32); 11 standing rows of three still hold the 32 the setting allows.
`Boarding.PlacesAreInsideTheCarAndApart` checks 30 + 32. The quick run is
unchanged (money 1028190): the places move only where riders are drawn.

### - [x] T3. The view draws the new train (view-metro, new module metro-look) [REQ-156] [REQ-158]
**Depends on:** T1, T2. **Save change:** no.
**Open:** `app/CityMetro.cpp` (`SubmitTrains` and the constants above it),
`app/KitLook.hpp` (how meshes are loaded and lit), `external/NEE/include/RenderQueue.hpp`
(`SubmitOpaqueMesh`, `SubmitTransparentMesh`); `rg -n "glass" app/Props.cpp app/CityStatic.cpp`
for the glass material.
**Do:**
1. New `app/TrainLook.hpp` / `app/TrainLook.cpp` (module "metro-look"):
   loads the eleven meshes once and gives each its material (the table's
   colours; lights glowing as the kit's neon does, `kGlow` 3).
2. `SubmitTrains`: per car the body, mask, underframe, interior, lights
   (opaque) and glass (transparent), the car behind turned 180° so its cab
   faces back; per door (2 a side) two leaves at ±0.325 m from its middle,
   sliding apart by `state.doors` x 0.65 m on the platform side; a seat at
   each seated `PlaceOf` point (`kDrawnSeats`), facing the aisle; the head
   lamps lit at the driving end, the tail lamps at the other, as today.
3. Remove `PropKind::TrainCar`, `TrainDoor`, `TrainHeadlights`,
   `TrainTailLights` from `app/Props.*`.
4. Constants: `kDoorLeafMeters` 0.65, `kDoorSlideMeters` 0.65,
   `kCarEndMeters` 6.5; the door plane on the body's side face.
**Tests:** a layout test: for both cars of a posed train, every door
leaf's middle is within 0.1 m of a `DoorAt` point's along position.
**Check:** build, ctest; the user looks in the game (no screenshots without
their word).

**Outcome (2026-12-12):**
- `app/TrainLook.hpp`/`.cpp` (in `mechapunk_layout`, so tests read it):
  the twelve pieces, one for each of T1's models, their colours (glass see-through, lights
  glowing x3), and `CarDraws`, a posed car's draws: the shell on the car's
  frame, turned half round for the car behind; two leaves a door on the
  frame the train faces, at x = +-1.405, sliding `doors` x 0.65 m; a seat at
  each seated `PlaceOf` point, turned to face the aisle; the cab's head or
  tail lamps.
- `app/CityTrains.cpp` (new, keeps view-metro under budget): `SubmitTrains`
  moved out of `CityMetro.cpp`, the meshes loaded once from
  `models/metro/`; a piece that fails to load is left out with a warning.
- `PropKind::TrainCar`, `TrainDoor`, `TrainHeadlights`, `TrainTailLights` are
  gone from `app/Props.*`.
- `MetroModel.DoorLeavesStandAtTheRidersDoors`: level and on a ramp, cab
  ahead and turned, closed and open, each door's two leaves stand round
  `DoorAt` within 0.1 m. A posed train from `CarDraws` was rendered with
  Forma (both cabs at the ends, gangways meeting); the game itself has not
  been looked at.
- Not changed (T4 or later): `route_detail::DoorFor` (CityView::DoorFor's
  only use) still puts a rider at the car's middle, which is a wall now -
  it has no caller in the app today; riders still stand, the driver still
  stands at 11.5 m.

**Follow-up (2026-12-19):** the user found the body like a mirror and the
windows too transparent. `Finish::Lacquer` (only the train's body and doors
wear it) moves to a painted car body's values - metallic 0, roughness 0.3,
between the basecoat's 0.3-0.5 and the clearcoat gloss NEE has no layer
for - and the windows darken (`kGlassTint` 0.2/0.27/0.3) and thicken
(`kTrainGlassOpacity` 0.6): tinted glass that mirrors the city by day and
lets a hint of the lit saloon through at night.

### - [x] T4. Riders sit, drivers sit in the cab (view-robots, route-walks) [REQ-159]
**Depends on:** T3. **Save change:** no.
**Open:** `app/CityDrivers.cpp` (`kCabMeters`), `app/RouteWalks.hpp`
(`PlaceAboardAt`), `rg -n "Pose::Standing|riding" app/CityView.cpp`.
**Do:** a rider on a seated place is drawn `Pose::Sitting`, facing across
the car toward the aisle, 0.1 m off the wall; standing riders as now. The
driver sits in the cab's seat: `kCabMeters` 6.8 + 5.5 = 12.3, facing ahead.
**Tests:** a seated place's rider faces the aisle; the driver's point is
inside the cab (4.8 to 6.5 m from its car's middle).
**Check:** build, ctest; the user looks.

**Outcome (2026-12-12):** `Placement::seated`; a rider on a seated place
(`route_detail::SeatedFacing`, RouteWalks.hpp) is drawn `Pose::Sitting` at
its place point, facing across the car toward the aisle - the figure's hips
then sit over the seat pan, its back about 0.1 m off the wall. The driver
sits on the cab's seat: `kCabMeters` is `kCarOffsets.back() + kCabSeatMeters`
(6.8 + 5.35 = 12.15, not the task's 12.3: the seat T1 modelled stands 5.35 m
from its car's middle), facing ahead. Tests: `MetroModel.SeatedRidersFaceTheAisle`,
`MetroModel.TheDriverSitsInTheCab` (the seat inside the cab, its top at a
sitting hip). Task T is finished; the user has not seen any of it in the game.
