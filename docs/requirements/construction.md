# Construction and growth

Construction projects and sites, site supplies, demolition and redevelopment, and a city that grows (newcomers, demand-driven building, streets at the edge).

REQ coverage: REQ-026..REQ-035, REQ-044, REQ-045, REQ-048..REQ-050, REQ-055, REQ-140..REQ-146, REQ-226..REQ-231, REQ-254..REQ-256 (REQ-254, REQ-256 open).

## Implemented rules

- REQ-026 | [alias: REQ-165] Free land is saved state: every intersection corner no building stands on is a lot (City::lots), filled at generation (City::lots and corners later removed by REQ-169). | sim/include/mechapunk/sim/Land.hpp
- REQ-027 | Nightly ReviewConstruction raises a habitat when market homes run short, or a workplace when unemployment passes 5%, each after seven nights of shortage. | sim/src/Construction.cpp, tests/ConstructionHomesTests.cpp, tests/ConstructionWorkplacesTests.cpp
- REQ-028 | A site consumes its lot, raises one floor a night, pays 200 cr supplies a night through the owner's sector share, and ends when its nights are up. | sim/src/Construction.cpp, tests/ConstructionTests.cpp, tests/SiteSuppliesTests.cpp
- REQ-029 | A site's rooms cannot be rented, staffed, moved into or bought until done; the ground floor holds a SiteOffice room. | sim/include/mechapunk/sim/Construction.hpp, tests/SiteOfficeTests.cpp
- REQ-030 | Site offices hire builders (crew of six, 07:00-15:00, wage 100); a finished site's office closes into a VacantStore and its builders are laid off. | sim/src/Construction.cpp, tests/SiteOfficeTests.cpp
- REQ-031 | [visual] The view draws buildings under construction as scaffolds that regrow nightly and become finished buildings without a restart (AddBuilding/RemoveBuilding). | app/CityView.cpp
- REQ-032 | Save formats v25-v26: each project saves costSoFar and the reason it started (v25); daily stats count projects started, finished and builders employed (v26). | sim/include/mechapunk/sim/Construction.hpp, tests/ConstructionCountersTests.cpp, tests/SiteSuppliesTests.cpp
- REQ-033 | The inspector project page (progress, cost, reason, builders) is linked from its building, owner and builder robot pages; ProjectLists functions are tested. | app/InspectorProject.cpp, tests/ProjectListsTests.cpp
- REQ-034 | [visual] The Statistics Property tab has a Construction section: a current projects table plus by-day plots of started, finished and builders. | app/StatisticsConstruction.cpp
- REQ-035 | Save formats v22-v26 each ship with a migration, fixture and tests. | tests/EconomyTests.cpp, tests/SaveFixtureTests.cpp
- REQ-044 | Seed-town mode: city.seedTown/seedGridSize/seedDormFloors/seedWorkspaces lay out one dormitory with charging bay and diner, one workshop and free plots; the --town CLI turns it on with all town settings. | sim/src/City.cpp, tests/SeedTownTests.cpp
- REQ-045 | Seed towns run valid: FoundGangs, IndexStations, metro drivers and officers, and FoundEconomy are fixed so towns without stations, police, crew room or one corporation pass validation. | sim/src/Founding.cpp, tests/SeedTownTests.cpp
- REQ-048 | Beds rule: free dorm beds under construction.freeBedsPercent for streakNights nights raise a dormitory owned by the housing trust. | sim/src/ConstructionRules.cpp, tests/SeedTownTests.cpp
- REQ-049 | Immigration: population.immigration/immigrantsPerNight brings newcomers each night while a free dorm bed and job exist. | sim/src/LifeCycle.cpp, tests/SeedTownTests.cpp
- REQ-050 | Streets grow at the edge: ReviewStreets adds a ring of nodes, edges and lots when plots fall under city.freePlotsMin, up to city.maxGridSize; the view draws streets, lamps and parks. | sim/src/Streets.cpp, tests/StreetsTests.cpp
- REQ-055 | Save formats v30-v41: settings keys, DailyStats.priceIndex and the new EventKind names are saved state; defaults leave full cities and old tests unchanged. | sim/src/Settings.cpp, tests/SeedTownTests.cpp, tests/SettingsTests.cpp
- REQ-140 | Demolition is a project: nightly it pays a demolition cost and removes up to demolishFloorsPerNight floors; the last floor gone erases the building, returning its plot to free land. | sim/src/ConstructionDemolition.cpp, tests/ConstructionTests.cpp
- REQ-141 | A redevelopment demolition runs a notice: venue rooms and the police station close, staff are laid off, residents move out eviction-style and any gang turf clears before floors come down. | sim/src/ConstructionRedevelopment.cpp, sim/include/mechapunk/sim/Settings.hpp
- REQ-142 | Floors come down only when the building holds nobody - no robot's apartment, workspace, location or destination stands in it (holdsNobody). | sim/src/ConstructionDemolition.cpp, sim/include/mechapunk/sim/Settings.hpp
- REQ-143 | An owner redevelops a one-organization habitat when homes are short, the owner holds at least half the cost and the extra rent's payback beats it; at most one per night. | sim/src/ConstructionRedevelopment.cpp
- REQ-144 | When a redevelopment demolition ends, a Build project rises on the same plot and a Redevelopment chronicle line names the owner. | sim/src/ConstructionSites.cpp
- REQ-145 | Save format v74: a project carries a kind (build/demolish) and reason (redevelopment); the v74 fixture loads and round-trips. | sim/include/mechapunk/sim/Construction.hpp
- REQ-146 | Save formats v75-v76: a project carries noticeLeft and the settings noticeNights/paybackNights are saved; the v75/v76 fixtures load and round-trip. | sim/include/mechapunk/sim/Construction.hpp, sim/include/mechapunk/sim/Settings.hpp
- REQ-226 | Jobs short: the oldest workplace with a wage payback - new bill over old x paybackNights, against cost - becomes a higher Work Yard; one a night, oldest first. | sim/src/ConstructionWorkplaceRedevelopment.cpp, tests/ConstructionWorkplaceRedevelopmentTests.cpp
- REQ-227 | The demolition closes the building's workspace rooms with the venue guards; CloseUnit lays the staff off (LostJob memory, workplace cleared, commute cancelled) and holdsNobody lets the floors come down. | sim/src/ConstructionDemolition.cpp
- REQ-228 | Redevelopment carries the erased building's kind; StartRedevelopmentSites builds it - "Work Yard" with kSiteShift, StyleOf and LotFor of the workplace kind - on the old node, on no plot. | sim/include/mechapunk/sim/Construction.hpp, sim/src/ConstructionSites.cpp
- REQ-229 | [historical-proof] Sites start in their own file: ConstructionSites.cpp holds NodesInOrder, StartSite and StartRedevelopmentSites. | sim/src/ConstructionSites.cpp
- REQ-230 | Candidates: one-organization workplaces with workspace rooms (malls fall out; cinemas and theaters are Venues; hospitals, warehouses, factories, precincts qualify); the dense gate and centrality floor draw mirror the habitat rule, same stream everywhere. | sim/src/ConstructionWorkplaceRedevelopment.cpp, tests/ConstructionWorkplaceRedevelopmentTests.cpp
- REQ-231 | The rule's draws move the midnight random stream once jobs are short for streakNights (7). | sim/src/Construction.cpp
- REQ-255 | [historical-proof] V3's split landed: sites start in their own file (REQ-229 - `ConstructionSites.cpp` holds `NodesInOrder`, `StartSite` and `StartRedevelopmentSites`; the module `construction-sites` is in docs/MODULES.md and scripts/context_budget.py), and the `nearestLot` question is resolved by the node/frontage search. The only residue - a `StartSite` style-override parameter for V4's Cinema/Theater styles - folds into REQ-256. | sim/src/ConstructionSites.cpp, docs/MODULES.md

