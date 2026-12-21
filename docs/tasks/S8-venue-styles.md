# Task S8: the venue styles in the game

Part of task S (`docs/tasks/S-kit-in-game.md`). The user (2026-12-12): the
lab's eight venue styles come into the game - mall, mini-market, cinema,
theater, police station, hospital, warehouse and factory - each standing on
its own lot with the lab's interior. Two decisions shape the cut (both
2026-12-12):

- **Cinema and theater are venue buildings.** They become standalone
  buildings robots visit for entertainment, alongside the six job-holding
  workplaces - not shopfronts inside habitats.
- **Bigger blocks.** `CityParams::blockMeters` grows 80 -> 140 so the big
  styles fit their corner plots.

The gap is game-side only. The lab's `kRules`
(`sim/src/architect/BuildingStyles.cpp:19-56`) already holds all eight
styles' lot ranges, and `ProgramOf`
(`sim/src/architect/LabInteriorWork.cpp:48-69`) already maps them to interior
programs; `StyleOf` never picks the venue styles and `kWorkplaceTypes` has no
venue types, so the work is wiring generation and the view, not new lab rules.

## The ground

- **Corner plots.** A node has `kCornersPerNode = 4` corners
  (`City.hpp:195`) and generation never puts a fifth building at a node. A
  building's inner edge sits 6.6 m from its node, so two lots flanking a
  block edge - or across its diagonal - overlap when
  `W1 + W2 > blockMeters - 13.2` (13.2 m of street and pavement, 6.6 m each).
  The mall's 60 m least width binds: mall + mall needs 133.2 m, mall + a
  typical 26 m habitat needs 99.2 m, so **140 m** leaves headroom for any
  pair and no extra keep-apart rule.
- **The lab's least lots.** `LotFor` (`BuildingPlan.cpp:86-107`) gives a
  style whose least is past the 32 m corner its least exactly, with no
  variation: mall 60x40, hospital 50x40, warehouse 40x40, factory 40x40,
  theater 32x44, cinema 30x40, police station 30x24 fixed, mini-market
  10x10. Only mini-market and police station fit the 32 m corner cap; the
  other six need the bigger blocks.
- **The cap in validation.** `Validation.cpp:94-104` holds every lot to
  `kLotCornerMeters` (32 m). The big styles' lots run past it, so the step
  that first raises a big venue must widen that bound to the style's least
  while keeping the 32 m cap for the styles that fit it (raising the cap
  globally would resize every existing building - a balance shift).
- **Two style vocabularies.** The sim's `BuildingStyle` (`City.hpp:46`) is the
  massing style, saved by name and picked by `StyleOf`; the lab's `LabStyle`
  (`KitPlan.hpp:24`) is the architect's style, carrying the lot rules and the
  interior program. `RulesStyleOf`/`PlanStyleOf`
  (`BuildingPlan.cpp:21-71`) map one to the other; the venue styles need
  mapping there.
- **The venue flow is room-kind driven.** `Outings.cpp:94`, `Careers.cpp:103`,
  `Gangs.cpp:726`, `BehaviourPatrols.cpp:36`, `Units.cpp:155` and the
  statistics loop all walk `VenueKinds()`; adding a kind to `kVenueKinds` and
  `FindVenueRules` (`Venues.cpp:125,181`) wires it into every flow at once.
  Habitats' shopfronts rotate through `kStoreOrder` (`CityBuildings.cpp:34`),
  a list separate from `VenueKinds()`, so a venue kind made for a standalone
  building never lands in a habitat as a shopfront.
- **Save format.** `BuildingStyle` and `RoomKind` serialize by name
  (`Save.cpp:46-52`), so inserting enumerators is additive - old saves keep
  loading - but the repo's rule still bumps the version and refuses older
  saves (guide rule 3, no migration). Venue styles go into `BuildingStyle`
  **before `Dorm`** (Dorm is last on purpose; `Statistics.cpp:306` counts the
  styles `0..Dorm` inclusively, so the new styles get their own rows
  automatically).

## Steps

