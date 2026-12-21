# Task AI: workplace redevelopment on the wage payback

Status: AI1-AI5 done 2026-12-19. Save version at the start: 83 (and unchanged
at the end - no saved state moves). The functional suite passed unchanged -
no seed moved.

## What and why

The habitat rule (S7c, `ReviewRedevelopment`, ConstructionRedevelopment.cpp)
pulls the oldest habitat down while homes are short when its owner sees a
rent payback in rebuilding it. Workplaces have no such rule: a jobs shortage
raises new Work Yard sites (`ReviewConstruction`, Construction.cpp), but an
old, low, underused workplace stands forever and its owner has no way to
clear it.

The workplace rule mirrors it, with the wage bill where the habitat rule has
rent. An industry corporation's revenue is its share of the supply market,
paid in proportion to the wages it paid (`SettleEconomy`, Settlement.cpp), so
the wage bill a workplace's jobs carry is the owner's nightly claim, as rent
is the habitat owner's. While jobs are short (`JobsShort`,
ConstructionRules.cpp), the oldest workplace whose owner sees a wage payback
in rebuilding it - the new floors' jobs' nightly wage bill over the old one's,
times `paybackNights`, against the demolition, the new site's supplies and the
wage bill lost over the notice - goes down for a newer, higher Work Yard, at
most one a night, oldest first, as the habitat rule does. The demolition
closes its workspaces (the staff laid off the way a closing venue lays off its
staff), and the new site stands on the node the old building stood on, on no
plot (X7c1), as the habitat's does.

## Decisions (2026-12-19)

1. **The trigger.** `ReviewConstruction` already reads `jobsShortNow`
   (Construction.cpp) for the new-site decision; the rule is called beside
   `ReviewRedevelopment(homesShortNow)` as its sibling:
   `ReviewWorkplaceRedevelopment(jobsShortNow)`, after the new-site decisions.
2. **The candidates.** `BuildingKind::Workplace` with at least one
   `RoomKind::Workspace` room, all of them owned by one organization - a
   generated workplace's rooms belong to one corporation (Founding.cpp gives
   every workplace building one), and a robot-bought room disqualifies the
   building as it does a habitat (Property.cpp). Malls fall out: their rooms
   are stores, not workspaces. Standalone cinemas and theaters are
   `BuildingKind::Venue`. Hospitals, warehouses, factories and precincts have
   workspaces and become candidates, as generation makes them.
3. **The density gate.** A candidate at or above `LeastHabitatFloors` at its
   entrance (ConstructionRules.cpp - kind-agnostic: the least height a new
   site there could draw) is skipped, as the habitat rule skips its own.
4. **The floor draw.** The habitat rule's centrality draw (`UniformInt`
   between the city's floor ranges at the corner's centrality), made for
   every candidate that reaches the point - ownership and owner checked
   first, then the draw, then the gate - so the random stream moves the same
   on every machine (rule 1), exactly as the habitat rule's does. The site's
   own floors are drawn again in `StartRedevelopmentSites`, as the habitat's
   are.
5. **The estimate.** `WorkplaceJobsEstimate(drawn + 1, deskArea)` (PlanRooms.cpp
   - the fixed-seed probe: no draw, no state moves) is the jobs the new floors
   hold; `newNightly` is those jobs times the candidate's shift wage times the
   candidate's fill share - its employed robots over its workspace rooms'
   capacity. Both ends are conservative and the comment says so: `JobsShort`
   means robots stand unemployed to fill the new jobs, so the fill share
   under-reads the demand, and the shift wage is the junior wage (levels and
   `payPercent` pay more, as `PayOf` reads), so the bill under-reads too.
6. **The wage bill now.** One pass over the robots tallies each building's
   bill and its employed count: `PayOf` (Money.cpp) of every robot whose job
   is a workspace room of it (`RoomIndex::Find` gives the room and its
   building). The candidate's `now` is its bill.
7. **The cost and the test** mirror the habitat's
   (ConstructionRedevelopment.cpp): demolition nights x `demolitionCostNight`,
   the drawn floors x `siteSuppliesNight`, `now` x (drawn + `noticeNights`);
   redevelop when `(newNightly - now) * paybackNights > cost` and the owner
   holds twice the cost. The lost-claim term stands where the habitat's lost
   rent stands: the wage bill is the claim on the supply market.
8. **The demolition.** `ReviewDemolition`'s close loop
   (ConstructionDemolition.cpp) closes the venue rooms and the police station
   tonight; it closes the building's workspace rooms too, with the same busy
   and on-patrol guards. `CloseUnit` (Units.cpp) lays the staff off the way it
   lays a closing venue's off - the `LostJob` memory, the workplace cleared,
   the commute cancelled - and `holdsNobody` then lets the floors come down.
   A workplace whose shift runs past midnight keeps its busy rooms tonight,
   as a night venue does, and closes them the night the staff are out.
