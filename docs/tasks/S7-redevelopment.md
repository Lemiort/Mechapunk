# Task S7: demolition and redevelopment

Part of task S (`docs/tasks/S-kit-in-game.md`). The user (2026-12-07): an
owner demolishes an old building and builds a newer, higher one when it
pays. Demolition and construction cost money; the extra rent of the new
building, while demand holds, must cover demolition, construction and the
rent lost while the plot is empty and the floors go up.

Every step has: **Module**, **Depends on**, **Save change**, **Open** (the
only files to read in full; `rg` for parts of big files), **Do**, **Tests**,
**Check**. Read `docs/IMPLEMENTATION_GUIDE.md` first (build, checks, rules,
how to make room in a module). One step, one commit; tick it in this file.

## Steps

### - [ ] S7a. Demolition is a project (construction, saves)
**Depends on:** S5c. **Save change:** yes.
**Open:** `sim/include/mechapunk/sim/Construction.hpp` (`Project`,
`ProjectReason`, `IsUnderConstruction`), `sim/src/Construction.cpp`
(`ReviewConstruction`: `startSite` :87-153 for the project-push pattern,
the nightly advance :308-345 with `PaySupplies` at :312-320),
`sim/include/mechapunk/sim/Settings.hpp` (the construction group),
`sim/src/Settings.cpp` (`kEntries`), `sim/include/mechapunk/sim/Save.hpp`
(:25-33), the `glz::meta` names at the top of `sim/src/Save.cpp`,
`app/CityView.cpp` (`IsSite` :64-71, `UpdateCity` :312-369),
`app/main.cpp` (:455, the one call), `tests/ConstructionTests.cpp`.
**Do:**
1. `Project` gets `ProjectKind kind{Build}` (`Build`, `Demolish`) and
   `ProjectReason` gets `Redevelopment`; both enums get their names in
   the `glz::meta` specializations ("build", "demolish",
   "redevelopment") and save with the world. Bump `kCurrentSaveVersion`
   and `kOldestSupportedSaveVersion` to 74 and `kGameVersion` to
   "0.74.0" (Save.hpp:25-33): the oldest supported rises with the
   current one, no migration is written.
2. Settings (the guide's recipe): `demolishFloorsPerNight{4}` (range
   1-20) and `demolitionCostNight{200}` - the same default as
   `siteSuppliesNight`, range 0-1000000 - in the construction group
   (Settings.hpp) and `kEntries` (Settings.cpp).
   `Settings.EverySettingAtItsLimitsKeepsTheCityRunning`
   (SettingsTests.cpp:186) then runs both at their ends.
3. `ReviewConstruction` grows a demolition branch per project: pay
   `demolitionCostNight` through `PaySupplies` like the supplies (the
   owner's credits down, `costSoFar` up, Construction.cpp:312-320), then
   the building loses up to `demolishFloorsPerNight` floors - the rooms
   of the floors that go (`Room::floor`, City.hpp:109) go with them,
   `floorDemand` is cut to the floors that stand (sorted by floor,
   City.hpp:173-175), and the items whose place was one of those rooms
   go too (Items.hpp:81,88-97). When the building has no floors left it
   is erased from `city.buildings` (sorted by id, :39-44), its plot
   returns to `city.lots` - the corner the node's remaining buildings
   leave free, as generation lists the plots (City.cpp:399-415),
   inserted so the list keeps its node-then-corner order - and the
   project ends in the same pass (Validation.cpp:421-430: a project
   names a building that stands). `daysLeft` counts down as a build's
   does; the nights a demolition takes are ceil(floors /
   `demolishFloorsPerNight`), which the project's start sets (S7c and
   the test). A demolition counts in no `today` counter -
   `projectsStarted`/`projectsFinished` count sites going up.
4. The view draws a building under demolition as the scaffold with its
   current floors: `UpdateCity` (CityView.cpp:312, called from
   main.cpp:455) takes the frame's projects (SimulationHost.hpp:134-138)
   beside the city, and the scaffold condition (`IsSite` :64-71) also
   matches a building a Demolish project names. The shape cache already
   redraws a building whose floors changed (:355-364) and drops one the
   city no longer has (:365-369); the returned plot redraws the parks
   (:344-347).
5. Note for the steps after: a demolition project makes
   `IsUnderConstruction` true for its building, so hiring, homes and
   property skip it already (Careers.cpp:92, LifeCycle.cpp:109 and :177,
   CareersHomes.cpp:33, Property.cpp:188) - S7b's "no new tenants" comes
   for free. What lives in a building - tenants, a gang's turf
   (Validation.cpp:388-389) - is S7b-S7c's concern; this step's test
   works on an empty building.
**Tests:** in `tests/ConstructionTests.cpp` beside the other
construction tests, on a hand-made empty building: a Demolish project on
a 12-floor building takes 3 nights at the default rate, each night costs
`demolitionCostNight` (the owner's credits down by it, `costSoFar` by
three nights' price), the building is gone after the third night, its
plot is back in `city.lots` at the node's free corner, and
`ValidateWorldState` passes and the world saves and loads.
**Check:** build, ctest; `python scripts/context_budget.py` exits 0; the
quick run `--seed 1 --robots 2000 --days 6 --quiet` reproduces the S5c
Day 6 record exactly (9794 walks, 10 late, 161064 earned, 107472 spent,
18471 rent, money 984721 - no demolition project exists yet, so no sim
number moves). New fixture `v74-city.json`
(`mechapunk-sim --seed 33 --robots 100 --minutes 28440 --save ...`, the
README's table holds the command), `SaveFixtureTests.cpp` (:45-47) points
at it, the v73 fixture goes, and the README's table row and prose follow
(tests/fixtures/saves/README.md).

### - [ ] S7b. Moving out (careers, property)
**Depends on:** S7a. **Save change:** yes, if a notice is saved.
**Open:** `rg -n -i "evict" sim/src/CareersHomes.cpp sim/src/Property.cpp` and
the functions it finds.
**Do:** a building marked for redevelopment takes no new tenants; its
residents get `construction.noticeNights` (default 3) nights in which they
look for a home first (the eviction path that exists); its workspaces and
venues close (workers seek work, units empty). Demolition starts when
nobody lives or works there, or the notice ends (those left move as
evicted robots do).
**Tests:** after the notice nobody lives in the building; nobody was
teleported (their routes are valid).
**Check:** build, ctest, quick run.

### - [ ] S7c. The owner's rule (construction)
**Depends on:** S7b. **Save change:** no (settings only; follow the guide's
"adding a setting" recipe).
**Open:** `sim/src/Construction.cpp` (`ReviewConstruction`), `sim/src/HousingDemand.cpp`.
**Do:** each night, for one habitat at most (the oldest first) whose owner
is an organization, compare:
- now = its rent a night (occupied homes' rents);
- new = the rent a night of the building the plot would take now: floors
  as generation gives for its centrality, rooms from `RoomsOfPlan` with
  `HomeDemand`, each class's rent times the share of that class let;
- cost = demolition nights x `demolitionCostNight` + new floors x
  `siteSuppliesNight` + now x (demolition nights + new floors + notice).
Redevelop when (new - now) x `construction.paybackNights` (default 120,
range 30-720) > cost, homes are short (the HomesShort rule's vacancy test)
and the owner holds at least half the cost. Then notice, demolition, and a
Build project of the new floors (reason `Redevelopment`); a chronicle line.
**Tests:** a hand-made city with a full old 4-floor habitat on a central
plot and short homes redevelops; with homes not short it does not.
**Check:** build, ctest, the 40 day run at 10000 robots: how many
redevelopments, vacancy and rents before and after.