Each step is one module and one commit; tick it here. Read
`docs/IMPLEMENTATION_GUIDE.md` first (build, checks, rules). RAM discipline:
one heavy process at a time; sim output goes to files under
`C:\Users\lemio.BEHEMOTH\AppData\Local\Temp\opencode`, read with `-Tail` /
`Select-String` only. Foreground ctest dies near the end - run it in the
background.

### - [x] S8a. Bigger blocks (blockMeters 80 -> 140) [REQ-147]
**Depends on:** nothing. **Save change:** no (`blockMeters` is not saved
state; only newly generated cities rescale).
**Open:** `sim/include/mechapunk/sim/City.hpp` (`CityParams::blockMeters`
:256, `kCornersPerNode` :195, `CityLot` :202), `sim/src/City.cpp` (grid
laying :219-263, free-plot listing :399-415), `sim/src/Generation.cpp` (the
`CityParams` construction, `rg -n "CityParams" sim/src/Generation.cpp`), and
`docs/tasks/S4-lots-and-rooms.md:16` (the "80 m grid" note to correct).
Tests: `tests/CityTests.cpp`, `tests/CityStreetTests.cpp`.
**Do:**
1. Change `blockMeters{80}` to `blockMeters{140}` in `City.hpp`.
2. Confirm `Generation.cpp` builds `CityParams` without overriding
   `blockMeters`, and that no test, street, metro or routing code hardcodes
   80 (`rg -n "blockMeters|\\b80\\b" sim app tests` - the grid spacing is the
   only consumer).
3. Correct the "80 m grid" line in `S4-lots-and-rooms.md`.
**Tests:** the existing city, street and routing tests; add or extend one
that pins the node spacing to the new block size.
**Check:** build; ctest; the quick run
`build/build/Release/mechapunk-sim.exe --seed 1 --robots 2000 --days 6
--quiet` (this is a simulation-rule step - the record moves, so write the new
numbers down as the baseline later steps reproduce); the 40-day run at 10000
robots before and after, because blockMeters rescales the whole city and
shifts every walk distance.

### - [x] S8b. The six workplace venue styles [REQ-148] [REQ-149] [REQ-152]
**Depends on:** S8a. **Save change:** yes, v77 (oldest 77).
**Open:** `sim/include/mechapunk/sim/City.hpp` (`BuildingStyle` :46,
`RoomKind` :61), `sim/src/CityStyle.cpp` (`kWorkplaceMassing` :38-46,
`StyleName` :67-80, `StyleOf` :86-120), `sim/src/CityInternal.hpp`
(`WorkplaceType`/`kWorkplaceTypes` :16-48), `sim/src/CityBuildings.cpp`
(`MakeWorkplace` :235-280, `FloorsFor` :57-99),
`sim/src/architect/BuildingPlan.cpp` (`RulesStyleOf` :21-42, `PlanStyleOf`
:57-71), `sim/src/Validation.cpp` (:94-104), `sim/src/Save.cpp`
(`BuildingStyle` meta :46-52), `sim/include/mechapunk/sim/Save.hpp`
(:25-33). Tests: `tests/CityWorkplacesTests.cpp`, `tests/CityStyleTests.cpp`,
`tests/ValidationTests.cpp`, `tests/SaveFixtureTests.cpp`.
**Do:**
1. Add `Mall, MiniMarket, PoliceStation, Hospital, Warehouse, Factory` to
   `BuildingStyle`, **before `Dorm`**; give each a `StyleName` case.
2. Map each in `RulesStyleOf` and `PlanStyleOf` to its `LabStyle`
   (`BuildingPlan.cpp`). The workplace branch currently sends everything but
   Shed/Skyscraper to `OfficeTower`; the six venue styles must reach their own
   `LabStyle` so `LotFor` reads the right ranges and `PlanInterior` the right
   program.
3. Add the six to `kWorkplaceTypes` (`CityInternal.hpp`) with a shift and a
   workspace name each, and to `kWorkplaceMassing` (`CityStyle.cpp`) with the
   floor ranges `kRules` gives (mall 2-4, mini-market 1-2, police station 3,
   hospital 4-12, warehouse 2-3, factory 2-4).