## Open and paused steps

#### REQ-254 (Open): V2 - Hall kinds stay in their halls

- Status: Open (planned, dispatchable)
- Module(s): units (the code lands in `sim/src/Units.cpp`, `sim/include/mechapunk/sim/Venues.hpp`, `sim/src/Venues.cpp`)
- Save change: no
- Depends on: nothing
- Do: (1) `Venues.hpp`/`Venues.cpp`: `[[nodiscard]] bool IsHallKind(RoomKind kind) noexcept;` (true for Cinema and Theater) and `[[nodiscard]] std::optional<RoomKind> HallKindOf(BuildingStyle style) noexcept;` (Cinema style gives Cinema, Theater style gives Theater, others nothing). (2) `ReviewUnits`: `mostWanted` skips hall kinds. (3) In the `VacantStore` branch, before the workspace and police branches: if `building.kind == BuildingKind::Venue`, the unit reopens only as `HallKindOf(building.style)`, and only when that kind's score (as `mostWanted` computes it: 1000 for a kind the city lacks, else the average price) is at or above `venues.inDemandPercent`; then `continue` - a hall never becomes a workspace, police station or another venue. (4) `OpenUnit`: for a hall kind, keep the room's capacity (`CloseUnit` keeps it) and name it "<building name> Hall" instead of drawing both; no random draw for it.
- Tests: in `tests/CityVenueStyleTests.cpp`, suite `CityVenues`: `AHallKindNeverOpensInAShopUnit` - a 2000-robot city (seed 1) with every cinema and theater room set to `VacantStore` (and their buildings' rooms only), run 10 days: no Cinema or Theater room stands in a non-Venue building, and at least one hall reopened as its building's kind. Re-seed any test that moves, measuring as the venue-style work did (note the seeds scanned in the comment).
- Check: build, ctest, quick run (money adds up).
- Open files: `sim/src/Units.cpp`, `sim/include/mechapunk/sim/Venues.hpp`, `sim/src/Venues.cpp` (`rg -n "IsVenue|VenueKinds" sim/src/Venues.cpp`), `tests/CityVenueStyleTests.cpp`.
- Note: this step closes S8's second known gap (a closed hall becomes a vacant store that any venue may reopen).
- Audit note (2026-12-22): scope unchanged, re-read against save v83 - `IsHallKind`/`HallKindOf` do not exist and the `mostWanted`/`VacantStore` path in `ReviewUnits` (sim/src/Units.cpp) has no hall logic, so a closed hall reopens as any venue.

#### REQ-256 (Open): V4 - Venue sites

- Status: Open (planned, dispatchable)
- Module(s): construction-venues (new module; the code lands in a new `sim/src/ConstructionVenues.cpp`, plus `Construction.hpp`, `ConstructionSites.cpp`, `Construction.cpp`, `World.hpp`, `Settings.hpp/.cpp`, `Save.hpp/.cpp`)
- Save change: yes - bump to the next free version (84+ as of 2026-12-22; today's is 83); `kOldestSupportedSaveVersion` stays 83 or moves to 84 per the guide's rule 3 (older saves are not supported, no migration). A save-changing step must not run concurrently with another (guide §1.6).
- Depends on: V1, V2, V3.
- Do: (1) `ProjectReason::VenuesShort` after `Redevelopment`; `Save.cpp` names it "venuesShort". Setting `city.residentsPerVenue{2500}` with a comment (decision 2) and a `kEntries` line, range 500-50000. `City.cpp`'s `params.residents / 2500` reads `params.city.residentsPerVenue` (the only edit there). (2) New `sim/src/ConstructionVenues.cpp`: `void World::ReviewVenueSites()` doing decisions 2-5 and calling `StartSite(BuildingKind::Venue, owner, floors - 1, prefix, ProjectReason::VenuesShort, style)` (`StartSite` takes the floors above the ground floor), and `void World::FinishVenueSite(Building& building, const Project& project)` doing decision 6 with `construction::VenueHallsOf(building, kind, state_.ids)`. Declare both private in `World.hpp`. `StartSite` (sim/src/ConstructionSites.cpp) gains the style parameter REQ-255 left: `std::optional<BuildingStyle> style = std::nullopt`, replacing its `StyleOf(kind, id, floors + 1)` draw when given - V4's decision 5 needs it for the Cinema/Theater styles. (3) `Construction.cpp`: `raiseFloor` adds no rooms for a `BuildingKind::Venue` building (it still counts the floor); the loop that closes a finished site's office calls `FinishVenueSite` instead of `CloseUnit` for a venue building; `ReviewVenueSites()` is called after the jobs site and before `ReviewRedevelopment`, setting `cityChanged` when it started a site (return a bool). (4) Save (bump): `Save.hpp` the next free version (84+), the same number twice, `"0.84.0"`-style game version; regenerate the fixture the way `tests/fixtures/saves/README.md` says (today: delete the current fixture and generate the next version's), update the README row and `SaveFixtureTests.cpp`. (5) Module "construction-venues" (`Construction.hpp`, `ConstructionVenues.cpp`, `World.hpp`, `tests/ConstructionVenuesTests.cpp`) in `docs/MODULES.md` and `scripts/context_budget.py`; the test file in `tests/CMakeLists.txt`.
- Tests: new `tests/ConstructionVenuesTests.cpp`, a town (`settings.city.seedTown = 1`) with `city.residentsPerVenue` set to 20, run night by night: `AGrowingTownRaisesACinema` - a Build project with reason `VenuesShort` starts on a Venue building of style Cinema; until it ends the building's only room is its site office; after it ends the office is gone, every room is a Cinema with a unit, owned by a `Sector::Venues` corporation, and `ValidateWorldState` passes every night. `OneVenueSiteAtATime`: never two Venue Build projects at once. `PackedHallsAskForOneMore`: a city at exactly `wanted` cinemas whose cinema rooms all have `pricePercent` 150 starts one more; at 100 it does not.
- Check: build, ctest, quick run, and `--town --seed 1 --days 40 --quiet` (money adds up). Then the 40-day run at 10000 robots (a new building rule): money adds up, no validation failure.
- Open files: `sim/include/mechapunk/sim/Construction.hpp`, `sim/src/ConstructionSites.cpp`, `sim/src/Construction.cpp` (`rg -n "raiseFloor|SiteOffice|ReviewRedevelopment\(" sim/src/Construction.cpp`), `sim/include/mechapunk/sim/World.hpp`, `sim/include/mechapunk/sim/Settings.hpp` (`rg -n "struct CitySettings" -A 12`), `sim/src/Settings.cpp` (`rg -n "city\." sim/src/Settings.cpp | head`), `sim/src/Save.cpp` (`rg -n "ProjectReason|kSaveVersion" sim/src/Save.cpp`), `sim/include/mechapunk/sim/Save.hpp`, `tests/fixtures/saves/README.md`, `tests/ConstructionWorkplacesTests.cpp` (helpers to copy), `tests/SaveFixtureTests.cpp` only by `rg -n "v83" tests/SaveFixtureTests.cpp`, the module tables only by `rg -n "construction-demolition" docs/MODULES.md scripts/context_budget.py`.
- Note: decision 4's owner rule and the "owned by a Sector::Venues corporation" test expectation must be read against today's firm ownership (founders and firms, REQ-183..REQ-189). This step closes S8's first known gap (a growing town raises no cinema or theater).
- Audit note (2026-12-22): scope unchanged - no `ConstructionVenues.cpp`, no `VenuesShort`, no `residentsPerVenue` today. The module `construction-demolition` in scripts/context_budget.py stands at 24998/25000 (guide rule 6): a V step that pushes it over its cap begins with the split recipe.

## Balance observations

- Redevelopment rarely fires in a 40-day window at 10000 robots: no demolition ended inside the window, so no rebuild started and the counter stayed 0.

## Pending user checks

- User to check the view and pages in the game: scaffolds under construction, the project page and the statistics Construction section.
- User to check the growing town in the game.
- User to look at demolition and redevelopment in the game.