9. **The new site.** `Redevelopment` gains the erased building's
   `BuildingKind`, and `StartRedevelopmentSites` builds the kind it is given:
   the habitat as today ("Hab Block", no shift), the workplace "Work Yard"
   with `kSiteShift` (ConstructionRules.hpp), `StyleOf` and `LotFor` read of
   the workplace kind. The node hand-back, the kept frontage, the reach-1
   search, the floor draw and the chronicle line stand as they are; no plot
   is consumed (X7c1). The kind is read off the building before the
   demolition erases it.
10. **The split that makes room** (task V3, pulled forward, with task X's
    names): the `nodesInOrder` and `startSite` lambdas of `ReviewConstruction`
    move into a new `sim/src/ConstructionSites.cpp` as `World::NodesInOrder`
    and `World::StartSite`, and `StartRedevelopmentSites` moves there with
    them - sites start in their own file. The `construction` module stands at
    63 tokens of headroom and `construction-redevelopment` at 14; the move
    gives them 2,500 and 1,640, which is the room the struct field, the
    declarations and the call need (the `World.hpp` and `Construction.hpp`
    additions ripple through every module that reads them; `money`, at 196
    tokens of headroom after, is the tightest). V3's remaining scope - venue
    sites calling `StartSite` with a style override - stays in V, whose
    re-plan finds V3 done.
11. **No saved state changes.** `Redevelopment` is transient, and
    `ProjectReason::Redevelopment`, the demolition's saved fields and the
    chronicle's `EventKind::Redevelopment` are as they are. The save version
    stays 83.
12. **The stream.** The rule's draws move the midnight random stream once
    jobs are short for `streakNights` (7) - the 6-night quick run never
    reaches the streak, so its output is unchanged and it checks only that
    the money still adds up; the functional seeds may shift, noted as S8 did.

## Steps

### - [x] AI1. Sites start in their own file (construction-sites, new) [REQ-229]
**Depends on:** nothing. **Save change:** no.
**Open:** `sim/src/Construction.cpp` (the two lambdas and the
`ReviewConstruction` body: `rg -n "nodesInOrder|startSite|startOnLand" sim/src/Construction.cpp`),
`sim/src/ConstructionRedevelopment.cpp` (`StartRedevelopmentSites`),
`sim/include/mechapunk/sim/World.hpp`
(`rg -n "ReviewConstruction|StartRedevelopmentSites|ReviewRedevelopment" -B3 -A8 sim/include/mechapunk/sim/World.hpp`),
`sim/CMakeLists.txt`, the module tables only by
`rg -n "construction-redevelopment" docs/MODULES.md scripts/context_budget.py`.
**Do:**
1. New `sim/src/ConstructionSites.cpp`: `std::vector<std::size_t> World::NodesInOrder(BuildingKind) const`
   and `bool World::StartSite(BuildingKind, EntityId, std::uint32_t, std::string_view, ProjectReason)` -
   the two lambdas moved unchanged in behaviour - and `World::StartRedevelopmentSites`
   moved with them; the includes are the union of the two source files' where
   they differ.
2. `World.hpp`: the three declarations beside `ReviewConstruction`'s, one
   comment line each; `ReviewConstruction` calls `StartSite` where it called
   `startSite` (`startOnLand` stays and calls it); the `Redevelopment` emplace
   is untouched (AI3 passes the kind).
3. `sim/CMakeLists.txt` (beside `ConstructionDemolition.cpp`); the module
   "construction-sites" (`Construction.hpp`, `ConstructionSites.cpp`,
   `ConstructionRules.hpp`, `World.hpp`) in `scripts/context_budget.py` and
   `docs/MODULES.md`: the module table, the sim file table beside
   `ConstructionRedevelopment.cpp`, and the function map's redevelopment row
   loses `StartRedevelopmentSites`.
**Tests:** none new - a pure move.
**Check:** build, ctest (ContextBudget passes; `construction` well under
25000, `construction-redevelopment` under it with room); the quick run and
`--town --seed 1 --days 40 --quiet` byte-identical to before the step - a
move changes nothing.

### - [x] AI2. The demolition closes workspaces (construction-demolition) [REQ-227]
**Depends on:** nothing. **Save change:** no.
**Open:** `sim/src/ConstructionDemolition.cpp`
(`rg -n "IsVenue|holdsNobody" -B4 -A12 sim/src/ConstructionDemolition.cpp`),
`tests/StagedCityTests.cpp` (the redevelopment demolition scene at its head:
`rg -n "Demolish" -B6 -A16 tests/StagedCityTests.cpp | head -60`).
**Do:**
1. The close loop's condition lets `RoomKind::Workspace` through beside the
   venue kinds and the police station, with the same busy and on-patrol
   guards; the comment grows the workspace: `CloseUnit` lays the staff off the
   way it lays a closing venue's, and `holdsNobody` reads the cleared
   workplace, so the floors come down once the notice has run and the building
   holds nobody.