4. **Couple type to style.** A venue workplace's architecture and its job are
   one thing: when `MakeWorkplace` draws a venue type it must stand in the
   matching venue style (and `FloorsFor`/`StyleOf` must not override it with
   a generic massing), while the six generic types keep their `StyleOf`
   styles. Settle the mechanism (draw the style with the type, or let
   `StyleOf` pick venue styles only for venue types) and keep generation
   deterministic - no new random draws out of order.
5. Widen the validation lot bound (`Validation.cpp:94-104`) so a style whose
   least is past the corner stands at its least, while styles that fit keep
   the 32 m cap; add a validation test for a big venue's lot.
6. Add the six enumerators to the `BuildingStyle` save meta before `"dorm"`.
7. Save bump: `kCurrentSaveVersion` and `kOldestSupportedSaveVersion` 76 ->
   77, `kGameVersion` "0.76.0" -> "0.77.0"; regenerate the fixture
   `mechapunk-sim --seed 33 --robots 100 --minutes 28440 --save
   v77-city.json`, delete `v76-city.json`, point
   `CurrentVersionFixtureLoadsAndRoundTrips` at it, and add the README row and
   prose.
**Tests:** a workplace of each venue style stands, its lot is the style's
least, its rooms come from the plan's workspace zones, and the city still
validates; the fixture round-trips.
**Check:** build; ctest; quick run (record moves - new baseline); 40-day
before/after (new jobs and wages shift long-run balance).

### - [x] S8c. Cinema and theater venue buildings (sim) [REQ-150] [REQ-151] [REQ-153]
**Depends on:** S8a, S8b. **Save change:** yes, v78 (oldest 78).
**Open:** `sim/include/mechapunk/sim/City.hpp` (`BuildingKind` :40,
`BuildingStyle` :46, `RoomKind` :61), `sim/include/mechapunk/sim/Venues.hpp`,
`sim/src/Venues.cpp` (`kVenueKinds` :125, `FindVenueRules` :181,
`FindStaffRules` :207, `VenueNames`), `sim/src/CityBuildings.cpp`
(`MakeHabitat`/`MakeWorkplace` for the maker pattern, `kStoreOrder` :34),
`sim/src/CityInternal.hpp`, `sim/src/architect/BuildingPlan.cpp`,
`sim/src/Outings.cpp:94`, `sim/src/Save.cpp` (the three enum metas),
`sim/include/mechapunk/sim/Save.hpp`. Tests: `tests/VenueTests.cpp`,
`tests/CityWorkplacesTests.cpp`, `tests/SaveFixtureTests.cpp`.
**Do:**
1. Add `BuildingKind::Venue` and the visitable room kinds. The lab plans a
   cinema's halls as `LabSpace::Cinema` and a theater's as `Stage` +
   `Auditorium` (`LabInteriorWork.cpp:75-78`), and `IsWorkspaceZone` does not
   count them, so the workplace path cannot carry them; the venue building
   needs its own room kinds (e.g. `RoomKind::Cinema`, `RoomKind::Theater`) and
   a placement that turns the plan's halls into those rooms. Settle how many
   room kinds the two buildings get and how their rooms are placed.
