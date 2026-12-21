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

### - [x] S7a. Demolition is a project (construction, saves) [REQ-140] [REQ-145]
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

**Outcome (2026-12-11):**
- `Project` gains `ProjectKind kind{Build}` (`Build`, `Demolish`) and
  `ProjectReason` gains `Redevelopment`; both name in the `glz::meta`
  specializations ("build"/"demolish", "redevelopment") and save with the
  world. `kCurrentSaveVersion` and `kOldestSupportedSaveVersion` rise to 74,
  `kGameVersion` to "0.74.0"; no migration (the oldest supported rises with
  the current). Settings `demolishFloorsPerNight{4}` (1-20) and
  `demolitionCostNight{200}` (0-1000000, the `siteSuppliesNight` default)
  join the construction group and `kEntries`; the limits test runs both ends.
- `ReviewConstruction` grows a demolition branch per project: pay
  `demolitionCostNight` through `PaySupplies` (owner's credits down,
  `costSoFar` up), take the top `demolishFloorsPerNight` floors with their
  rooms, the `floorDemand` entries for those floors and the items placed in
  those rooms; with no floors left, erase the building from `city.buildings`
  and insert its plot back into `city.lots` at the node's free corner,
  node-then-corner sorted, ending the project the same pass. `daysLeft`
  counts down as a build's; `projectsStarted`/`projectsFinished` count
  sites going up only, so a demolition counts in no `today` counter. A
  demolition makes `IsUnderConstruction` true, so hiring, homes and property
  skip the building already (S7b-S7c's "no new tenants" comes for free).
- The view draws a building under demolition as the scaffold at its current
  floors: `UpdateCity` takes the frame's projects and `IsDemolishing` joins
  `IsSite` in the scaffold condition (`main.cpp:455` passes `frame->projects`).
- Test `Construction.ADemolitionTakesAnEmptyBuildingDownFloorByFloor` on a
  hand-made empty 12-floor block: three nights at the default rate, each
  night the owner's credits and `costSoFar` down/up by `demolitionCostNight`
  (the corporation's supplies book holding exactly that - the midnight
  rollover clears it before the review bills, and the rent and upkeep the
  corporation receives go straight back into the supply market at the 100 per
  cent share the test sets), the top floors gone night by night, the plot back
  in `city.lots` at the node's free corner, `ValidateWorldState` passing and
  the world saving and loading. Tenants and a gang's turf are S7b-S7c's.
- Made room per the guide's recipe: two wage tests split out of
  `tests/CareersTests.cpp` to `tests/CareersWagesTests.cpp` (module
  `careers-wages`), the plot test to `tests/ConstructionPlotsTests.cpp`
  (module `construction-plots`) and the floor-demand test to
  `tests/ConstructionDemandTests.cpp` (module `construction-demand`) - all
  pure moves, `docs/MODULES.md` regenerated, `context_budget.py` exits 0.
- Check: build green; `ctest` 409/409 (408 base + the demolition test) at
  `-j 4` and again at `-j 8`; `context_budget.py` exit 0; the quick run
  reproduces the S5c Day 6 record exactly (9794 walks, 10 late, 161064
  earned, 107472 spent, 18471 rent, money 984721). Fixture `v74-city.json`
  generated and regenerates byte-identical, `SaveFixtureTests.cpp`
  repointed, the v73 fixture deleted and the README's table row and prose
  updated; `SaveTests`' hand-made project JSON carries the new `kind` key.

### - [x] S7b. Moving out (careers, property) [REQ-141] [REQ-142] [REQ-146]
**Depends on:** S7a. **Save change:** yes.
**Open:** `sim/src/CareersHomes.cpp` (`ReviewHomes`: the eviction path at
:52-74 - the debt trigger at :61, `pick`'s skip of a building a project
stands over at :33, `move` at :43-50, the `Evicted` memory at :71),
`sim/src/Units.cpp` (`CloseUnit` :49-74 - the close path: staff laid off
with the `LostJob` memory, `PlanAtHome` when resting, the room emptied to
an `Empty Unit`, `cityVersion_` and the event), `sim/src/World.cpp` (the
nightly order :123-150: `ReviewHomes` :126 before `ReviewConstruction`
:150), `sim/include/mechapunk/sim/Construction.hpp` (`Project`),
`sim/src/Construction.cpp` (`ReviewConstruction`: S7a's demolition
branch), `sim/include/mechapunk/sim/Settings.hpp` (the construction
group), `sim/src/Settings.cpp` (`kEntries`), `tests/ConstructionTests.cpp`,
`tests/CareersTests.cpp` (`DebtorsAreEvicted` :315-342 - the test pattern:
generate, edit the state, `Load`, `RunFor`, `ValidateWorldState`).
**Do:**
1. `Project` gets `noticeLeft` (`std::uint32_t`, 0 = no notice standing):
   the nights a redevelopment has left to move out. A save format change -
   bump `kCurrentSaveVersion` and `kOldestSupportedSaveVersion` to 75 and
   `kGameVersion` to "0.75.0" (Save.hpp), no migration, new fixture
   `v75-city.json` (the README's command), v74 goes, the README's table and
   prose follow, `SaveFixtureTests.cpp` (:45-47) points at it.
2. Setting (the guide's recipe): `construction.noticeNights{3}` (range
   0-30) in Settings.hpp and `kEntries`; `EverySettingAtItsLimitsKeepsTheCityRunning`
   (SettingsTests.cpp:186) then runs it at both ends. At 0 the notice has
   no nights: a project made with it moves its tenants out the night it is
   made and demolishes when the building stands empty.
3. The nightly move-out, in `ReviewConstruction`'s demolition branch
   before the floors come down (Construction.cpp): a Demolish project
   whose building still stands and whose notice has not run:
   - close the building's venue rooms with `CloseUnit` (Units.cpp:49-74):
     its staff are laid off (the `LostJob` memory, `PlanAtHome` when
     resting) and the units stand empty. A habitat's venues are its
     ground-floor shopfronts and the police station that takes one over
     (City.cpp:328-344); a habitat holds no crew room. Close only the
     rooms that are still venues: `CloseUnit` on a room already an
     `Empty Unit` would lay off nobody, rename it again and emit again.
   - move the residents out the way an eviction moves them
     (CareersHomes.cpp:61-74): every robot whose `apartment` stands in
     the building - an owned home moves too, for
     `ValidateWorldState` refuses a robot without a valid apartment
     (Validation.cpp:209-216) - to the cheapest free place there is
     (`pick` already skips the marked building itself, :33), the
     `Evicted` memory, `move`'s `StartWalk` when resting; a Walking robot
     moves another night (:54-56). The debt is not written off here: the
     debt eviction writes it off when it fires (:68-69), the
     redevelopment move leaves `rentOwed` as it was.
   - a gang's turf on the building is cleared (`Gang::turf`,
     Validation.cpp:385-398: a turf that is not a standing habitat fails
     the validation the building's end would fail).
   - `--noticeLeft`.
4. When the notice has run, the tenants left move as evictions above, the
   same night. The floors come down (S7a's branch) only when the building
   holds nobody - no robot's `apartment` in it and no staff in it. A
   mover's `apartment` is set the night its walk starts (`move`,
   CareersHomes.cpp:43-50), so a walk ending in the building counts as a
   resident: the building is not erased while one walks in - a walk must
   end at a room the city has (Validation.cpp:250-251) - and that robot
   moves out the night it arrives. A project with no notice standing (a
   hand-made one, a test's) moves the tenants out the night it is made
   and demolishes when the building stands empty.
5. No new tenants and no new staff come for free: `IsUnderConstruction`
   is true for a Demolish project, and `pick` (CareersHomes.cpp:33),
   `OpeningsFor` (Careers.cpp:91-93), `LifeCycle.cpp`:109 and :177 and
   `Property.cpp`:188 already skip its building. Check they hold; change
   nothing.
**Tests:** in `tests/ConstructionTests.cpp`, the `DebtorsAreEvicted`
pattern: a generated city, one habitat's tenants marked - a Demolish
project with `noticeLeft` at the setting's default - run the notice's
nights: no robot's apartment stands in the building afterwards, each one
that moved carries the `Evicted` memory and walked (not jumped: `RunFor`
past the walk as that test does, or its route checked), a venue's staff
stand laid off and the unit empty, `ValidateWorldState` passes. The city
stays valid and savable.
**Check:** build, ctest; `python scripts/context_budget.py` exits 0; the
quick run `--seed 1 --robots 2000 --days 6 --quiet` reproduces the S5c
Day 6 record exactly (9794 walks, 10 late, 161064 earned, 107472 spent,
18471 rent, money 984721 - no Demolish project exists until S7c, so no
sim number moves).

**Outcome (2026-12-11):**
- `Project` gains `noticeLeft{}` (`std::uint32_t`, the nights a
  redevelopment's notice has left to move out); glaze reflects the
  aggregate, so it saves with the project and no new `glz::meta` name
  joins. `kCurrentSaveVersion` and `kOldestSupportedSaveVersion` rise to
  75, `kGameVersion` to "0.75.0"; no migration. Setting
  `construction.noticeNights{3}` (0-30) joins the construction group and
  `kEntries`; the limits test runs both ends.
- The demolition branch makes room: `World::ReviewDemolition` moves out
  of `World::ReviewConstruction` into a new `sim/src/ConstructionDemolition.cpp`
  (module `construction-demolition`), a pure move - the headless check
  before and after (`--seed 7 --robots 2000 --days 6 --all`) reproduces
  the save byte for byte and the log line for line.
- One night of a demolition: the building's venue rooms and its police
  station close with `CloseUnit` - only the rooms still venues or
  stations, and a room whose people stand in it (location or
  destination in the room) or whose officer patrols from it
  (`onPatrol`) stays open; the residents move out the way an eviction
  moves them - the cheapest free place there is (taken and
  under-construction buildings skipped, an owned home moves too), the
  `Evicted` memory, `StartWalk` when resting, `rentOwed` left as it was;
  a gang's turf on the building clears; `noticeLeft` counts down every
  night the building stands.
- The notice gates only the demolition: the floors come down when
  `noticeLeft` is 0 and the building holds nobody - no robot's
  `apartment`, `workspace`, `location` or `destination` in it, so a walk
  ending in the building counts as a resident until it arrives, and a
  robot Walking at a midnight moves the next night's review. `daysLeft`
  decrements only on nights the floors come down, and the project list
  keeps a Demolish project while its building stands. A project made
  with no notice standing (a hand-made one, a test's) moves its tenants
  out the night it is made and demolishes when the building stands
  empty.
- Item 5 checked, nothing changed: `IsUnderConstruction` is true for a
  Demolish project, so `pick`, `OpeningsFor`, `LifeCycle` and
  `TradeProperty` already skip its building.
- Test `Construction.ARedevelopmentMovesAHomeOutBeforeItComesDown`: a
  generated city (seed 7, 200 robots), the first habitat with tenants,
  a staffed day-only venue and nobody standing in or heading for its
  venue rooms at 23:00; its tenants kept off every other move-out path
  (credits zeroed through `SetCredits` so the city still adds up,
  savings and rent owed zeroed directly), a hand-made Demolish project
  with `noticeLeft` at the setting's default, and the notice's nights
  run. Night one: every tenant's apartment stands out of the building,
  each carries the `Evicted` memory, walks on a planned route to its new
  home and left at the midnight; the day-only venues stand
  `VacantStore` with their staff laid off (`LostJob`, no workspace).
  After the notice: no robot's apartment stands in the building, each
  tenant still carries the `Evicted` memory, `ValidateWorldState`
  passes and the city saves, loads and validates again. The spec puts
  this test in `tests/ConstructionTests.cpp`, but the construction
  module's budget would overflow, so it lives in
  `tests/ConstructionMoveOutTests.cpp` - the new module's own test file,
  its helpers restated the way the fixture tests restate `ReadText`.
  S7a's empty-block test passes unchanged: an empty block's move-out is
  a no-op and `noticeLeft` defaults to 0.
- Save side: `SaveTests`' hand-made project JSON carries the new
  `noticeLeft` key (eight keys now); fixture `v75-city.json` generated
  with the README's command and regenerates byte-identical,
  `SaveFixtureTests.cpp` repointed, the v74 fixture deleted and the
  README's table row and prose updated.
- Check: build green; `ctest` 410/410 at `-j 4`; `context_budget.py`
  exit 0 (construction ~24k, construction-demolition ~19k); the quick
  run reproduces the S5c Day 6 record exactly (9794 walks, 10 late,
  161064 earned, 107472 spent, 18471 rent, money 984721).

### - [x] S7c. The owner's rule (construction) [REQ-143] [REQ-144]
**Depends on:** S7b. **Save change:** yes - the setting is saved state (the
guide's recipe, step 4: "It is saved state: bump the version"), and the new
event kind is a format change too (rule 3: "an enum value").
**Open:** `sim/src/Construction.cpp` (`ReviewConstruction`: the nightly
advance :308-345, the new-site decisions :379-400, `startSite` :87-153,
`homesShort` :264-283), `sim/src/HousingDemand.cpp` (`HomeDemand` :18-52),
`sim/src/CityBuildings.cpp` (`MakeHabitat` :128-232 - the floor draw and
the plan read the estimate copies), `sim/include/mechapunk/sim/Settings.hpp`
(the construction group), `sim/src/Settings.cpp` (`kEntries`),
`sim/include/mechapunk/sim/World.hpp` (`EventKind` :207-264),
`sim/src/Chronicle.cpp` (`IsNotable` :23-56), `sim/src/Describe.cpp`
(:40+), `sim/src/Save.cpp` (the `glz::meta` names, :172),
`app/StatisticsChronicle.cpp` (:56), `app/ChronicleLists.cpp` (:145),
`tests/ConstructionTests.cpp` (`JobsTakenState` :121, `PlanHomesOn` :47-80),
`tests/ConstructionHomesTests.cpp` (the market helpers :32-64).
**Do:**
1. Setting (the guide's recipe): `construction.paybackNights{120}` (range
   30-720) in Settings.hpp and `kEntries`;
   `EverySettingAtItsLimitsKeepsTheCityRunning` (SettingsTests.cpp:186)
   then runs it at both ends. Bump `kCurrentSaveVersion` and
   `kOldestSupportedSaveVersion` to 76 and `kGameVersion` to "0.76.0"
   (Save.hpp), no migration; new fixture `v76-city.json` (the README's
   command), v75 goes, the README's table and prose follow,
   `SaveFixtureTests.cpp` (:45-47) points at it.
2. The nightly rule, in `ReviewConstruction` after the new-site decisions:
   each night, for one habitat at most, the oldest first. Walk
   `city.buildings` in order (sorted by id - generation order, so oldest
   first); a candidate is a habitat no project stands over already
   (`IsUnderConstruction` false) whose apartment rooms are all owned by
   one organization (`FindOrganization`; a generated habitat's homes
   belong to the housing trust, Founding.cpp:164 - a robot-bought room,
   Property.cpp:38, disqualifies the building). For each candidate read,
   the estimate's floor draw is made (one a candidate, whether or not it
   redevelops, as `ReviewJobs`' driver draw is made all the same,
   Careers.cpp:196-204):
   - floors: the count generation gives for the corner's centrality
     (`MakeHabitat`'s draw, CityBuildings.cpp:142-150: `Lerp` between the
     min and central mins and the max and central maxs by the entrance's
     centrality x `Urbanity`, the ground floor counted);
   - now: its rent a night - the occupied homes' rents (`RentFor`,
     Units.cpp:33-40, of the apartments robots live in);
   - new: the rent a night of the building the plot would take now: the
     plan read with `HomeDemand()` (`HabitatPlanParams` at the drawn
     height, `PlanInterior`, `RoomsOfPlan` at
     `settings.construction.baseRent`, the way `raiseFloor` reads,
     Construction.cpp:174-204), each home's rent times the share of its
     class let ((homes - empty)/homes as `HomeDemand` counts,
     HousingDemand.cpp:43-49);
   - cost: the nights demolition takes (ceil(floors /
     `demolishFloorsPerNight`)) x `demolitionCostNight` + the new site's
     nights (the drawn floors less the ground floor, as `startSite`'s
     `floors` parameter, Construction.cpp:87-153) x `siteSuppliesNight`
     + now x (those nights + `noticeNights`).
   Redevelop when (new - now) x `paybackNights` > cost, homes are short
   (the same `homesShort()` the nightly build reads, Construction.cpp:
   264-283), and the owner holds at least half the cost (its credits x 2
   >= cost). At most one habitat redevelops a night: the first that
   redevelops ends the rule.
3. The decision night pushes a Demolish project on the habitat (reason
   `Redevelopment`, `noticeLeft` = `noticeNights`, `daysLeft` = the
   demolition nights - the project's start sets them, as S7a says). S7b's
   branch then runs the notice: the venues close, the turf clears, the
   tenants move out; the floors come down when the building stands empty
   or the notice has run.
4. When a Demolish project of reason `Redevelopment` ends its nights (S7a's
   branch erases the building and returns the plot), the Build project of
   the new floors starts on that plot the same pass - the plot the erased
   building's entrance stood on, not the nearest free one, consumed as
   `startSite` consumes a plot (Construction.cpp:91-136); its floors are
   drawn as generation gives for the corner's centrality then (the
   decision's draw was the estimate), its owner the project's owner, its
   reason `Redevelopment`, its name "Hab Block" as the homes' sites take
   (Construction.cpp:384). The loop walks the projects in their saved
   order: a new project is pushed after the walk (a push during it
   invalidates the iterator), the new id the highest there is, so both
   lists stay sorted (Construction.cpp:133).
5. A chronicle line: a new `EventKind` (`Redevelopment`), emitted once
   when the Build project starts - the old block came down and a new one
   rises on its plot; the entry's account is the owner, it names no robot.
   Add the kind to the enum (World.hpp:207-264), `IsNotable`
   (Chronicle.cpp:23-56), `Describe` (Describe.cpp:40+, in its voice,
   naming the account), the `glz::meta` name ("redevelopment",
   Save.cpp:172), the chronicle's text (app/StatisticsChronicle.cpp:56)
   and its grouping (app/ChronicleLists.cpp:145); check
   tests/GrowthChronicleTests.cpp:35's list of notable kinds. Events are
   not part of the saved state.
**Tests:** in `tests/ConstructionTests.cpp`, a hand-made city with a full
old 4-floor habitat on a central plot and short homes redevelops; with
homes not short it does not. The hand-made city as `JobsTakenState` makes
one (:121) shaped to the test: the habitat's floors and rooms as
generation or the tests' plan reads give them (`PlanHomesOn`, :47-80),
the history fabricated as `ConstructionHomesTests.cpp` counts it (:45-64:
`streakNights` saved days at the market's residents), the owner holding
the cost. Run the nights: the Demolish project appears with the notice
running; after the notice and the demolition nights a Build project of
reason `Redevelopment` stands on the old plot, the chronicle carries the
line, `ValidateWorldState` passes, the city saves and loads. The negative
city (homes not short) grows no project.
**Check:** build, ctest; `python scripts/context_budget.py` exits 0 (split
by topic as `docs/MODULES.md` describes if a module overflows); the quick
run `--seed 1 --robots 2000 --days 6 --quiet` reproduces the S5c Day 6
record exactly (9794 walks, 10 late, 161064 earned, 107472 spent, 18471
rent, money 984721 - no redevelopment can start within six days: the
shortage reads `streakNights` saved nights, seven by default,
Construction.cpp:265). And the 40 day run at 10000 robots, before any
edit and after (`--seed 1 --robots 10000 --days 40 --quiet`, to a file
under the temp dir, read with -Tail/Select-String): how many
redevelopments, vacancy and rents before and after.

**Outcome (2026-12-11):**
- Setting `construction.paybackNights{120}` (30-720) joins the construction
  group and `kEntries`; the limits test runs both ends.
  `kCurrentSaveVersion` and `kOldestSupportedSaveVersion` rise to 76,
  `kGameVersion` to "0.76.0"; no migration. Fixture `v76-city.json`
  regenerates deterministically - the 100-robot seed-33 town's trajectory
  does not move, the diff from v75 is the version, the game version and
  the `paybackNights` key - v75 goes, the README's table row and prose
  follow, `SaveFixtureTests.cpp` (:47) points at it.
- The rule is a new module, `sim/src/ConstructionRedevelopment.cpp`
  (`construction-redevelopment`, 18k): `ReviewRedevelopment(homesShortNow)`
  runs after the new-site decisions and returns at once while homes are
  not short - no draw made; `StartRedevelopmentSites(redeveloped)` starts
  the rebuild the same pass the demolition ends. `ReviewConstruction`
  reads `homesShort()` once before the advance loop and collects the
  (owner, plot) pairs the demolition branch hands back.
- The estimate reads each candidate oldest first: the floor draw
  generation gives for the corner's centrality - one a candidate whether
  or not it redevelops, as `ReviewJobs`' driver draw is made all the same
  (Careers.cpp), so the saved stream moves the same on every machine;
  `now`, the occupied homes' rents (`RentFor`); `new`, the plan read at
  the drawn height with the live `HomeDemand()`, each home's rent times
  its class's share let; `cost`, the demolition nights x
  `demolitionCostNight` + the site's nights x `siteSuppliesNight` + `now`
  x (nights + `noticeNights`). It redevelops when (new - now) x
  `paybackNights` > cost and the owner's credits x 2 >= cost; the
  decision night pushes the Demolish project (reason `Redevelopment`,
  `noticeLeft` = `noticeNights`, `daysLeft` = the demolition nights); the
  first that redevelops ends the rule.
- When a `Redevelopment` Demolish project ends its nights and the building
  is erased, the Build project starts on the plot the entrance stood on -
  consumed from `city.lots`, not the nearest free one - its floors drawn
  as generation gives then, its owner the project's owner, its name
  "Hab Block" as the homes' sites take. `EventKind::Redevelopment` emits
  once when that Build project starts, account the owner; the kind joins
  the enum at the end (no value shifts), with `IsNotable` (Chronicle.cpp),
  `Describe`, the `glz::meta` name ("redevelopment"), the app's chronicle
  text (StatisticsChronicle.cpp) and grouping (ChronicleLists.cpp), and
  the runner's `redevelopments` counter.
- `takeFloors` (ConstructionDemolition.cpp) no longer leaves the moved-out
  robots' `Evicted` memories naming rooms the erased building owned; the
  careers tests split keeps `careers` under budget (new module
  `careers-sites`, `tests/CareersSitesTests.cpp`).
- Tests: `tests/ConstructionRedevelopmentTests.cpp`, split out as
  `docs/MODULES.md` describes, makes the hand-made city - a full old
  habitat on a central plot, the shortage streak fabricated over
  `streakNights` saved days, the owner holding the cost. With homes short:
  the Demolish project appears with the notice running, the tenants move
  out, the Build project of reason `Redevelopment` stands on the old plot
  after the notice and the demolition nights, the chronicle carries the
  line, `ValidateWorldState` passes, the city saves and loads. With homes
  not short: no project grows. The existing tests that read every project
  now filter to the kind they mean (Build), the supplies test reads the
  cost after the night pays it, the style test guards its loop.
- Checks: build; `python scripts/context_budget.py` exits 0; ctest
  412/412. The quick run reproduces the S5c Day 6 record exactly - 9794
  walks, 10 late, 161064 earned, 107472 spent, 18471 rent, money 984721,
  redevelopments 0: the shortage needs its seven-night streak, which six
  days at 2000 robots do not reach.
- The 40 day run at 10000 robots, before and after: Day 40 before 51418
  walks, 29 late, 862603 earned, 542486 spent, 233080 rent, money
  4939171, rents 9/22/69/89/239, 5725 vacant; after 51697 walks, 27 late,
  863888 earned, 541158 spent, 229266 rent, money 4938805, rents
  9/22/68/89/239, 5711 vacant; redevelopments 0 in both. The trajectories
  part at Day 36 (51868 vs 51867 walks): the seven-night shortage streak
  completes by the night of Day 35 - the wealth line's vacant count
  includes the dorm beds `homesShort` does not count - so the rule fires
  that night, the estimate's draws move the stream, and the Demolish
  projects' move-outs evict 45, 58, 0 and 35 robots on Days 37 to 40
  (none before); no demolition ends inside the window, so no rebuild site
  starts and the counter stays 0.