2. The staged scene, beside the redevelopment one: a workplace with employed
   robots whose shift has ended (none busy at midnight) and a Demolish project
   with no notice left - one midnight pass closes its workspace rooms ("Empty
   Unit"), lays the staff off (`LostJob`, the workplace cleared) and takes its
   floors down.
**Tests:** the staged scene above.
**Check:** build, ctest, budget.

### - [x] AI3. The Redevelopment carries its kind (construction-sites) [REQ-228]
**Depends on:** AI1. **Save change:** no (the struct is transient).
**Open:** `sim/include/mechapunk/sim/Construction.hpp` (`struct Redevelopment`),
`sim/src/Construction.cpp` (`rg -n "redeveloped.emplace_back" -B12 -A2 sim/src/Construction.cpp`),
`sim/src/ConstructionSites.cpp` (`StartRedevelopmentSites`).
**Do:**
1. `Redevelopment` gains `BuildingKind kind` as its first member, the comment
   saying it is the kind the erased building stood as.
2. The demolition dispatch reads `building->kind` beside `oldFrontage` -
   before `ReviewDemolition` can erase the building - and passes it to the
   `Redevelopment` emplace.
3. `StartRedevelopmentSites` builds the kind it is given: the name ("Hab Block"
   / "Work Yard"), the shift (`Shift{}` / `kSiteShift`), `StyleOf` and `LotFor`
   read of it; the floor draw, the frontage and the node logic stay
   kind-agnostic.
**Tests:** none new - no workplace `Redevelopment` stands until AI4; the
habitat suite (`ConstructionRedevelopmentTests.cpp`) is the check that the
habitat path is unchanged.
**Check:** build, ctest, budget.

### - [x] AI4. The workplace rule (construction, construction-workplace-redevelopment, new) [REQ-226] [REQ-230] [REQ-231]
**Depends on:** AI2, AI3. **Save change:** no.
**Open:** `sim/src/ConstructionRedevelopment.cpp` (the rule to mirror whole),
`sim/include/mechapunk/sim/World.hpp` (as in AI1), `sim/src/Construction.cpp`
(`rg -n "ReviewRedevelopment\(homesShortNow\)" -B4 -A2 sim/src/Construction.cpp`),
`sim/CMakeLists.txt`, the module tables only by
`rg -n "construction-redevelopment" docs/MODULES.md scripts/context_budget.py`.
**Do:**
1. New `sim/src/ConstructionWorkplaceRedevelopment.cpp`:
   `void World::ReviewWorkplaceRedevelopment(bool jobsShortNow)` - the wage
   bill and employed counts in one robot pass (decision 6), the candidates
   oldest first (decision 2), the draw, the gate and the estimate (decisions
   3-5), the cost and the test (decision 7), the Demolish push sorted by
   building id as the habitat rule's is, at most one a night. The includes
   mirror `ConstructionRedevelopment.cpp`'s minus what the rule does not use.
2. `World.hpp`: the declaration beside `ReviewRedevelopment`'s, one comment
   line.
3. `Construction.cpp`: `ReviewWorkplaceRedevelopment(jobsShortNow);` after
   `ReviewRedevelopment(homesShortNow);`, the comment growing the sibling.
4. `sim/CMakeLists.txt` (beside `ConstructionRedevelopment.cpp`); the module
   "construction-workplace-redevelopment" (`Construction.hpp`,
   `ConstructionWorkplaceRedevelopment.cpp`, `ConstructionRules.hpp`,
   `World.hpp`) in both tables, and the function map's row beside the
   redevelopment's.
**Tests:** none new yet; the habitat suite and the staged demolition scene
must still pass.
**Check:** build, ctest, the quick run (the streak is out of its reach - it
checks the money adds up), budget.

### - [x] AI5. The rule's tests (construction-workplace-redevelopment) [REQ-226] [REQ-228] [REQ-230]
**Depends on:** AI4. **Save change:** no.
**Open:** `tests/ConstructionRedevelopmentTests.cpp` (the whole file - the
hand-made city, the history fabrication and the `ProjectOf`/`Chronicked`
helpers are the pattern), `tests/CMakeLists.txt`, the module tables only by
`rg -n "construction-workplace-redevelopment" docs/MODULES.md scripts/context_budget.py`.
**Do:**
1. `tests/ConstructionWorkplaceRedevelopmentTests.cpp`, mirroring the habitat
   file's hand-made city: exactly one eligible workplace - a hand-made block
   whose workspace rooms one corporation owns, its staff employed at its
   shift's wage - every generated workplace made ineligible the way the
   habitat tests make theirs (one room of another hand), and the
   `DailyStats` history that fires `JobsShort` (the unemployment share over
   `unemploymentPercent` for `streakNights` nights).
2. The scenes: no shortage - nothing; the payback too small - nothing; the
   owner short of twice the cost - nothing; the dense workplace - nothing;
   the split ownership - nothing; two eligible - the older one only; the full
   pass - the Demolish runs, the workspaces close and the staff are laid off,
   the Work Yard rises on the old node on no plot, the chronicle holds the
   Redevelopment and `projectsStarted` counts the site.
3. `tests/CMakeLists.txt` (beside `ConstructionRedevelopmentTests.cpp`); the
   test file joins the module in both tables.
**Check:** build, ctest; `ctest -L functional` run and any seed that moves
noted in this file as S8 did; the quick run.