2. Add `VenueRules` for the new kinds in `Venues.cpp` (hours, price, the fun
   and social effects, capacity, staff - a cinema's projectionist and an
   usher, a theater's crew), and register them in `FindVenueRules`,
   `kVenueKinds` and `VenueNames`. Because every venue flow walks
   `VenueKinds()`, robots start visiting, staff start working and the police
   start patrolling them with no outing change.
3. Add a `MakeVenueBuilding` maker (city-buildings) for the two styles, and
   wire generation to raise them (how many, where - a venue is not a workplace
   and not a habitat). Map the styles in `RulesStyleOf`/`PlanStyleOf` under
   the venue kind.
4. Add the enumerators to the three save metas (`BuildingKind`,
   `BuildingStyle`, `RoomKind`) - `BuildingStyle` before `"dorm"`.
5. Save bump: 77 -> 78 both versions, `kGameVersion` "0.78.0"; regenerate
   `v78-city.json`, delete `v77-city.json`, repoint the fixture test, add the
   README row and prose.
**Tests:** a cinema and a theater stand on their lots with venue rooms; robots
visit them and their staff work a shift; the city validates; the fixture
round-trips.
**Check:** build; ctest; quick run (record moves - new baseline); 40-day
before/after (new entertainment venues shift social/fun balance).

### - [x] S8d. Cinema and theater in the view [REQ-154]
**Depends on:** S8c. **Save change:** no (view only).
**Open:** `app/CityView.cpp` (the `kind == Habitat` checks :234, :442, the
placement loop :219-255), `app/CityViewInternal.hpp` (`kQuadrantOffset` :36,
`LotOffset` :43, `kStreetWidth` :40), `app/CityMassing.cpp`,
`app/CityInteriors.cpp`, `app/KitLook.cpp`. Tests: the view tests ctest runs.
**Known from S8c:** three layout tests skip `BuildingKind::Venue`
buildings (`Layout.WaysOutPassThroughDoors`, `Layout.ShaftsFollowTheCarsOfTheBuilding`,
`PlanWays.EverySpotWayOutPassesWallsOnlyAtDoors`; grep "S8d" in `tests/`):
a theater's auditorium unit has its door on the stage side (its way out
crosses the stage's walls) and a cinema's ground floor has no core point.
Fix them in the view's way planning (`WayOutOf`, `CorePoint`) and take the skips
out; if a fix needs other rooms in the sim, say so - that moves the baseline.
**Do:**
1. Teach the view a `BuildingKind::Venue`: it is neither habitat nor
   workplace, so the `kind == Habitat` branches and the sign/interior paths
   must place and draw it (its lot is big - confirm `PlotCenter` and the slot
   ring still stand it on its corner at the 140 m block).
2. Confirm the kit draws the venue styles' massing and the cutaway shows the
   venue rooms (the kit already knows all 18 `LabStyle`s; this step is only
   where the view treats a venue differently).
**Tests:** the view tests; open the game only if the user says the machine is
free.
**Check:** build; ctest; the quick run must reproduce the S8c baseline
exactly (a view step changes no sim number).

## Outcome

(Done 2026-12-12; the user has not yet looked at it in the game.)

- **S8a** - `blockMeters` 140. Ride steps saved against a shorter timetable are
  pointed at the last run (`TransitGrowth.cpp`). Walks are longer: after it
  five robot tests took new seeds, and the robots with a need at zero after a
  fortnight rose (seeds 1-12: 27 to 100 of 300; `World.FewRobotsRunOutOfAnyNeed`
  now runs seed 8) - worth a balance look.
- **S8b** - save 77. Mall, mini-market, precinct, hospital, warehouse and
  factory are workplace types (`CityWorkplaceTypes.hpp`) standing in the lab's
  venue style at its floors; a venue lot past the corner stands at its least
  (`LotFor`, validation). A venue's plan zones past the building's floors give
  no rooms (`WorkspaceRoomsOfFloor`).
- **S8c** - save 78. `BuildingKind::Venue`, the cinema and theater styles and
  room kinds with venue rules; a pair of buildings per 2500 residents (at
  least one each; none in a seed town). A flatmate leaving a shared flat no
  longer frees it for a third robot (`CareersHomes.cpp`, found by
  `LifeCycle.TheCityRenewsItself`).
- **S8d** - view only: the cutaway binds a venue's rooms to its halls
  (`FloorRooms.cpp`), a hall on a coreless ground floor walks straight to the
  street (`PlanWays.cpp`), venue buildings glow amber and the inspector says
  "Venue". The three layout tests' skips are gone.
- **Known gaps:** a growing town (seed town, the default) raises no cinema or
  theater - construction builds only habitats and workplaces; and a closed
  hall becomes a vacant store that any venue may reopen.