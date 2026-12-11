# Task V: venues in construction

Status: planned 2026-12-12, not started (dry-run: every step under 32k tokens with the guide and this file). Save version at the start: 78.
Follows task S (S8c's known gap: a growing town raises no cinema or theater).

## What and why

Cinemas and theaters are venue buildings (`BuildingKind::Venue`, task S8c):
generation stands one of each per 2500 residents (at least one), and nothing
raises more. A town (`--town`, the game's default) never gets one, and a
city that grows past its start keeps the halls it was born with. And while the
city lacks a kind, `World::ReviewUnits` (Units.cpp) scores that kind 1000 and
will reopen any empty shop unit as a "cinema" - a hall kind in a shopfront,
which the view cannot bind to a hall (the room stands in no `LabSpace::Cinema`
unit).

The real-city dynamic: an entertainment chain builds a new cinema when the
city has grown past the halls it has, or when the halls it has are packed
(their prices risen above usual). Construction already does this for homes
and jobs (`ReviewConstruction`, a site per shortage); this task adds the
venues' shortage to the same mechanism, and keeps hall kinds in their halls.

## Decisions (2026-12-12)

1. **Hall kinds.** `RoomKind::Cinema` and `RoomKind::Theater` are *hall
   kinds*: a room of them stands only in a venue building's hall
   (`LabSpace::Cinema` / `LabSpace::Auditorium`, Open). `ReviewUnits` never
   opens a hall kind in an ordinary empty unit; an empty unit of a venue
   building (a hall that closed) reopens only as its building's kind.
2. **The shortage.** For each hall kind, in the order Cinema, Theater:
   `wanted = population / city.residentsPerVenue` (integer division; the
   population is `state_.robots.size()`), plus one while the kind's rooms'
   average `pricePercent` is at or above `venues.inDemandPercent` (105) and
   the city has at least one such building. The kind is short when the city's
   venue buildings of its style (standing or rising) are fewer than `wanted`.
   No streak: the building count and the prices move slowly already.
3. **One venue site at a time** in the whole city: no new venue site while
   any `BuildingKind::Venue` building has a `ProjectKind::Build` project.
   The first short kind in the order above gets the site.
4. **The owner.** The `Sector::Venues` corporation owning most rooms of the
   kind; if none owns any, the one owning most venue rooms of every kind; ties
   go to the first in `economy.organizations` order. No such corporation: no
   site. (No new chain is founded.)
5. **The building.** `BuildingKind::Venue`, style `BuildingStyle::Cinema` or
   `Theater`, height a pure function of the id (no random draw, as
   `startSite`'s style): a cinema `3 + id % 2` floors, a theater `4 + id % 3`
   - generation's ranges. The lot is `LotFor(kind, style, floors, id, 0.5)`
   as for every site; zoning puts it with the workplaces (`Zoning::Allows`
   already treats every non-habitat that way). Name: the site's prefix is
   `VenueNames(kind)[id.value % VenueNames(kind).size()]`, so the building
   is "<name> <id>".
6. **Rising and finishing.** While it rises a venue site holds only its site
   office (no rooms are raised on its upper floors: a hall is one room, opened
   whole). The night its last floor goes up, the office is closed with
   `CloseUnit` (laying off the builders, as for every site) and then erased
   from the building, and the halls of the plan are added in its place, owned
   by the project's owner - the same halls generation gives
   (`VenueHallsOf`, step V1). Each hall counts as a venue opened that day and
   emits `EventKind::UnitOpened`, as `OpenUnit` does.
7. **Save.** `ProjectReason::VenuesShort` (saved name "venuesShort") and the
   setting `city.residentsPerVenue{2500}` (500-50000), which generation reads
   in place of its literal 2500. One save bump, v79, in step V4.

## Steps

### - [ ] V1. Halls of a venue building in one function (game-kit)
**Depends on:** nothing. **Save change:** no.
**Open:** `sim/include/mechapunk/sim/architect/PlanRooms.hpp`,
`sim/src/architect/PlanRooms.cpp`, and in `sim/src/CityBuildings.cpp` only
`MakeVenueBuilding` (`rg -n "MakeVenueBuilding" -A 50 sim/src/CityBuildings.cpp`).
**Do:**
1. In `PlanRooms.hpp`, namespace `sim::construction`, declare
   `[[nodiscard]] std::vector<sim::Room> VenueHallsOf(const sim::Building& building, sim::RoomKind kind, sim::EntityIdAllocator& ids);`
   with a comment: the rooms of a cinema's screens or a theater's auditorium,
   read off the building's plan (`PlanInterior(WorkplacePlanParams(building))`).
2. Define it in `PlanRooms.cpp` by moving the loop out of `MakeVenueBuilding`
   unchanged: for each plan floor below `building.floors`, each Open unit of
   the hall space (`LabSpace::Cinema` for a cinema, `LabSpace::Auditorium`
   otherwise), a room named "<building.name> Hall <n>", kind `kind`, that
   floor, capacity area/10 rounded and clamped to the kind's
   `FindVenueRules(kind)` min and max, `unit` set. Ids are allocated in the
   same order as before.
3. `MakeVenueBuilding` sets `building.rooms = construction::VenueHallsOf(building, kind, ids);`
   after the lot is set.
**Tests:** none new; `CityVenueStyle.ACinemaAndATheaterStandAsVenueBuildings` covers it.
**Check:** build, ctest; the quick run is byte-identical to the one before
the step (`--seed 1 --robots 2000 --days 6 --quiet`, compare the whole output).

### - [ ] V2. Hall kinds stay in their halls (units)
**Depends on:** nothing. **Save change:** no.
**Open:** `sim/src/Units.cpp`, `sim/include/mechapunk/sim/Venues.hpp`,
`sim/src/Venues.cpp` (`rg -n "IsVenue|VenueKinds" sim/src/Venues.cpp`),
`tests/CityVenueStyleTests.cpp`.
**Do:**
1. `Venues.hpp`/`Venues.cpp`: `[[nodiscard]] bool IsHallKind(RoomKind kind) noexcept;`
   (true for Cinema and Theater) and
   `[[nodiscard]] std::optional<RoomKind> HallKindOf(BuildingStyle style) noexcept;`
   (Cinema style gives Cinema, Theater style gives Theater, others nothing).
2. `ReviewUnits`: `mostWanted` skips hall kinds.
3. In the `VacantStore` branch, before the workspace and police branches: if
   `building.kind == BuildingKind::Venue`, the unit reopens only as
   `HallKindOf(building.style)`, and only when that kind's score (as
   `mostWanted` computes it: 1000 for a kind the city lacks, else the average
   price) is at or above `venues.inDemandPercent`; then `continue` - a hall
   never becomes a workspace, police station or another venue.
4. `OpenUnit`: for a hall kind, keep the room's capacity (`CloseUnit` keeps
   it) and name it "<building name> Hall" instead of drawing both; no random
   draw for it.
**Tests:** in `CityVenueStyleTests.cpp`: `AHallKindNeverOpensInAShopUnit` -
a 2000-robot city (seed 1) with every cinema and theater room set to
`VacantStore` (and their buildings' rooms only), run 10 days: no Cinema or
Theater room stands in a non-Venue building, and at least one hall reopened
as its building's kind. Re-seed any test that moves, measuring as task S8
did (note the seeds scanned in the comment).
**Check:** build, ctest, quick run (money adds up; write the new numbers in
the Outcome).

### - [ ] V3. Make room in construction: sites start in their own file
**Depends on:** nothing. **Save change:** no.
**Open:** `sim/src/Construction.cpp` (lines 1-160: `nearestLot` and
`startSite`), `sim/include/mechapunk/sim/World.hpp`
(`rg -n "ReviewConstruction|StartRedevelopmentSites" -B2 -A6 sim/include/mechapunk/sim/World.hpp`),
the module tables only by `rg -n "construction-demolition" docs/MODULES.md scripts/context_budget.py` (add beside those lines; do not read the files whole).
**Do:**
1. Move the `nearestLot` and `startSite` lambdas, unchanged in behaviour,
   into a new `sim/src/ConstructionSites.cpp` as private members
   `std::size_t World::NearestPlot(BuildingKind kind) const` and
   `void World::StartSite(BuildingKind kind, EntityId owner, std::uint32_t floors, std::string_view prefix, ProjectReason reason, std::optional<BuildingStyle> style = std::nullopt)`;
   `style` replaces `StyleOf(kind, id, floors + 1)` when given.
2. `ReviewConstruction` calls `StartSite` where it called `startSite`.
   Add the file to `sim/CMakeLists.txt` (next to `ConstructionDemolition.cpp`).
3. `docs/MODULES.md`: a module "construction-sites" (`Construction.hpp`,
   `ConstructionSites.cpp`, `ConstructionRules.hpp`, `World.hpp`) and a
   line for the file in the file table; the same module in
   `scripts/context_budget.py` beside "construction-demolition".
**Tests:** none new.
**Check:** build, ctest (ContextBudget passes, "construction" now well under
25000); the quick run and `--town --seed 1 --days 40 --quiet` are
byte-identical to before the step.

### - [ ] V4. Venue sites (construction-venues; save v79)
**Depends on:** V1, V2, V3. **Save change:** yes, v79 (oldest 79).
**Open:** `sim/include/mechapunk/sim/Construction.hpp`,
`sim/src/ConstructionSites.cpp`, `sim/src/Construction.cpp`
(`rg -n "raiseFloor|SiteOffice|ReviewRedevelopment\(" sim/src/Construction.cpp`),
`sim/include/mechapunk/sim/World.hpp` (as in V3),
`sim/include/mechapunk/sim/Settings.hpp` (`rg -n "struct CitySettings" -A 12`),
`sim/src/Settings.cpp` (`rg -n "city\\." sim/src/Settings.cpp | head`),
`sim/src/Save.cpp` (`rg -n "ProjectReason|kSaveVersion" sim/src/Save.cpp`),
`sim/include/mechapunk/sim/Save.hpp`, `tests/fixtures/saves/README.md`,
`tests/ConstructionWorkplacesTests.cpp` (helpers to copy), `tests/SaveFixtureTests.cpp` only by `rg -n "v78" tests/SaveFixtureTests.cpp`, the module tables only by `rg -n "construction-demolition" docs/MODULES.md scripts/context_budget.py`.
**Do:**
1. `ProjectReason::VenuesShort` after `Redevelopment`; `Save.cpp` names it
   "venuesShort". Setting `city.residentsPerVenue{2500}` with a comment
   (decision 2) and a `kEntries` line, range 500-50000. `City.cpp`'s
   `params.residents / 2500` reads `params.city.residentsPerVenue` (the
   only edit there).
2. New `sim/src/ConstructionVenues.cpp`: `void World::ReviewVenueSites()`
   doing decisions 2-5 and calling `StartSite(BuildingKind::Venue, owner, floors - 1, prefix, ProjectReason::VenuesShort, style)`
   (`StartSite` takes the floors above the ground floor), and
   `void World::FinishVenueSite(Building& building, const Project& project)`
   doing decision 6 with `construction::VenueHallsOf(building, kind, state_.ids)`.
   Declare both private in `World.hpp`.
3. `Construction.cpp`: `raiseFloor` adds no rooms for a `BuildingKind::Venue`
   building (it still counts the floor); the loop that closes a finished
   site's office calls `FinishVenueSite` instead of `CloseUnit` for a venue
   building; `ReviewVenueSites()` is called after the jobs site and before
   `ReviewRedevelopment`, setting `cityChanged` when it started a site
   (return a bool).
4. Save v79: `Save.hpp` 79, 79, "0.79.0"; regenerate the fixture
   `v79-city.json` the way `tests/fixtures/saves/README.md` says, delete v78's,
   update the README row and `SaveFixtureTests.cpp`.
5. Module "construction-venues" (`Construction.hpp`, `ConstructionVenues.cpp`,
   `World.hpp`, `tests/ConstructionVenuesTests.cpp`) in `docs/MODULES.md`
   and `scripts/context_budget.py`; the test file in `tests/CMakeLists.txt`.
**Tests:** new `tests/ConstructionVenuesTests.cpp`, a town (`settings.city.seedTown = 1`)
with `city.residentsPerVenue` set to 20, run night by night:
- `AGrowingTownRaisesACinema`: a Build project with reason `VenuesShort`
  starts on a Venue building of style Cinema; until it ends the building's
  only room is its site office; after it ends the office is gone, every room
  is a Cinema with a unit, owned by a `Sector::Venues` corporation, and
  `ValidateWorldState` passes every night.
- `OneVenueSiteAtATime`: never two Venue Build projects at once.
- `PackedHallsAskForOneMore`: a city at exactly `wanted` cinemas whose
  cinema rooms all have `pricePercent` 150 starts one more; at 100 it does not.
**Check:** build, ctest, quick run, and `--town --seed 1 --days 40 --quiet`
(money adds up). Then the 40-day run at 10000 robots (a new building rule):
money adds up, no validation failure; note in the Outcome how many venue sites
it started.

### - [ ] V5. Venue sites in the view (inspector, statistics)
**Depends on:** V4. **Save change:** no.
**Open:** `app/InspectorProject.cpp`, `app/StatisticsConstruction.cpp`
(`rg -n "KindOf" -A6 app/StatisticsConstruction.cpp`).
**Do:**
1. Both `KindOf`: a Venue building reads "a venue" / "venue".
2. `ReasonOf`: `VenuesShort` reads "venues short: the city has fewer
   cinemas or theaters than one per {city.residentsPerVenue} robots, or its
   halls are packed" (pass the city settings in beside the construction ones).
**Tests:** none (view text).
**Check:** build, ctest; quick run byte-identical to V4's.

## Outcome

(One line per step, written after the edits land.)
