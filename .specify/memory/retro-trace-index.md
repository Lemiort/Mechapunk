# Retro Trace Index - REQ backfill ledger

Status: DRAFT, prepared 2026-12-21 by the planner session. The coder copies
this file to `.specify/memory/retro-trace-index.md` (phase 0 commit), then
executes the batch plan at the end. The constitution's Gate 3
(`.specify/memory/constitution.md`, "Gate 3: End-to-End Traceability") governs:
every completed task's work carries REQ-XXX tags in implementing code AND
tests; the backfill runs task by task - one commit per task file; code changes
in a backfill commit are comments only, proven by build and ctest.

## How to read this ledger

- REQ numbers are sequential in the order below and are FINAL - never renumber.
  A task's range is inclusive (its REQ- lines run from the first to the last).
- "File" names where the task file lives: the working tree, or a git reference
  for deleted files - `git show "145c810^:docs/tasks/<f>"` (finished tasks,
  deleted 2026-12-07 in 145c810), `git show "e400599^:docs/tasks/<f>"`
  (outdated tasks, deleted 2026-12-07 in e400599), and d1641fa (2026-11-27,
  the L-bodies-and-skins split).
- "Completed"/"Open" come from the task files themselves. Where the guide's
  task table (docs/IMPLEMENTATION_GUIDE.md section 8) and a task file disagree,
  THE TASK FILE WINS; known disagreements are noted in the section's Notes.
- Sources/Tests are the sim/, app/ and tests/ files the task's own step lines
  named - as of the task, not as of today. Files that moved, renamed or split
  since: tag the successor file and record the succession in the backfill
  commit body; never force a tag onto a file that no longer exists.
- Modules: `scripts/context_budget.py`'s MODULES dict is the authoritative
  file-to-module map; `docs/MODULES.md` (module map; "Which module for which
  task" from line 293; "Splitting a file" from line 395) and
  `graphify-out/GRAPH_REPORT.md` (communities from line 575) cross-check
  ownership.
- A per-REQ file column appears only where the task file names the files for
  that requirement; otherwise the coder places the tag at the rule's anchor
  inside the task's Sources set, confirming with `rg -n`. One comment may carry
  several REQ ids when one rule serves several requirements.
- Tasks with no completed work carry no REQ numbers; they are listed in the
  appendix at the end of this file.

## Chronology rule

Tasks are ordered by the date of their LAST completed step (task files and the
commit log as evidence). Same-day ties: save-version ladder first, then
letter. Known same-day clusters, in order: 2026-11-28/29 (K, L, J0, N);
2026-12-06/07 (E2, R, P0-P2c, S0-S2 - R before P because v64 precedes
v65-v67); 2026-12-12 (S8, T, U2, X start); 2026-12-15 (Y-adjusted, AA, AB, AC
- commit order); 2026-12-19 (AD, AE, AF, AG, AH, AI - commit order: AH's
e9dd1dc before AI's b74cbd6..18ec53d); 2026-12-20/21 (AJ).

## Save-version anomalies (evidence, not tasks)

- v28/v29: raised around 2026-11-28 by two settings-groundwork commits
  (60c7e84, d24a010) outside any task file's steps; K's own range is v30-v41.
- v57/v58: raised 2026-11-30 by non-task commits 40b7405 ("Plan a town's metro
  by the travel time it saves", 56->57) and 6b06bda ("Zone a growing city",
  57->58). The guide's "v57-v63" row for O is therefore wrong at its start;
  the O section's Save versions line (per the file text) is authoritative.

## Successions and lineage (read before tagging)

- I (v27, saved architectural style) was later reworked: R (v64) replaced
  style-driven massing with plate-derived buildings; S0 removed Stacked and
  Staggered; S5a removed plates from the sim. I's REQs tag the current code
  where the rule still lives (StyleOf, CityStyle.cpp); rules that no longer
  exist get their note in the commit body, not a forced tag.
- L-bodies-and-skins.md was split 2026-11-27 (d1641fa) into L-body-parts.md
  (done, position 7) and M-skins.md (dropped, no work). The old file carries
  no REQs of its own.
- P: the completed P0-P2c work lives in the OLD deleted file (position 13,
  `e400599^:docs/tasks/P-items.md`); the current `docs/tasks/P-items.md` is a
  paused stub (re-added c5614e4, 2026-12-07) with no steps - no REQs from it.
- Pure moves produce no observable REQs: J0 (position 8) carries none; P0 and
  S3's byte-identical results are recorded in their sections' Notes.
- AI: the guide's row says "(planned 2026-12-19)" but the file's own text says
  AI1-AI5 done 2026-12-19 (functional suite passed unchanged, no seed moved).
  File wins; the guide's row is stale.
- AB/AC: the file status and commits (b94e7e4, dd5fa80) date them 2026-12-15;
  the guide's row says 2026-12-19. File wins.
- S6: its section was built from committed HEAD (`git show
  "HEAD:docs/tasks/S6-inside-view.md"`) - the working-tree copy carries
  uncommitted formatting edits (one line reads broken: a dropped "(" in
  `HabitatPlanParams(building,`). Never commit or "fix" that file in the
  backfill; it is the user's edit.
- AJ: AJ1-AJ7 done, decisions 1-20 landed 2026-12-20/21; open: the first real
  release (the user's call) and decision 13's out-of-scope list. Its anchors
  must be re-checked against the committed state at execution time.

## Coverage

44 task files ever existed: 25 in docs/tasks/ today, 19 deleted (d1641fa: 1
split; 145c810: 9 finished; e400599: 9 outdated). The 34 positions below
carry completed work (33 of them carry REQs; J carries none). The remaining 10
files carry no completed work and are listed in the appendix.

## Index: task -> REQ range

| # | Task | REQ range | REQs |
|---|-------|-----------|-----|
| 01 | A - Organizations in the inspector | REQ-001..REQ-006 | 6 |
| 02 | B - Gangs | REQ-007..REQ-018 | 12 |
| 03 | C - Chronicle | REQ-019..REQ-025 | 7 |
| 04 | D - Construction | REQ-026..REQ-035 | 10 |
| 05 | I - Architecture: more building types | REQ-036..REQ-043 | 8 |
| 06 | K - A city that grows from one dormitory | REQ-044..REQ-055 | 12 |
| 07 | L - Body parts | REQ-056..REQ-067 | 12 |
| 08 | J - Performance (J0 only; zero REQs) | - | 0 |
| 09 | N - Tracks | REQ-068..REQ-078 | 11 |
| 10 | O - Routes | REQ-079..REQ-088 | 10 |
| 11 | E - Level of detail (E2 done) | REQ-089..REQ-091 | 3 |
| 12 | R - Buildings from one generator | REQ-092..REQ-101 | 10 |
| 13 | P - Items phase 1, OLD file (P0-P2c) | REQ-102..REQ-108 | 7 |
| 14 | S - umbrella: the kit in game (S0-S2) | REQ-109..REQ-118 | 10 |
| 15 | S3 - the architect moves into the sim | REQ-119..REQ-120 | 2 |
| 16 | S4 - lots and rooms (steps S4a-S5c) | REQ-121..REQ-132 | 12 |
| 17 | S6 - The inside view is the cutaway | REQ-133..REQ-139 | 7 |
| 18 | S7 - Demolition and redevelopment | REQ-140..REQ-146 | 7 |
| 19 | S8 - Venue styles in the game | REQ-147..REQ-154 | 8 |
| 20 | T - Detailed metro trains | REQ-155..REQ-159 | 5 |
| 21 | U - Sanitizer test build; elevator bookings after a raise | REQ-160..REQ-162 | 3 |
| 22 | X - Streets with buildings along them | REQ-163..REQ-172 | 10 |
| 23 | Z - No empty buildings; staged tests | REQ-173..REQ-182 | 10 |
| 24 | Y - Businesses, venue part (adjusted) | REQ-183..REQ-189 | 7 |
| 25 | AA - The metro planner grows the metro | REQ-190..REQ-195 | 6 |
| 26 | AB - A loading screen | REQ-196..REQ-198 | 3 |
| 27 | AC - The loading screen turns | REQ-199..REQ-201 | 3 |
| 28 | AD - Screen-space reflections | REQ-202..REQ-206 | 5 |
| 29 | AE - Noir weather | REQ-207..REQ-209 | 3 |
| 30 | AF - Glass roofs over the metro stops | REQ-210..REQ-212 | 3 |
| 31 | AG - Sign ads | REQ-213..REQ-218 | 6 |
| 32 | AH - Async asset loading at boot | REQ-219..REQ-225 | 7 |
| 33 | AI - Workplace redevelopment on the wage payback | REQ-226..REQ-231 | 6 |
| 34 | AJ - Delivery: the game updates itself | REQ-232..REQ-241 | 10 |
### 01. Task A - Organizations in the inspector
- File: 145c810^:docs/tasks/A-organizations-and-links.md
- Completed: all (A1-A5)
- Open: user check in game (last Done-when item)
- Save versions: none
- Sources: app/Inspector.cpp, app/Inspector.hpp, app/Links.hpp, app/Links.cpp, app/OrganizationLists.hpp, app/OrganizationLists.cpp, app/InspectorOrganization.cpp, app/InspectorInternal.hpp, app/SimulationHost.hpp, app/CityView.hpp, app/main.cpp, app/Statistics.cpp, sim/include/mechapunk/sim/City.hpp
- Tests: tests/OrganizationListsTests.cpp
- Modules: inspector (new, split from ui), statistics; lists live in the mechapunk_layout library
- REQ-001 | The inspector shows an organization: kind, sector, facts, books, owners with shares, every owned room grouped by building, every worker with shift and job.
- REQ-002 | Banks show loans given per borrower and savers count; industry shows pay percent; property and worker lists clip smoothly with thousands of rooms.
- REQ-003 | Every robot, organization, building and room name in the inspector and statistics is a link that switches the inspector to that object; double-click on a robot still jumps the camera.
- REQ-004 | BuildingLink, OrganizationLink and AccountLink select their object; a scrapped robot reads as plain text; accounts with none read "nobody".
- REQ-005 | Property, worker and loan lists are plain sorted functions (OrganizationLists) tested without a window; order never jumps between frames.
- REQ-006 | Selecting an organization keeps the open building; selecting a robot, room or building clears it; statistics names open pages through the same request.
- Notes: guide says "user to check in game"; a review found and fixed an empty workers list, empty property tables and names drawn twice; no save change - everything shown is already in WorldFrame.
### 02. Task B - Gangs
- File: 145c810^:docs/tasks/B-gangs.md
- Completed: B1-B8d, B9a-B9e (2026-11-21), B10a-B10b, B11a-B11d (2026-11-21), B12a-B12c, B13, B14a (2026-11-22), B14b (2026-11-23), B15a-g and B16 (requested 2026-11-22)
- Open: user check in game (Crime tab, gang page, gang colours); guide's task table marks B done
- Save versions: v18 (B1), v20 (B15a)
- Sources: sim Gangs.hpp, Gangs.cpp, World.hpp, World.cpp, Economy.hpp, Social.hpp, Social.cpp, Money.cpp, EconomyStatistics.cpp, Generation.cpp, Save.hpp, Save.cpp, Migrations.hpp, Migrations.cpp, Validation.cpp, Behaviour.cpp, Describe.cpp; app/Links.hpp, app/Links.cpp, app/Inspector.cpp, app/InspectorGang.cpp, app/SimulationHost.hpp, app/SimulationHost.cpp, app/CityViewInternal.hpp, app/CityView.cpp, app/CityInteriors.cpp, app/GangLists.hpp, app/GangLists.cpp, app/Statistics.cpp, app/main.cpp
- Tests: tests/GangTests.cpp (new in B2, split in B12b), tests/GangRosterTests.cpp, tests/GangCrimeTests.cpp, tests/GangOfficerTests.cpp, tests/GangListsTests.cpp, tests/SaveTests.cpp, tests/CareersTests.cpp, tests/SocialTests.cpp, tests/WorldTests.cpp
- Modules: gangs, gang-lists, gang-officer, saves, inspector, statistics, ui, view-core, view-interiors, view-robots, world, social, generation, validation
- REQ-007 | save format v18: gangs, per-robot gang and arrests, crime day counters, gangMembers stat, via V17ToV18 migration and v18 fixture.
- REQ-008 | Gangs exist in new and old cities: one per 1500 robots (2-6), fixed names/colours, turf habitat, pairwise friendly/neutral/rival relations, deterministic from the save's seed.
- REQ-009 | Robots join when out of work, in debt, broke, or young in a dorm; a close friend raises the chance; officers never join; employed robots leave, three arrests expel.
- REQ-010 | Gang members rob non-friend, non-gang robots at night (3% per pair per 10 minutes); loot stays in members' credits; money adds up.
- REQ-011 | An officer on shift turns a robbery into an arrest; a member who robbed in the last hour is arrested when an officer arrives; the fine goes to City Hall.
- REQ-012 | Officers patrol venues the city was robbed in over the last hour, so arrests follow the crime's geography.
- REQ-013 | Rival gang members in one room lose 30 affinity and fight at 1%; gang outings concentrate near own or rival turf so rivals actually meet.
- REQ-014 | Statistics Crime tab plots robberies, robbed credits, arrests, fights and gang members, with a linked gang table.
- REQ-015 | Gang inspector page: colour, turf, relations, members, recent crimes, rivals in turf; a gang link opens the page and moves the camera to its turf.
- REQ-016 | Gang members wear their gang's colour in the city view (Accent uses gangColor).
- REQ-017 | save format v20: arrests name the arresting officer - chronicle "X arrested Y", officer remembers "arrested <robber>", robber "arrested by X"; V19ToV20 migrates old entries.
- REQ-018 | Robots keep two memory shares (12 ordinary, 12 crime) so arrest memories outlive the card.
- Notes: B9's original commit ticked early (lists only); review found three rules B7 claimed and had not implemented (B12a-c). Gang fights were near-zero in real cities (roadmap gap) until B14b. Money adds up verified at 10000 robots/40 days after each sim step. User to check the Crime tab, gang page and colours in the game.
### 03. Task C - Chronicle
- File: 145c810^:docs/tasks/C-chronicle.md
- Completed: all - C1, C2, C3a-C3c (split 2026-11-21), C4a-C4d (split 2026-11-24), C4e1, C4e2 (split 2026-11-24)
- Open: none
- Save versions: v19 (C1), v21 (C4e1)
- Sources: sim/include/mechapunk/sim/Chronicle.hpp, sim/src/Chronicle.cpp, sim World.hpp, World.cpp, Save.hpp, Save.cpp, Migrations.hpp, Migrations.cpp, Validation.cpp; app/SimulationHost.hpp, app/SimulationHost.cpp, app/Statistics.hpp, app/Statistics.cpp, app/StatisticsChronicle.cpp, app/StatisticsInternal.hpp, app/Inspector.cpp, app/InspectorHistory.cpp, app/InspectorInternal.hpp, app/ChronicleLists.hpp, app/ChronicleLists.cpp, app/InspectorChronicle.cpp, app/ChroniclePagesInternal.hpp
- Tests: tests/ChronicleTests.cpp, tests/ChronicleListsTests.cpp, tests/SaveTests.cpp
- Modules: chronicle, chronicle-lists, chronicle-pages, statistics, inspector, ui, saves
- REQ-019 | save format v19: a saved chronicle of up to 5000 notable events (scrapped, arrived, friends/rivals, fired, promoted, evicted, bought home, unit opened/closed, gang events, big emissions), oldest first.
- REQ-020 | Chronicle entries survive saves and migrations; validation rejects out-of-order or overfull chronicles.
- REQ-021 | save format v21: each entry carries the account its money moved for; V20ToV21 adds none to old entries, so an organization's money history starts when the game runs the save.
- REQ-022 | Statistics Chronicle tab: newest first, clipped, every robot, room, building and organization a link; filters by group, day range and name search.
- REQ-023 | The robot page's History section shows that robot's entries.
- REQ-024 | Room and building pages show "What happened here" (entries about the room or any of its rooms).
- REQ-025 | The organization page's History covers its rooms, its workers and emissions naming it as account.
- Notes: guide says "user to check in game"; C4e1 raised the save to 21 because the user answered that the organization page needs the emission's account; the frozen v18 fixture has an empty gang list (Gangs.OldSaveGrowsGangsAtMidnight covers that case); chronicle pages module was made to keep inspector under budget.
### 04. Task D - Construction
- File: 145c810^:docs/tasks/D-construction.md
- Completed: all - D1a, D1b (split 2026-11-24); D2a, D2b, D2b2 (2026-11-25), D2c, D2c2 (2026-11-26), D2c3 (2026-11-26); D3a-D3d (split 2026-11-26, done 2026-11-26); D4 (2026-11-26); D5a, D5b (2026-11-26), D5b2, D5c, D5d, D5e, D5e2a, D5e2b (2026-11-27)
- Open: none
- Save versions: v22 (D1a lots), v23 (D2a projects), v24 (D3a SiteOffice kind), v25 (D5b2 cost/reason), v26 (D5e2a counters)
- Sources: sim City.hpp, City.cpp, Construction.hpp, Construction.cpp, World.hpp, World.cpp, Save.hpp, Save.cpp, Migrations.hpp, Migrations.cpp, MigrationsEarly.cpp, Validation.cpp, Careers.cpp, Venues.cpp, LifeCycle.cpp, Property.cpp, Economy.hpp, EconomyStatistics.cpp; app/CityView.cpp, CityView.hpp, CityStatic.cpp, SimulationHost.hpp, SimulationHost.cpp, ProjectLists.hpp, ProjectLists.cpp, Inspector.cpp, InspectorInternal.hpp, InspectorProject.cpp, InspectorRobot.cpp, InspectorOrganization.cpp, Links.hpp, Links.cpp, main.cpp, Statistics.cpp, StatisticsInternal.hpp, StatisticsConstruction.cpp
- Tests: tests/CityTests.cpp, tests/SaveTests.cpp, tests/SaveFixtureTests.cpp, tests/SaveFixtureTestsEarly.cpp, tests/ConstructionTests.cpp, tests/ConstructionCountersTests.cpp, tests/SiteOfficeTests.cpp, tests/SiteSuppliesTests.cpp, tests/CareersTests.cpp, tests/LifeCycleTests.cpp, tests/HousingTests.cpp, tests/VenueTests.cpp, tests/ProjectListsTests.cpp; fixtures tests/fixtures/saves/v22-city.json through v26-city.json
- Modules: generation, saves, saves-frozen, construction, construction-counters, site-supplies, careers, life-cycle, property, units, world, view-core, ui, project-lists, statistics, project-pages, inspector, robot-pages
- REQ-026 | Free land is saved state: every intersection corner no building stands on is a lot (City::lots), filled at generation and derived by V21ToV22 from old saves.
- REQ-027 | Nightly ReviewConstruction raises a habitat when market homes run short or a workplace when unemployment passes 5%, each after seven nights of shortage.
- REQ-028 | A site consumes its lot, raises one floor a night, pays 200 cr supplies a night through the owner's sector share, and ends when its nights are up.
- REQ-029 | A site's rooms cannot be rented, staffed, moved into or bought until done; the ground floor holds a SiteOffice room.
- REQ-030 | Site offices hire builders (crew of six, 07:00-15:00, wage 100); a finished site's office closes into a VacantStore and its builders are laid off.
- REQ-031 | The view draws buildings under construction as scaffolds that regrow nightly and become finished buildings without a restart (AddBuilding/RemoveBuilding).
- REQ-032 | save format v25: each project saves costSoFar and the reason it started; v26: daily stats count projects started/finished and builders employed.
- REQ-033 | Inspector project page (progress, cost, reason, builders) linked from its building, owner and builder robot pages; ProjectLists functions tested.
- REQ-034 | Statistics Property tab has a Construction section: current projects table plus by-day plots of started, finished and builders.
- REQ-035 | save formats v22-v26 each ship with migration, fixture and tests; money adds up over 40 days at 10000 robots.
- Notes: task complete; view and pages are for the user to check in the game. D2b2 retuned the two triggers because as shipped they could never fire. Many module splits made budget room (SaveFixtureTestsEarly, MigrationsEarly, units/VenueTests, life-cycle, SiteOfficeTests, SiteSuppliesTests, ConstructionCountersTests, project-pages, robot-pages, construction-counters).
### 05. Task I - Architecture: more building types
- File: 145c810^:docs/tasks/I-architecture.md
- Completed: all (I1a, I1b, I2-I7), done 2026-11-27
- Open: none
- Save versions: v27 (game 0.27.0)
- Sources: sim/include/mechapunk/sim/City.hpp, sim/src/City.cpp, sim/src/CityStyle.cpp (new), sim/src/Save.cpp, sim/src/Save.hpp, sim/src/Migrations.cpp, sim/src/MigrationsMid.cpp (new), sim/src/Migrations.hpp, sim/src/Construction.cpp; app/CityStatic.cpp, app/CityView.cpp, app/CityView.hpp, app/CityViewInternal.hpp, app/Massing.hpp/.cpp (new), app/CityMassing.cpp (new), app/CityLights.cpp, app/Inspector.cpp, app/Links.hpp, app/Statistics.cpp, app/StatisticsInternal.hpp, app/main.cpp
- Tests: tests/CityTests.cpp, tests/CityStreetTests.cpp (new), tests/SaveTests.cpp, tests/CityStyleTests.cpp (new), tests/MassingTests.cpp (new), tests/SiteStyleTests.cpp (new), tests/fixtures/saves/v27-city.json (new), tests/fixtures/saves/README.md
- Modules: generation, saves, view-core, construction, inspector, statistics; new: city-streets, saves-frozen, city-styles, view-massing, site-style
- REQ-036 | Every building carries a saved architectural style - Plain, Setback, Stepped, TwinTowers, Plinth, Gabled, Sawtooth, Tower - chosen by pure StyleOf(kind, id, floors), never a new random draw; sim unchanged.
- REQ-037 | save format v27: migration V26ToV27 writes a "style" key for every building, derivable from the old save's data via StyleOf; unknown style name fails when the save is read.
- REQ-038 | Each style draws its own massing (setbacks, twin shafts, plinth, pitched/sawtooth roof, crown) within the same footprint; picking, open floors and interiors keep working; scaffold stays slabs until finished.
- REQ-039 | Facade rhythm and roof detail per style - window spacing, cornices, parapets, bays, arcade, hash-placed roof clutter; the lit-window rule keeps its old seeding.
- REQ-040 | Lights follow buildings: neon signs of later-raised buildings get point lights, removed buildings' lights are recycled, roof beacons light.
- REQ-041 | Construction sites set the style at startSite from StyleOf at the final height; the finished building keeps it; no save change.
- REQ-042 | The inspector names the style on building and site pages ("a stepped block of 9 floors", "it will be a sawtooth yard of 5 floors").
- REQ-043 | The statistics Property tab counts buildings per style, habitats and workplaces apart, from the frame's city; no saved counter.
- Notes: I1a is the guide's "making room" recipe example (pure moves, log and save proven byte-identical); V26ToV27 is the one migration calling game code (StyleOf), names spelled out in Migrations.cpp must match glz::meta<BuildingStyle>; fixture README lacked a v26 row (left out by D5e2), added in I1b; I1b split itself into the new city-styles module when City.cpp/CityTests.cpp hit file budgets; user to check in game - I2-I7 not seen, and I2's roof tilt signs (gabled slopes, sawtooth teeth) follow glm's right-handed rotation; open question for the user: functional building kinds a robot can walk into (civic hall, market hall, temple/monument) would be a bigger change, planned as task J if wanted; later reworked by tasks R/S: R built outsides from floor plates (2026-12-06), S0 removed the stacked and staggered styles (2026-12-07), S5a made the seed dorm a style (2026-12-08).
### 06. Task K - A city that grows from one dormitory
- File: 145c810^:docs/tasks/K-growing-city.md
- Completed: all (K1-K20); the file states no per-step dates (K17/K20 check runs dated 2026-11-28 in notes)
- Open: none
- Save versions: v30-v41 (steps take the next free save version; file ends at save version 41, game 0.41.0)
- Sources: sim/src/City.cpp, sim/src/CityBuildings.cpp (new), sim/src/CityInternal.hpp (new), sim/include/mechapunk/sim/City.hpp, sim/include/mechapunk/sim/Settings.hpp, sim/src/Settings.cpp, sim/src/Validation.cpp, sim/src/Generation.cpp, sim/src/LifeCycle.cpp, sim/src/Founding.cpp, sim/src/EconomyInternal.hpp, sim/include/mechapunk/sim/Economy.hpp, sim/src/Construction.cpp, sim/src/ConstructionRules.cpp (new), sim/src/World.cpp, sim/src/Streets.cpp (new), sim/src/Transit.cpp, sim/src/Metro.cpp, sim/include/mechapunk/sim/Metro.hpp, sim/src/Units.cpp, sim/src/MetroAuthority.cpp (new), sim/src/Property.cpp, sim/src/EconomyStatistics.cpp, sim/src/Settlement.cpp, sim/src/Gangs.cpp, sim/src/Chronicle.cpp, sim/include/mechapunk/sim/World.hpp; app/CityView.cpp, app/CityStatic.cpp, app/CityView.hpp, app/CityMetro.cpp, app/Statistics.cpp, app/main.cpp
- Tests: tests/SeedTownTests.cpp (new, module seed-town), tests/StreetsTests.cpp (new), tests/TransitGrowthTests.cpp (new), tests/SiteStyleTests.cpp (K6 said "or a new file" - not named), new fixtures for K16 and K19 (rule 3, not named)
- Modules: generation, city-buildings (new), validation, property, construction, life-cycle, seed-town (new), streets (new), view-core, metro, metro-authority (new), view-robots, statistics, money, gangs, chronicle, runner, ui
- REQ-044 | Seed-town mode: city.seedTown/seedGridSize/seedDormFloors/seedWorkspaces lay out one dormitory with charging bay and diner, one workshop and free plots; the --town CLI turns it on with all town settings.
- REQ-045 | Seed towns run valid: FoundGangs, IndexStations, metro drivers/officers and FoundEconomy fixed so towns without stations, police, crew room or one corporation pass validation.
- REQ-046 | Newcomers arrive with poor-to-rich savings (population.wealthSpread/richPercent/richMultiplier) drawn on fixed stream kWealthStream, never the city random stream.
- REQ-047 | Seed-town founding: city hall, central bank, one bank, housing trust, one corporation per sector with a room; share-sale capital via Pay; central bank lending is the only money created.
- REQ-048 | Beds rule: free dorm beds under construction.freeBedsPercent for streakNights nights raise a dormitory owned by the housing trust.
- REQ-049 | Immigration: population.immigration/immigrantsPerNight brings newcomers each night while a free dorm bed and job exist.
- REQ-050 | Streets grow at the edge: ReviewStreets adds a ring of nodes, edges and lots when plots fall under city.freePlotsMin, up to city.maxGridSize; the view draws streets, lamps and parks.
- REQ-051 | Metro opens stations as the town spreads (metro.stationReachMeters/minBuildings/stationCost, City Hall pays); the Metro Authority is founded with the first line and a crew room; the view follows.
- REQ-052 | Banks are founded when robots per bank exceed economy.robotsPerBank, corporations when a sector's corporations own economy.workplacesPerCorporation workplaces; capital from shares, central bank lends the shortfall.
- REQ-053 | A price index (DailyStats.priceIndex, save change) plots in the Economy tab; the central bank steps the policy rate to keep inflation near economy.inflationTargetPermille within its band.
- REQ-054 | Gangs form as the town grows (crime.robotsPerGang/minGangs/maxGangs, symmetric stances); StationOpened, BankFounded, CorporationFounded and GangFormed events are notable in the chronicle.
- REQ-055 | save format v30-v41: settings keys, DailyStats.priceIndex and the new EventKind names are saved state; defaults leave full cities and old tests unchanged.
- Notes: K9 skipped its Centrality change (Centrality only sizes the first grid in GenerateCity, never a grown one); K20's 365-day run (seed 1, 30 robots, 5.4 s): town reached 1050 robots in 53 buildings, 5x5 grid, 2 stations with its Metro Authority, 3 banks, 12 industry corporations, 2 venue chains, valid throughout - known gaps for later tasks: price index reached 1582 (venue prices 216%) with the central bank stuck at max rate 50, far over the 1% target; every robot still lives in a dorm bed since the beds rule raises dormitories while the homes rule sees no market homes; K17's 40-day note: inflation ~10%/yr vs 1% target, small towns swing with few venues, the target only moves the rate a step a night; follow-up fix after K: 28a8e15 (2026-11-28) "Fix the view of a growing town: parks, ground, metro, crew rooms, scaffolds"; K20 also touched tools/sim_runner/main.cpp (runner commit then ui commit); user decisions 1-4 recorded in the file on 2026-11-27.
### 07. Task L - Body parts
- File: 145c810^:docs/tasks/L-body-parts.md
- Completed: all (L1, L2a, L2b1-L2b6, L3a, L3b on 2026-11-28; L4-L16 on 2026-11-29; "Done when" ticked)
- Open: none
- Save versions: v42-v51 (L1 v42, L4 v43, L5 v44, L6 v45, L7 v46, L9 v47, L11 v48, L12 v49, L13 v50, L16 v51; L2b5 regenerated the v42 fixture at the same version)
- Sources: sim/include/mechapunk/sim/Body.hpp, sim/src/Body.cpp, sim/src/BodyRepairs.cpp, sim/include/mechapunk/sim/World.hpp, sim/src/World.cpp, sim/src/Behaviour.cpp, sim/src/BehaviourPatrols.cpp, sim/src/LifeCycle.cpp, sim/src/Generation.cpp, sim/src/Gangs.cpp, sim/src/Careers.cpp, sim/src/CareersHomes.cpp, sim/src/Social.cpp, sim/src/Transit.cpp, sim/src/Outings.cpp, sim/src/Save.cpp, sim/include/mechapunk/sim/Save.hpp, sim/src/Validation.cpp, sim/include/mechapunk/sim/Economy.hpp, sim/include/mechapunk/sim/Social.hpp, app/SimulationHost.hpp, app/SimulationHost.cpp, app/Props.hpp, app/Props.cpp, app/CityView.cpp, app/CityViewInternal.hpp, app/BodyLists.hpp, app/BodyLists.cpp, app/OrganizationLists.hpp, app/OrganizationLists.cpp, app/InspectorRobot.cpp
- Tests: tests/BodyTests.cpp, tests/ValidationTests.cpp, tests/EconomyTests.cpp, tests/SeedTownTests.cpp, tests/LifeCycleTests.cpp, tests/SaveTests.cpp, tests/FigureTests.cpp, tests/BodyListsTests.cpp
- Modules: bodies (new), saves, world, life-cycle, metro, units, careers, social, money, gangs, rendering, view-core, view-robots, robot-pages, statistics
- REQ-056 | Every robot has five saved body parts - head, torso, left hand, right hand, legs - each condition 0-1000 plus a lost flag.
- REQ-057 | Head and torso condition is capped by wear (max(0, kMaxWear - wear)) and mended back by clinics, wherever wear grows or is taken away.
- REQ-058 | A robot is scrapped at midnight when its head or torso reaches 0, replacing the wear-based scrapping; hands and legs never scrap.
- REQ-059 | Walking wears the legs (body.legWearPerHundredMinutes); shifts wear the hands, the dominant hand more (body.handWearPerShift, dominantHandPercent).
- REQ-060 | Fights, black-market bad parts and robberies hurt one part chosen by (id + tick) % 5, so no random draw moves; an arrest hurts nobody.
- REQ-061 | Leg condition sets speed: slow below slowLegsCondition, broken legs metro-only, lost legs crawl to clinics only.
- REQ-062 | Work needs hands: each workplace has handsNeeded; too few working hands costs body.missingHandPenalty performance points per shift.
- REQ-063 | A damaged head worsens talks (bond divisor) and punctuality (extra late minutes); a damaged torso raises the activity charge drain.
- REQ-064 | Held items (Shopping, Parcel, Baton, Tool) are saved state; free hands limit picking up; robots drop items at home, clock-in/out at stations and sites.
- REQ-065 | Repairs: clinic mends head/torso, repair shop the worse of hands/legs; lost parts replaced new at a clinic or dodgy second-hand at the black market; torso surgery when wear passes surgeryWear.
- REQ-066 | View shows the body (limp, missing hands, held items, dents); robot page has a Body section; statistics count injuries, partsLost, partsFitted, torsoSurgeries.
- REQ-067 | save format v42-v51: body, held items, injured memory kind and body day-counters saved; body settings groups; validation refuses uncapped or broken states.
- Notes: L2 split into L2a + L2b1-L2b6 (six modules) and L3 into L3a/L3b; officer-patrols, careers-homes, outings and body-lists modules created to make room; L6 log not byte-identical (injury rule working); head talk divisor built at 500, not the drafted 200; partsLost rule added late in L16; L14/L15 "not seen in the game" - user to check arm/dent/tool placement in game; LifeCycleTests Load-helper segfault on refused states left for the life-cycle module.

### 08. Task J - Performance (J0 only; zero REQs)
- File: e400599^:docs/tasks/J-performance.md
- Completed: J0 (2026-11-29, commit 15ece63 "Move Decide out of Behaviour.cpp into Outings.cpp")
- Open: J1, J2, J3, J4, J5a, J5b, J6 (a/b), J7, and the task's "Done when"
- Save versions: none (every step says "Save change: no")
- Sources: sim/src/Behaviour.cpp, sim/src/Outings.cpp (new)
- Tests: none new
- Modules: world (done, created module `outings`); planned steps name ui, walks, city-streets, threads (new), outings, runner
- REQs: none - J0 is a pure file split (World::Decide moved unchanged into a new module `outings`); the seed 7 log and save stayed byte-identical, so no observable behavior changed
- Notes: Dropped after J0; J1-J7 never started. Task rule: every step except J1 must leave the seed 7 log and save byte for byte identical. Baseline (2026-11-27): 10000 robots ~4 s/day, 97% in Decide; snapshots cost ~18% of a busy morning; headless 2-day run 8.4 s. Measurements predate tasks N, O, R and E2: before J2, run the timing command again and write the new baseline. scripts/context_budget.py, sim/CMakeLists.txt and docs/MODULES.md were also named in J0's Open/Do lines; no WorldInternal.hpp helper was needed.
### 09. Task N - Tracks
- File: 145c810^:docs/tasks/N-tracks.md
- Completed: all (N0, N1, N2a, N2b, N3, N4, N5a, N5b, N6a, N6b, N7a, N7b, N7d, N7c, N8a, N8b, N9; 2026-11-29/30)
- Open: none (every step ticked; the file's "Done when" checkbox itself is unticked)
- Save versions: v52-v56 (N2b v52 first, N7c v54, N8a v55, N8b v56)
- Sources: sim/include/mechapunk/sim/Guideway.hpp, sim/src/Guideway.cpp, sim/include/mechapunk/sim/TrackLaying.hpp, sim/src/TrackLaying.cpp, sim/src/TrackPaths.cpp, sim/src/TrackExtension.cpp, sim/src/TrackEdits.cpp, sim/src/DepotTrack.cpp, sim/include/mechapunk/sim/Timetable.hpp, sim/src/Timetable.cpp, sim/include/mechapunk/sim/Metro.hpp, sim/src/Metro.cpp, sim/src/Save.cpp, sim/src/Validation.cpp, sim/src/TransitGrowth.cpp, sim/src/MetroAuthority.cpp, sim/src/City.cpp, sim/include/mechapunk/sim/City.hpp, app/CityTracks.cpp, app/CityMetro.cpp, app/CityMetroInternal.hpp, app/CityDepots.cpp, app/CityRobots.cpp, app/CityView.cpp, app/CityView.hpp, app/CityViewInternal.hpp, app/CityStatic.cpp, app/CityLights.cpp, app/LineLists.hpp, app/LineLists.cpp, app/Inspector.cpp, app/InspectorLine.cpp, app/InspectorInternal.hpp, app/Links.hpp, app/Links.cpp, app/InspectorRobot.cpp
- Tests: tests/GuidewayTests.cpp, tests/TrackLayingTests.cpp, tests/TrackPathsTests.cpp, tests/TrackExtensionTests.cpp, tests/TimetableTests.cpp, tests/MetroTests.cpp, tests/ValidationTests.cpp, tests/SaveTests.cpp, tests/TransitGrowthTests.cpp, tests/MetroAuthorityTests.cpp, tests/LineListsTests.cpp
- Modules: guideway, track-laying, timetable, saves, validation, metro, view-tracks, view-metro, line-lists, inspector
- REQ-068 | A guideway is saved: track nodes with two sides, cubic Bezier segments with lengths laid in mm once, crossings and platforms; moves are segment plus direction.
- REQ-069 | Lines are saved paths over the guideway - stations, level, cycle of moves, stops incl. reversal stops - laid at generation and checked on load.
- REQ-070 | A timetable built from guideway and lines keeps trains of different lines apart on shared track, crossings and switches; a grid city's timetable matches the old formula.
- REQ-071 | The metro runs on the timetable: Ride/TrainAt/NextStopAt/PlanDriverRun query it; Route goes over lines, not axes.
- REQ-072 | Growth lays track round corners (quarter arcs, 15 m radius, 200 m/min), climbing or dropping 6 m on the curve; level follows street direction.
- REQ-073 | Lines can branch and share track: shared blocks split segments into junctions; the timetable holds both lines' trains apart on them.
- REQ-074 | City Hall opens a station at any reachable node and pays metro.trackCostPerBlock for its connecting track; an unconnected station waits and is retried nightly.
- REQ-075 | Each line saves its own depot; depot track (spur, throat, sidings) is laid in the sim and trains leave by it; depots only raised where track fits.
- REQ-076 | The view draws the guideway - deck beams, rails, columns, bumpers, curves - with stations and stairs per platform; riders use the platform end their route names.
- REQ-077 | Lines and stations are inspectable: a line page, a station page, and links from the robot page's riding line.
- REQ-078 | save format v52-v56: guideway, lines, per-line depot and validation of the whole graph; validation refuses broken geometry, cycles and depots.
- Notes: new modules created along the way: view-lights, site-office (N0), track-paths (N7a), track-extension (N7b/N7d), track-edits and depot-track (N8b), line-pages (N9); N7b changed at the user's request (level by direction; sharing split off into N7d, added 2026-11-30, run before N7c); depot play-test fix 2026-11-30; timetable does not reserve depot spur blocks (used only outside service); N6a, N6b, N8b, N9 "not seen in the game" - user to check decks, rails, crossovers, columns, platform stairs and depot track in game.

### 10. Task O - Routes
- File: 145c810^:docs/tasks/O-routes.md
- Completed: all (O0-O12 incl. splits O3c1, O3c2a, O3c2b, O3c2c; O1-O3c2b on 2026-12-03, O3c2c-O12 on 2026-12-04; "Done when" ticked)
- Open: none
- Save versions: v59-v63 per the step notes (O3a v59, O3d v60, O5 v61, O8 v62, O10 v63); the guide lists v57-v63, v57/v58 having been taken by other work
- Sources: sim/src/Walks.cpp, sim/include/mechapunk/sim/Route.hpp, sim/src/Route.cpp, sim/include/mechapunk/sim/Elevators.hpp, sim/src/Elevators.cpp, sim/include/mechapunk/sim/Boarding.hpp, sim/src/Boarding.cpp, sim/include/mechapunk/sim/Metro.hpp, sim/src/Metro.cpp, sim/include/mechapunk/sim/Timetable.hpp, sim/src/Timetable.cpp, sim/src/Validation.cpp, sim/src/ValidationRoutes.cpp, sim/src/Transit.cpp, sim/src/MetroAuthority.cpp, sim/src/Settlement.cpp, sim/src/LifeCycle.cpp, sim/src/World.cpp, sim/include/mechapunk/sim/World.hpp, sim/include/mechapunk/sim/Economy.hpp, sim/include/mechapunk/sim/City.hpp, sim/src/EconomyStatistics.cpp, sim/src/Generation.cpp, app/SimulationHost.hpp, app/SimulationHost.cpp, app/CityRoutes.cpp, app/RouteWalks.hpp, app/CityMetro.cpp, app/CityMetroInternal.hpp, app/CityRobots.cpp, app/CityView.cpp, app/CityView.hpp, app/CityViewInternal.hpp, app/Interior.hpp, app/InteriorKit.hpp, app/Interior.cpp, app/InspectorRobot.cpp, app/RouteLists.hpp, app/RouteLists.cpp, app/BodyLists.hpp, app/BodyLists.cpp, app/Statistics.cpp, app/StatisticsInternal.hpp, app/StatisticsTransport.cpp
- Tests: tests/RouteTests.cpp, tests/TransitTests.cpp, tests/ValidationRouteTests.cpp, tests/RouteWalksTests.cpp, tests/ElevatorTests.cpp, tests/NavigationTests.cpp, tests/BoardingTests.cpp, tests/LayoutTests.cpp, tests/MetroTests.cpp, tests/MetroAuthorityTests.cpp, tests/RouteListsTests.cpp, tests/SaveFixtureTests.cpp, tests/OrganizationListsTests.cpp
- Modules: walks (new), routes (new), elevators (new), boarding (new), saves, validation, ui, view-routes (new), floor-plans, metro-authority, route-lists (new), robot-pages, statistics
- REQ-079 | Every walk is a saved, booked route: an ordered list of steps (Indoors, Stairs, Elevator, Street, StationStairs, Wait, Ride, Transfer) planned once at StartWalk and validated on load.
- REQ-080 | The route, not the old five ride fields, answers trips; readers (view, robot page, statistics) follow its steps; booking is a cache rebuilt on load.
- REQ-081 | Elevators: buildings of 4+ floors get one or two all-day sweeping cars; a car pass holds 8 riders; robots book a pass or take stairs, worn/broken legs prefer the elevator.
- REQ-082 | Train cars hold 16 seats and 24 standing places each, booked per place; a full train makes robots wait for the next run (up to 6), then walk.
- REQ-083 | Robots board and alight through booked doors, in the car nearest their platform exit; waits stand beside the door's car on the platform.
- REQ-084 | Crowded lines get more trains: a 03:00 review adds one when a line left over 20 robots per train and headway stays above 1.5 minutes; City Hall pays metro.trainCost.
- REQ-085 | Commuters learn crowded lines: a robot late for work because its trip beat the estimate leaves a minute earlier from then on, up to its generated punctuality.
- REQ-086 | The view rides the booked route: elevator cars drawn moving in glass shafts, boarding through the booked door to the booked place, no jumps between steps.
- REQ-087 | The robot page shows the route as a table of linked rows (current step highlighted); Transport statistics plot robots left on platforms per day.
- REQ-088 | save format v59-v63: Robot::route saved (v59), the five ride fields removed (v60), nav settings group (v61), metro capacity settings and leftOnPlatform counter (v62), per-line train count (v63).
- Notes: O3c split into O3c1/O3c2a/O3c2b/O3c2c; new modules created: route-walks, route-validation, guideway-validation (O3a), SaveFixtureTests split out of SaveTests (O3d); O5 and O8 change results (40-day numbers in their notes: late arrivals 19->37->20, wages ~106-110%); deviations recorded per step (elevator rules read at defaults by the view; loop-line rides unbooked; punctuality step added in O8); most view steps "not seen in the game" - user to check elevator rides, booked boarding and route table in game; closes the ROADMAP gaps "everyone takes the stairs" and "trains have no limit on riders".

### 11. Task E - Level of detail (E2 done)
- File: e400599^:docs/tasks/E-level-of-detail.md
- Completed: E1 (profiling; done in task J, 2026-11-27 measurements), E2 (2026-12-06)
- Open: E3 (moved to task J steps J2-J4), E4 (compact the biggest save keys), E5 (interpolate needs bars in the view)
- Save versions: none (E4, open, would change saves without migration)
- Sources: none named
- Tests: none named
- Modules: world
- REQ-089 | Needs update every 30 minutes (was 10), for every robot; effects stay written per ten minutes, kPeriodScale (3) multiplying them in Apply, clinic wear repair, MendParts, so day totals equal
- REQ-090 | Decide scores outings in kScoringPeriod (10) units; talks keep their ten-minute rhythm (kSocialPeriod)
- REQ-091 | A fight can no longer push wear past kMaxWear (fixed on the way)
- Notes: E2's 40-day check (seed 1, 10000 robots): talks 76264 (was 76794), friends 8249 (8217), 12070 charging visits (11567), money adds up. The gang-outings test now runs seed 5 (seed 1's fights shifted with the random stream). The steps predate the Open/Do/Tests format, so no files are named; E2's text names the functions Apply, MendParts, Decide. E4 would compact the biggest save keys (~40 MB at 10000 robots, measured 2026-11-19). E1 and E3 moved to task J. Dropped as outdated 2026-12-07.
### 12. Task R - Buildings from one generator
- File: e400599^:docs/tasks/R-buildings.md
- Completed: R1, R2, R3, R4 (all 2026-12-06); R5's docs and budget done 2026-12-06
- Open: R5 (remaining: user to check in game - look at every style outside and opened, by day and night, both facings; nothing of R2-R4 has been seen on screen yet)
- Save versions: v64 (raised by R1)
- Sources: sim/include/mechapunk/sim/BuildingForm.hpp (new), sim/src/BuildingForm.cpp (new), sim/src/CityBuildings.cpp, sim/src/Construction.cpp, sim/src/LifeCycle.cpp, app/Plates.cpp (new), app/Massing.cpp, app/CityMassing.cpp, app/InteriorKit.hpp, app/InteriorShell.cpp
- Tests: tests/LayoutStyleTests.cpp; re-seeded because the city changed (named by test): TransitGrowth.APlannedCityGrowsAGridOfLines, Gangs.RivalMembersMeetAtGangOutings, Gangs.OfficerCoolsTheBondToAMember, Construction.ZoningKeepsHomesAndWorkApart, ASiteTakesTheFreePlotNearestTheMiddle, BuyersSkipSiteHomes, BrokenHandsAndLegsDoNotScrap; fixture tests/fixtures/saves/v64-city.json
- Modules: building-form (new), plates (new), floor-shell (new), city-buildings, construction, saves, generation, life-cycle, view-massing, floor-plans, view-interiors
- REQ-092 | One building description - its floor plates - read by the simulation, the outside, the interiors and the robots' ways, so inside and outside always agree
- REQ-093 | Ten saved styles (Slab, Setback, Terraced, Gallery, Stacked, Staggered, PointTower, Skyscraper, TwinTowers, Shed) picked by hash; old styles gone; workplaces never TwinTowers
- REQ-094 | The floor shape sets the rooms: a smaller floor holds fewer homes or workspaces; a home class that does not fit falls to the next smaller one
- REQ-095 | Generation fills floors by plate: a workplace's height is the lowest whose plates hold its workspaces; the seed town's dormitory is always a slab
- REQ-096 | The core (West or Middle) is the same on every floor, the lobby door in its street wall; plant floors hold machines; ground floors are full (stores, lobby)
- REQ-097 | Exteriors come from plates: massing runs, style facades (ribbon, punched, curtain glass, fins, louvres) and roofs (parapets, terraces, planters, machine rooms, crowns, spires, sawtooth Shed)
- REQ-098 | Interiors come from plates: core at its place, corridors, windows per bay aligned to the facade, homes per side, penthouses, galleries, plant floors; ways out take the core's place
- REQ-099 | The cutaway: opening a building draws the floors below as shells and the open floor's slab by its plate, nothing above; the city view draws no interiors
- REQ-100 | save format v64: plates and styles saved, kOldestSupportedSaveVersion 64, fixture v64-city.json; ApartmentsPerFloor replaced by HomesOn(PlateOf(...))
- REQ-101 | A newcomer with population.newcomerInterests above the number of interests no longer loops forever (generation fix)
- Notes: Guide: "R1-R4 done, R5 left: user to check in game". R5's docs/budget added building-form, plates, floor-shell to MODULES. R2-R4 never seen on screen (no screenshots without the user's say-so). R3/R4 name the functions WayOut, WayToCore, Flights, ElevatorDoor, SubmitInterior without files. The long "After R" section is task S's scope (lab-side work); the game keeps Stacked and Staggered until S removes them (a save change). Deleted as outdated 2026-12-07.
### 13. Task P - Items phase 1, OLD file (P0-P2c)
- File: e400599^:docs/tasks/P-items.md
- Completed: P0 (2026-12-06), P1 (2026-12-06), P2a (2026-12-06, save 65), P2b (2026-12-06, save 66), P2c (2026-12-07, save 67)
- Open: P3, P4 (a/b/c), P5, P6, P7, P8, P9, P10, P11, P12, P13, and the task's "Done when"
- Save versions: v65 (raised by P2a), v66 (raised by P2b), v67 (raised by P2c)
- Sources: sim/src/Arrivals.cpp (new), sim/src/Behaviour.cpp, sim/src/CityInternal.hpp, sim/src/Generation.cpp, sim/src/Items.cpp (new), sim/src/LifeCycle.cpp, sim/src/Save.cpp, sim/src/Settings.cpp, sim/include/mechapunk/sim/City.hpp, sim/include/mechapunk/sim/GameTime.hpp, sim/include/mechapunk/sim/Ids.hpp, sim/include/mechapunk/sim/Items.hpp (new), sim/include/mechapunk/sim/Save.hpp, sim/include/mechapunk/sim/Settings.hpp, sim/include/mechapunk/sim/World.hpp
- Tests: tests/ItemTests.cpp, tests/SaveFixtureTests.cpp, tests/fixtures/saves/README.md (updated with each fixture)
- Modules: completed steps touched world (P0 created module `arrivals`), items (new), settings, saves, generation, life-cycle; planned steps add validation, bodies, arrivals, careers, item-uses (new), gangs, rendering, ui, view-core, view-interiors, item-lists (new), inspector, robot-pages, statistics
- REQ-102 | Items as data: 16 kinds - plates, cups, bottles, meals, snacks, coolant, batteries, wrench, welder, scanner, baton, knife, pipe, pistol, bag, parcel - with material, quality, condition, wear and price; consumables stack
- REQ-103 | Wear and price follow the kind's table times material and quality multipliers; names decorate Dwarf Fortress style ("+fine glass cup+", "12 ceramic plates")
- REQ-104 | save format v65: the items settings group - nine stocking targets (cups, bottles, plates, meals per seat, shop goods, home plates and cups, drinks per bottle, fineEvery) - saved with the city
- REQ-105 | save format v66: the city's items saved (WorldState::items, sorted by id) with their enums named in the save
- REQ-106 | StockCity stocks every home, venue, workspace, site office, clinic, police station and black market with stock and tools; qualities drawn from a fixed item stream, 5% junk to 1% exceptional
- REQ-107 | Every new city starts stocked (World::Generate calls StockCity); a newcomer's apartment gets its plain plates and cups without a draw
- REQ-108 | save format v67: items draw ids from their own saved counter at 2^48, so stocking never shifts existing entity ids and the seed 7 story stays byte-identical
- Notes: The file's status line ("nothing done") is stale; its own ticks and the guide's second P row ("P0-P2c done (items saved and stocked, nothing uses them)") confirm P0-P2c delivered. P0 is a pure move (Act/Arrive into Arrivals.cpp, byte-identical, 361 tests). P2 split into a/b/c on the way (StockCity needed the saved field first); fineEvery waits for the nightly restock (P8, open). Save at 10000 robots grew 26,154,330 -> 41,310,874 bytes (+58.0%, 41,534 items, ~4.2 per robot); the user lifted the 20% cap on 2026-12-06, save-size work belongs to optional E4. P3-P13 (validation, held items, venues serving from stock and running out, tools, batteries, weapons, prop meshes, figures holding items, rooms showing items, item pages, statistics) never started; the file was deleted as outdated 2026-12-07 and a current stub exists (handled by batch 8).
### 14. Task S - umbrella: the kit in game (S0-S2)
- File: docs/tasks/S-kit-in-game.md
- Completed: own steps S0, S1, S2 (2026-12-07); status line also records S3 (2026-12-08), S4a/S5a/S5b (2026-12-08), S5c (2026-12-09), S6a (2026-12-09), S6b-S6f (2026-12-11), S7a-S7c (2026-12-11), S8a-S8d (2026-12-12) done in sub-files; "task S is finished"
- Open: none
- Save versions: v68 (S0, its own step); task total v68-v78 (status line ends at save version 78; status also notes save 73 for S6a, 77 and 78 for S8)
- Sources: sim/include/mechapunk/sim/City.hpp, sim/include/mechapunk/sim/BuildingForm.hpp, sim/src/CityStyle.cpp, sim/src/BuildingForm.cpp, sim/src/Save.cpp, app/Massing.cpp, app/BuildingKit.hpp, app/BuildingKitInternal.hpp, app/BuildingOrnaments.cpp, app/BuildingStyles.cpp, app/Plates.hpp, app/Interior.hpp, app/GameKit.hpp, app/GameKit.cpp (both new), app/CityMassing.cpp, app/CityView.hpp, app/BuildingLab.cpp, app/KitLook.hpp, app/KitLook.cpp (both new)
- Tests: tests/GameKitTests.cpp (new, in layout_tests); tests/fixtures/ save fixture replaced (v64-city.json lineage)
- Modules: generation, saves, view-massing, game-kit (new)
- REQ-109 | Stacked and Staggered building styles removed; old saves stop loading (no migration, rule 3).
- REQ-110 | save format v68: save version 68, kOldestSupportedSaveVersion 68, game version 0.68.0; fixture replaced.
- REQ-111 | Every game building is described as kit params (KitOf): style mapped, 26 x 22 lot, seed id, 3.2 m floor height constant, interiors off.
- REQ-112 | Style mapping: habitat-with-dorms -> LabStyle::Dorm; home styles keep their names; workplaces Shed/Skyscraper keep theirs, all others -> OfficeTower.
- REQ-113 | The kit's street door stands at the game's lobby door (CoreMiddle of the core), so a robot walks in through a door, not a wall.
- REQ-114 | Style rules widened: 26 x 22 lots, 1-40 floors (skyscraper from 16, twin towers from 8, deck access to 16, sheds to 3); terrace no shallower than 12 m.
- REQ-115 | Determinism: the same building gives the same kit pieces twice; no piece outside the 26 x 22 footprint by more than 2 m (blade signs hang 2 m out).
- REQ-116 | The city view draws closed buildings with the lab's kit pieces (GenerateBuilding replaces MassingBlocks/AddFacade/AddRoof); opened buildings (cutaway) and construction sites stay as they were.
- REQ-117 | Piece colours, neon, lit windows and ornament fitting shared by lab and view (KitLook); draws are instanced per mesh and material, built once per finished building.
- REQ-118 | Lit windows at night from a hash of building, floor and piece index, as the old AddFacade did.
- Notes: Umbrella beyond sub-files: it holds the task's decisions (user 2026-12-07: remove Stacked/Staggered, exteriors first then lots then interiors then venue styles; one description for sim and view; lots of varied size with rooms; home mix from the housing market; redevelopment pay-back rule; architecture not selectable) and the rule shaping every step (outside, inside and robots' ways must agree; kit at 3.2 m floors; door at the lobby; cutaway drawn the old way until S3). Steps S3, S4/S5, S6, S7, S8 were cut into their own files (other batches). S0-S2 and S8a-S8d "not yet seen in the game"; guide says user to look in the game. Follows task R (file in git history).
### 15. Task S3 - the architect moves into the sim
- File: docs/tasks/S3-architect-in-sim.md
- Completed: all (S3a done 2026-12-07; S3b done 2026-12-08)
- Open: none
- Save versions: none
- Sources: sim/include/mechapunk/sim/architect/{KitPlan.hpp, KitFloorplate.hpp, LabPlan.hpp, LabTowerHomes.hpp, LabMall.hpp, LabWorkGrid.hpp} (moved from app/), sim/src/architect/{BuildingStyles.cpp, LabInteriorPlan.cpp, LabInteriorWork.cpp, LabInteriorTower.cpp, LabInteriorMall.cpp, LabInteriorHomes.cpp} (moved from app/), app/BuildingKit.hpp, app/BuildingKit.cpp, app/BuildingKitInternal.hpp, app/LabInterior.hpp, app/LabInteriorWalls.cpp, app/LabFurnish.hpp, sim/CMakeLists.txt, CMakeLists.txt
- Tests: none new (throwaway piece-dump test added then deleted); existing lab tests LabInterior*, LabWork*, BuildingKit*, GameKit* pass unchanged in layout_tests
- Modules: building-kit, lab-plan (new in S3a), lab-* topic modules (lab-interior, lab-work, lab-mall, lab-tower, lab-homes, etc. keep names, files move under sim), sim/architect
- REQ-119 | The architect (style rules, massing, floor plans: PlanInterior, PlanWorkInterior, LabStyle, StyleRules, KitParams) lives in the sim library at sim/architect/, usable by the sim without any app/ or glm dependency.
- REQ-120 | Pure move, no behaviour change: piece output byte-identical (42,179,883-byte dump, SHA256 match, 18 styles, seeds 1-3); seed 7 replay byte for byte (save JSON and 286,524 log lines identical).
- Notes: No save change; context budget passes (largest building-kit 24.3k); ctest 398/398 both steps. Guide says keep this file for S4's anchors; guide marks "user to look in the game" although the file states the moves are invisible.
### 16. Task S4 - lots and rooms (steps S4a-S5c)
- File: docs/tasks/S4-lots-and-rooms.md
- Completed: all (S4a done 2026-12-08; S5a done 2026-12-08; S5b done 2026-12-08; S5c done 2026-12-09)
- Open: none
- Save versions: v69 (S4a), v70 (S5a), v71 (S5b), v72 (S5c)
- Sources: sim/include/mechapunk/sim/City.hpp, sim/include/mechapunk/sim/BuildingForm.hpp (deleted S5c), sim/src/BuildingForm.cpp (deleted S5c), sim/src/CityBuildings.cpp, sim/src/CityStyle.cpp, sim/src/Construction.cpp, sim/src/Save.cpp, sim/src/Units.cpp, sim/src/Corporations.cpp, sim/src/Settings.cpp, sim/src/CityInternal.hpp, sim/src/HousingDemand.cpp (new), sim/src/Zoning.cpp (new, split), sim/CMakeLists.txt, sim/include/mechapunk/sim/architect/BuildingPlan.hpp (new), sim/src/architect/BuildingPlan.cpp (new), sim/include/mechapunk/sim/architect/PlanRooms.hpp (new), sim/src/architect/PlanRooms.cpp (new), sim/include/mechapunk/sim/architect/LabPlan.hpp, sim/src/architect/LabInteriorPlan.cpp, app/GameKit.hpp, app/GameKit.cpp (removed S4a, became BuildingPlan), app/CityView.cpp, app/CityMassing.cpp, app/CityStatic.cpp, app/Statistics.cpp, app/Plates.hpp, app/Plates.cpp (receives the sim's plate copy), app/Massing.cpp, app/Interior.hpp, app/InteriorKit.hpp, app/InteriorHomes.cpp, app/CityInteriors.cpp, app/CityRoutes.cpp, app/CityRobots.cpp
- Tests: tests/BuildingPlanTests.cpp (renamed from tests/GameKitTests.cpp), tests/CityTests.cpp, tests/CityHomesTests.cpp (new), tests/ZoningTests.cpp (new), tests/PlatesTests.cpp (new), tests/CityWorkplacesTests.cpp (new), tests/CityStyleTests.cpp, tests/SaveFixtureTests.cpp, tests/SettingsTests.cpp, tests/MassingTests.cpp, tests/LayoutTests.cpp, tests/LayoutStyleTests.cpp, tests/RouteWalksTests.cpp, tests/HousingTests.cpp, tests/SeedTownTests.cpp, tests/ConstructionTests.cpp, tests/GangOfficerTests.cpp (re-seeded), tests/BuildingFormTests.cpp (deleted, split), tests/fixtures/saves/v69-city.json, v70-city.json, v71-city.json (deleted in S5c), v72-city.json
- Modules: saves, city-buildings, construction, view-massing, city-styles, game-kit, plates, zoning (new), generation
- REQ-121 | A building saves its lot (lotWidth along the street, lotDepth back from it, metres); validation refuses a lot under the style's least or over 32 m.
- REQ-122 | save format v69: building's lot saved; oldest supported 69, no migration; fixture v69-city.json.
- REQ-123 | LotFor: lot = style's least + share of the room up to 32 m (id hash + centrality); deterministic - one seed gives one lot at any floor count.
- REQ-124 | The view stands, picks, signs and scaffolds buildings on their own lot (centre offset by street/2 + 1.6 m pavement + lot/2), not the fixed 26 x 22.
- REQ-125 | Dormitory is a building style (saved "dorm", named "dormitory"); only the seed dormitory wears it until S6 - StyleOf never picks it; plates and bed counts unchanged.
- REQ-126 | save format v70: seed dormitory saves "dorm"; fixture v70-city.json; quick-run baseline reproduced exactly.
- REQ-127 | Homes and stores come from the architect's plan; every room saves its unit index; class, rent, capacity and names follow the plan's units (Studio/OneBed/TwoBed/ThreeBed/DormRoom map to market classes).
- REQ-128 | save format v71: rooms save their unit index; fixture v71-city.json at minute 28371 (moved: no walking robot at 28370).
- REQ-129 | Ground-floor shop units become stores by the generation's rotation; the rest stand as ownerless, empty VacantStore "Empty Unit" rooms until a chain opens them (exempt from no-owner and capacity checks).
- REQ-130 | Construction-site habitat demand comes from the housing market (per class, 10 + 90 x the share of homes let, World::HomeDemand); generated habitats use the fixed mix {40, 30, 20, 10}.
- REQ-131 | Workspaces: open zones (Office, Workshop, Production, Market, Racks, Ward) become rooms, capacity = zone area / deskArea (city.deskAreaSquareMeters, default 8, range 4-20), clamped 2-40; workplace height is the least holding the jobs.
- REQ-132 | save format v72: plan-based workplaces (fixture v72-city.json, minute 28440); sim's plates (BuildingForm) deleted - view's copy in app/Plates.* until S6c; settings city.towerJobs, city.workspacesPerFloor, construction.workspacesPerFloor, construction.workspacePlaces removed.
- Notes: Between S4a and S6 an opened building still shows the old 26 x 22 floor plans - expected, S6 replaces them. S5a's first dispatch gave Dorm to generated dormitories and shifted the economy (five failing behaviour tests); revised decision keeps StyleOf's style there until S6, with deferral comments in the code. S5b/S5c moved homes tests to CityHomesTests.cpp and the zoning test to ZoningTests.cpp to fit the 25k budget (pure moves, proven byte-identical at seed 7). 40-day balance numbers recorded before/after (S5b: median wealth 359 -> 209 cr; S5c: rents 9/22/69/89/239, money adds up). Guide's dates (S5a 12-09, S5b 12-10, S5c 12-11) differ from the file's own Done dates (12-08, 12-08, 12-09); file text preferred. ctest 400 -> 401 -> 403 -> 406 across the steps.
### 17. Task S6 - The inside view is the cutaway
- File: HEAD:docs/tasks/S6-inside-view.md (read from committed HEAD; the working-tree copy carries uncommitted formatting edits and was NOT used)
- Completed: all (S6a-S6f; Outcome 2026-12-11)
- Open: none
- Save versions: v73 (raised in S6a only)
- Sources: sim/src/Construction.cpp, sim/include/mechapunk/sim/City.hpp, sim/src/Save.cpp, sim/include/mechapunk/sim/Save.hpp, sim/include/mechapunk/sim/architect/PlanRooms.hpp, sim/include/mechapunk/sim/architect/LabPlan.hpp, sim/src/ConstructionRules.hpp; app/CityInteriors.cpp, app/LabInterior.hpp, app/KitLook.hpp/.cpp, app/BuildingKit.cpp/.hpp, app/BuildingLab.cpp, app/CityRobots.cpp, app/Interior.hpp, app/Interior.cpp, app/Props.hpp, app/LabInteriorRooms.cpp, app/RouteWalks.hpp, app/LabInteriorWalls.cpp, app/PlanWays.cpp (new), app/PlanDetours.cpp (new), app/CityRoutes.cpp, app/CityMassing.cpp, app/FurnitureSpots.cpp, app/FloorRooms.cpp (new); removed: app/InteriorKit.hpp, app/Massing.*, app/Plates.*
- Tests: tests/ConstructionTests.cpp, tests/SaveTests.cpp, tests/SaveFixtureTests.cpp, tests/LayoutTests.cpp, tests/RouteWalksTests.cpp, tests/PlanWaysTests.cpp, tests/FloorRoomsTests.cpp (new), tests/InteriorCutTests.cpp, tests/WaySources.hpp; removed: tests/MassingTests.cpp, tests/PlatesTests.cpp, tests/LayoutStyleTests.cpp, tests/FurnitureSpotsTests.cpp (renamed); fixture tests/fixtures/saves/v73-city.json
- Modules: construction, view-interiors, view-robots, view-routes, floor-plans, view-lights, view-massing
- REQ-133 | Save format v73: a construction-raised building records the home demand each floor's plan read (floor-to-demand list, empty for generated buildings); the v73 fixture loads and round-trips.
- REQ-134 | Opening a building re-plans its interior as the sim cut it and draws the lab's cutaway — walls, doors and furniture at the cut height — replacing the old wall boxes.
- REQ-135 | Room picking tiles are the plan's unit rectangles; each saved home/store room's unit index matches its floor's re-planned units by class/shop.
- REQ-136 | Robots stand at the room's furniture: residents sleep on beds, sitters on sofas/chairs, workers at desks/workbenches/machines, staff behind counters.
- REQ-137 | Every room's way runs from its spot through the unit door, floor openings, the core, the stair and the lobby out to the pavement, crossing no wall.
- REQ-138 | The cutaway's massing walls, slab, lamps and lift cars are drawn from the kit pieces and the plan's shafts.
- REQ-139 | The old floor-plan pipeline (Interior*, Massing, Plates, PlanFloor) is deleted; rooms, spots, tiles and ways come from the re-planned units.
- Notes: Part of task S (depends on S5). S6f's deletion landed in two commits (3f30e2e + part 2 = 6187500). Known soft spot: a room without a valid saved unit gets the next free one in room order, which after kind changes can put a robot in the next unit — user to look at the workplaces' ground floors. User has not yet looked at the cutaway. Test count 407; quick run reproduces the S5c Day 6 record (money 984721).
### 18. Task S7 - Demolition and redevelopment
- File: docs/tasks/S7-redevelopment.md
- Completed: all (S7a-S7c; Outcomes 2026-12-11)
- Open: none
- Save versions: v74 (S7a), v75 (S7b), v76 (S7c)
- Sources: sim/include/mechapunk/sim/Construction.hpp, sim/src/Construction.cpp, sim/src/ConstructionDemolition.cpp (new), sim/src/ConstructionRedevelopment.cpp (new), sim/include/mechapunk/sim/Settings.hpp, sim/src/Settings.cpp, sim/include/mechapunk/sim/Save.hpp, sim/src/Save.cpp, sim/src/CareersHomes.cpp, sim/src/Units.cpp, sim/src/World.cpp, sim/src/HousingDemand.cpp, sim/src/CityBuildings.cpp, sim/include/mechapunk/sim/World.hpp, sim/src/Chronicle.cpp, sim/src/Describe.cpp; app/CityView.cpp, app/main.cpp, app/StatisticsChronicle.cpp, app/ChronicleLists.cpp
- Tests: tests/ConstructionTests.cpp, tests/ConstructionMoveOutTests.cpp (new), tests/ConstructionRedevelopmentTests.cpp (new), tests/CareersTests.cpp, tests/SettingsTests.cpp, tests/SaveFixtureTests.cpp, tests/GrowthChronicleTests.cpp, tests/ConstructionHomesTests.cpp; new splits tests/CareersWagesTests.cpp, tests/ConstructionPlotsTests.cpp, tests/ConstructionDemandTests.cpp, tests/CareersSitesTests.cpp; fixtures tests/fixtures/saves/v74/v75/v76-city.json
- Modules: construction, construction-demolition, construction-redevelopment, construction-plots, construction-demand, careers, careers-wages, careers-sites, property, saves
- REQ-140 | Demolition is a project: nightly it pays a demolition cost and removes up to demolishFloorsPerNight floors; the last floor gone erases the building, returning its plot to the city's lots.
- REQ-141 | A redevelopment demolition runs a notice: venue rooms and the police station close, staff are laid off, residents move out eviction-style and any gang turf clears before floors come down.
- REQ-142 | Floors come down only when the building holds nobody — no robot's apartment, workspace, location or destination stands in it.
- REQ-143 | An owner redevelops a one-organization habitat when homes are short, the owner holds at least half the cost and the extra rent's payback beats it; at most one per night.
- REQ-144 | When a redevelopment demolition ends, a Build project rises on the same plot and a Redevelopment chronicle line names the owner.
- REQ-145 | Save format v74: a project carries a kind (build/demolish) and reason (redevelopment); the v74 fixture loads and round-trips.
- REQ-146 | Save format v75-v76: a project carries noticeLeft and settings noticeNights/paybackNights are saved; the v75/v76 fixtures load and round-trip.
- Notes: New sim/test modules were created mid-work to keep context budgets. 40-day run at 10000 robots: redevelopments 0 before and after; trajectories part at Day 36 and Demolish projects evict 45/58/0/35 robots on Days 37-40, but no demolition ends inside the window so no rebuild starts and the counter stays 0 (redevelopment rarely fires in the observed window). Quick run reproduces the S5c Day 6 record. User to look in the game.
### 19. Task S8 - Venue styles in the game
- File: docs/tasks/S8-venue-styles.md
- Completed: all (S8a-S8d; Outcome 2026-12-12)
- Open: none
- Save versions: v77 (S8b), v78 (S8c)
- Sources: sim/include/mechapunk/sim/City.hpp, sim/src/City.cpp, sim/src/Generation.cpp, sim/src/CityStyle.cpp, sim/src/CityInternal.hpp (Outcome names CityWorkplaceTypes.hpp), sim/src/CityBuildings.cpp, sim/src/architect/BuildingPlan.cpp, sim/src/architect/LabInteriorWork.cpp, sim/src/Validation.cpp, sim/src/Save.cpp, sim/include/mechapunk/sim/Save.hpp, sim/src/Venues.cpp, sim/include/mechapunk/sim/Venues.hpp, sim/src/Outings.cpp, sim/src/TransitGrowth.cpp, sim/src/CareersHomes.cpp; app/CityView.cpp, app/CityViewInternal.hpp, app/CityMassing.cpp, app/CityInteriors.cpp, app/KitLook.cpp, app/FloorRooms.cpp, app/PlanWays.cpp
- Tests: tests/CityTests.cpp, tests/CityStreetTests.cpp, tests/CityWorkplacesTests.cpp, tests/CityStyleTests.cpp, tests/ValidationTests.cpp, tests/SaveFixtureTests.cpp, tests/VenueTests.cpp, tests/LayoutTests.cpp, tests/PlanWaysTests.cpp, tests/LifeCycleTests.cpp; fixtures tests/fixtures/saves/v77/v78-city.json
- Modules: city-buildings, city-styles, generation, saves, validation, outings, units, careers, view-massing, view-core
- REQ-147 | City blocks grow from 80 m to 140 m so the big venue styles fit their corner plots; only newly generated cities rescale (no save change).
- REQ-148 | Six venue styles — mall, mini-market, police station, hospital, warehouse, factory — stand as workplace types in the lab's venue style at their own floors and least lots.
- REQ-149 | A venue lot whose least width passes the 32 m corner stands at its least; validation allows it while other styles keep the corner cap.
- REQ-150 | Cinema and theater are standalone venue buildings (BuildingKind::Venue) with their own room kinds and venue rules; robots visit them and their staff work a shift.
- REQ-151 | A city raises a pair of cinema/theater buildings per 2500 residents (at least one each; none in a seed town).
- REQ-152 | Save format v77: six venue building styles added before "dorm"; the v77 fixture loads and round-trips.
- REQ-153 | Save format v78: BuildingKind::Venue, cinema/theater styles and room kinds added; the v78 fixture loads and round-trips.
- REQ-154 | The view draws venue buildings: the cutaway binds rooms to halls, a coreless ground-floor hall walks straight to the street, venue buildings glow amber and the inspector says "Venue".
- Notes: Known gaps: a growing town (seed town, the default) raises no cinema or theater — construction builds only habitats and workplaces; and a closed hall becomes a vacant store that any venue may reopen. S8a lengthened walks: five robot tests took new seeds and robots with a need at zero after a fortnight rose (seeds 1-12: 27 to 100 of 300) — worth a balance look. S8c found a flatmate leaving a shared flat no longer frees it for a third robot (CareersHomes.cpp). Quick-run record moved at S8b/S8c (new baseline). User has not yet looked at it in the game.
### 20. Task T - Detailed metro trains
- File: docs/tasks/T-metro-trains.md
- Completed: all (T1-T4; Outcomes 2026-12-12)
- Open: none
- Save versions: none
- Sources: app/CityMetro.cpp, app/CityTrains.cpp (new), app/TrainLook.hpp/.cpp (new, metro-look), app/KitLook.hpp, app/Props.cpp/.hpp (PropKind::TrainCar/TrainDoor/TrainHeadlights/TrainTailLights removed), app/RouteWalks.hpp, app/CityDrivers.cpp, app/CityStatic.cpp, app/CityView.cpp; sim/src/Boarding.cpp, sim/include/mechapunk/sim/Boarding.hpp; scripts/export_forma.py; assets/forma/metro_*.forma (12 models: body, mask, door, door_glass, glass, underframe, interior, poles, seat, lights_accent, headlights_accent, taillights_accent) exported to assets/models/metro/
- Tests: tests/MetroModelTests.cpp (new)
- Modules: assets, boarding, view-metro, metro-look (new), view-robots, route-walks
- REQ-155 | Detailed models draw the metro train — yellow body, black front mask, black doors, glass windows, an interior with poles, seats, bogies and lights — replacing the old single-door car prop.
- REQ-156 | Each car has two doors a side; the door leaves slide apart on the platform side as the doors open, standing round the sim's booked DoorAt points.
- REQ-157 | Seats and standing places fit the car: a seat sits at least 0.9 m from a door's middle and ends before the cab; 16 seats and 24 standing places fit.
- REQ-158 | The car behind is the same model turned half round so each end is a cab; head lamps light at the driving end, tail lamps at the other.
- REQ-159 | A rider on a seated place is drawn sitting facing across the car toward the aisle; the driver sits in the cab's seat facing ahead.
- Notes: No save change (places are not saved geometry; bookings are rebuilt from routes). T2 deviated from the task's numbers: seats end at 4400 mm and standing places at 4000 mm (not 4600) to stay on the seat grids and clear the cab wall; metro.seatsPerCar runs 0-30 (was 0-32). T3 follow-up (2026-12-19): the body looked like a mirror and windows too transparent, so Finish::Lacquer moved to painted-car-body values and the windows darkened/thickened (tinted glass). route_detail::DoorFor still puts a rider at the car's middle (a wall now) but has no app caller. The user has not seen any of it in the game.
### 21. Task U - Sanitizer test build; elevator bookings after a raise
- File: docs/tasks/U-sanitizer-and-lifts.md
- Completed: U2 (done 2026-12-12); the bad_alloc fix dce0773 (2026-12-11, landed before the task's steps)
- Open: U1 (sanitized suite: ctest passed 2026-12-12; still open - the full 4000-day town run and the one-command script)
- Save versions: none (U2: "No saved state (Rebuild on load)")
- Sources: sim/src/Elevators.cpp (ElevatorBookings), sim/src/Settlement.cpp (SettleEconomy's nightly Forget), sim/src/Construction.cpp (the raise; dce0773)
- Tests: tests/ElevatorTests.cpp (U2's two tests; the dce0773 fix's test is named Elevators.*)
- Modules: elevators (plus build/tests process)
- REQ-160 | Elevator passes are forgotten nightly (ElevatorBookings::Forget, called in SettleEconomy): passes older than the current minute go, so a normally completed ride no longer holds its place forever. | sim/src/Elevators.cpp, sim/src/Settlement.cpp
- REQ-161 | A ride booked before a building raise gives its place back: the booked pass (masks, lastArrival) is kept on the step so Release needs no recomputation. | sim/src/Elevators.cpp
- REQ-162 | The heap-corruption fix (dce0773): elevator floor masks survive a raise; test Elevators.APassBookedBeforeARaiseServesTheNewFloors. | sim/src/Elevators.cpp, sim/src/Construction.cpp, tests/ElevatorTests.cpp
- Notes: U1 state 2026-12-12: sanitized ctest ran (438 tests, ~85 s, all pass; one trap in test code - World.RobotsGoOutAgain... - fixed in c886247); the 4000-day town reached day 1694 in ~25 min with no trap, memory flat near 40 MB, then the machine BSOD'd (not the game). Quick-run save is byte-identical with and without Forget, so the record does not move. Guide: "U2 done 2026-12-12; U1 open; the bad_alloc fix dce0773 done".
### 22. Task X - Streets with buildings along them
- File: docs/tasks/X-streets-and-land.md
- Completed: all 26 steps (X1a-X8d), 2026-12-12 to 2026-12-13
- Open: none
- Save versions: v79 (X4: Building::frontage), v80 (X7c4: City::lots gone); file records start 78, end 82 (guide row: v79-v82)
- Sources: sim/include/mechapunk/sim/{City.hpp,Land.hpp,World.hpp,Construction.hpp,TrackLaying.hpp,Settings.hpp}, sim/src/{DepotTrack.cpp,City.cpp,Streets.cpp,Land.cpp,CityInternal.hpp,CityBuildings.cpp,Validation.cpp,Construction.cpp,ConstructionRedevelopment.cpp,MetroAuthority.cpp,ConstructionDemolition.cpp,CityPlacement.cpp,Settings.cpp}, sim/include/mechapunk/sim/Save.hpp (named "Save.hpp"), sim/include/mechapunk/sim/architect/BuildingPlan.hpp, sim/src/architect/BuildingPlan.cpp, app/{CityViewInternal.hpp,CityView.cpp,CityStatic.cpp,CityMetroInternal.hpp,CityView.hpp,CityMassing.cpp,CityRobots.cpp,CityRoutes.cpp,CityInteriorsLights.cpp,CityInteriors.cpp,CityDepots.cpp,ProjectLists.hpp,ProjectLists.cpp}
- Tests: tests/{DepotTrackTests.cpp,CityStreetTests.cpp,TransitTests.cpp,LandTests.cpp,SaveFixtureTests.cpp,StreetsTests.cpp,CityWorkplacesTests.cpp,CityTests.cpp,SettingsTests.cpp,BuildingPlanTests.cpp,CityVenueStyleTests.cpp}
- Modules: depot-track, view-core, view-metro, generation, streets, land (new), saves, city-buildings, validation, construction, construction-redevelopment, metro-authority, view-massing, view-interiors, view-robots, construction-plots, project-lists
- REQ-163 | Streets are 22 m wide everywhere (16 m carriageway, 3 m pavements); building fronts stand on the street line, 11 m from the centre.
- REQ-164 | Blocks differ in size: every column/row gap drawn independently from [blockMinMeters, blockMaxMeters] (150-230, then 90-230 from X7c4).
- REQ-165 | Land between streets is a 1 m grid; a building takes a whole-metre lot rectangle fronting a street; land is derived, never saved.
- REQ-166 | save format v79: every building has a saved Frontage (edge from/to, side, offset); entrance is the lot's nearer end node.
- REQ-167 | Construction, redevelopment and depots (generated and later built) stand on free frontage found by FindFrontage on a LandMap.
- REQ-168 | View draws buildings on their frontage lot with four facings; parks on free street front stretches; depots on their lot.
- REQ-169 | save format v80: CityLot, City::lots and kCornersPerNode removed; corners gone; validation fails a building without a frontage.
- REQ-170 | CentralityOf measures centrality in metres over the city's bounding box (one centrality, GridSizeOf gone).
- REQ-171 | Density is the built share of street frontage (builtFrontagePercent, default 60); generation starts at 4x4 and grows until buildings fit.
- REQ-172 | Lots are sized by each style's own LotFor rules (min/max width/depth), no 32 m corner cap; validation checks the same range.
- Notes: user to look in the game. Bugs fixed en route: short spiral megatower wrapped floors below its base (MassingTests.cpp); view's way out ignored a tower's spine hall / cut diagonals into the core wall (app/PlanWays.cpp). Known gap recorded after X8b-X8d: planned metro grew mostly 2 lines in 15 days (0 of 20 reach 3, was 3) - left to the user, later fixed by task AA. Follow-up 2026-12-19: scripts/make_concrete_mottle.py composites a large-scale mottle onto Poly Haven's concrete_wall_008 so walls read as weathered concrete at distance (rerunnable asset script).
### 23. Task Z - No empty buildings; staged tests
- File: docs/tasks/Z-rooms-and-staged-tests.md
- Completed: Z1-Z6 (2026-12-13); Z6 partly as functional-suite scenes (tests/functional)
- Open: Z7 (a robot rests its full six hours however long the way home was - behaviour)
- Save versions: none
- Sources: sim/src/architect/LabInteriorWork.cpp, sim/src/CityBuildings.cpp, sim/src/CityWorkplaceTypes.hpp, sim/src/City.cpp, sim/include/mechapunk/sim/{Land.hpp,World.hpp}, sim/src/{Gangs.cpp,BehaviourPatrols.cpp}; also sim/src/architect/PlanRooms.cpp, app/FloorRooms.cpp, sim/src/Transit.cpp (fixes recorded in the file's "Done so far", not step lines)
- Tests: tests/{HousingTests.cpp,Staged.hpp,Staged.cpp,StagedTests.cpp,StagedCrimeTests.cpp,GangCrimeTests.cpp,GangOfficerTests.cpp,WorldTests.cpp,BodyTests.cpp,ZoningTests.cpp,ConstructionTests.cpp,BuildingPlanTests.cpp,BuildingKitTests.cpp}, tests/functional (suite dir)
- Modules: architect, city-buildings, generation, staged-tests (new)
- REQ-173 | A tower of homes always gets homes: if the core fits nowhere in shared tiles it is placed above the podium; never falls back to offices.
- REQ-174 | HomesOfFloor's frame cap is gone (rooms draw in their own plan unit, FloorRooms UnitRectOf); empty habitats went from ~47 to 0 in four test cities.
- REQ-175 | A tower whose two-lift core fit nowhere now takes a one-lift core.
- REQ-176 | Malls open every shop/kiosk unit as a store (PlaceMallStores); a mall's jobs are its venues' staff, not guest capacity (2000-robot city: 122 venues instead of 89).
- REQ-177 | Staged tests build a tiny 3x3 world by hand (tests/Staged.hpp) and run rules at 100% settings on seeds 1-10, seed-independent.
- REQ-178 | Staged crime scenes: rival members in one room fight, friendly ones do not, an officer on patrol arrests a robber.
- REQ-179 | Population tests run several seeds and check totals, so one unlucky town cannot fail them and one lucky town cannot hide a broken rule.
- REQ-180 | PlanTrip rounds the walk up once with the doors' seconds in (nav.indoorSeconds): a commute whose walk ended late in a minute no longer arrives a minute late.
- REQ-181 | Room index is rebuilt within a demolition pass and validation refuses an indoor step naming another building (two demolitions one night, seed 9).
- REQ-182 | Functional suite (tests/functional, ctest -L functional) holds generation/growth claims on seeds 1-20, each needing 20 of 20.
- Notes: Z7 open: LatestHomeTick sets home time from MaxCommuteLead, an estimate; real longer trips arrive late. Functional gaps measured 2026-12-13: every class of home 13/20 (no penthouse on seeds 6,7,9,13,14,18,19), three metro lines in 15 days 2/20, homes match plans 20/20, beds 20/20, grid 19/20. Construction module at 24965 of 25000 - split before adding. Day-40 long-run numbers recorded in the file. Work done "by Claude, not qwen".
### 24. Task Y - Businesses, venue part (adjusted)
- File: docs/tasks/Y-businesses-adjusted.md
- Completed: all (Steps 1-5; the file dates them 2026-12-15)
- Open: none
- Save versions: v83 (Step 1: oldest v83, game version 0.83.0; fixture v83-city.json replaces v82's)
- Sources: sim/include/mechapunk/sim/Economy.hpp, sim/src/Economy.cpp, sim/src/Settlement.cpp, sim/include/mechapunk/sim/Save.hpp, sim/src/VenueFirms.cpp, sim/src/Founding.cpp
- Tests: tests/EconomyTests.cpp (Economy.ProfitAverageFollowsTheBooks), tests/VenueFirmsTests.cpp (reworked: founder-per-venue start, founder expansion, wound-up husk), tests/SaveFixtureTests.cpp, tests/fixtures/saves/v83-city.json
- Modules: settlement, saves, venue-firms, founding (Economy helpers); the guide's Y row also lists business-names (new), businesses (new), units, corporations, careers, inspector, statistics, chronicle - those are the planned rest, not built here
- REQ-183 | save format v83: Organization gains founder, foundedAt, closedAt, profitAverage, lossNights (after payPercent, before today/yesterday). | sim/include/mechapunk/sim/Save.hpp, sim/include/mechapunk/sim/Economy.hpp
- REQ-184 | Nightly profit: revenue minus wages, supplies, upkeep, rent, taxes, after city hall/tax, before the dividend step; profitAverage = (avg*6+profit)/7; lossNights counts losing nights; saved, never read. | sim/src/Settlement.cpp
- REQ-185 | Every newly opened venue room goes to a founder robot; fallback: the debt-free venue firm with most spare credits, else the unit stays empty; no 60/40 foundingPercent split. | sim/src/VenueFirms.cpp, sim/src/Founding.cpp
- REQ-186 | A founder owning an open venue firm adds the new room to it; a new firm (junior, jobLevel 0) is founded only when the founder owns none; RunsOwnVenue exclusion dropped. | sim/src/VenueFirms.cpp
- REQ-187 | One founder per venue room at the start: every affordable room of a new city gets a random robot founder; unaffordable rooms fall back to chains, else stay empty. | sim/src/Founding.cpp
- REQ-188 | Wind-up keeps the husk: a wound-up firm stays in economy.organizations with closedAt set, owners cleared and credits paid out; it is never erased. | sim/src/VenueFirms.cpp
- REQ-189 | IsOpen (closedAt == 0) and IsBusiness (Corporation of Venues/Industry) helpers; every organization-choice loop in the venue-firm code skips closed organizations. | sim/src/Economy.cpp, sim/src/VenueFirms.cpp
- Notes: Decisions 1-9 with the user (2026-12-12 and 2026-12-15). This file wins over Y-businesses.md where they differ; adjusted decision 3 replaces the "up to three chains per kind" spread; the adjustments and deferrals (decline rule, BusinessSettings, foundingPercent, owner-manager rules) are recorded at the end of Y-businesses.md. profitAverage/lossNights are groundwork for a future business-analysis function.
### 25. Task AA - The metro planner grows the metro
- File: docs/tasks/AA-metro-planner.md
- Completed: all (AA1-AA5), 2026-12-15
- Open: none
- Save versions: none (v83 unchanged; planner saves nothing)
- Sources: sim/src/TransitGrowth.cpp, sim/src/NetworkPlan.cpp, sim/include/mechapunk/sim/NetworkPlan.hpp, sim/src/TrackExtension.cpp
- Tests: tests/TransitGrowthTests.cpp, tests/TrackExtensionTests.cpp, tests/functional/MetroGrowthClaims.cpp
- Modules: transit-growth, network-plan, tests
- REQ-190 | ArrivesFrom reads the arriving segment's span (both endpoints projected on the street axis), not its midpoint: segments spanning several street edges still register the arrival direction.
- REQ-191 | The extension walk steps to the nearest node on the axis however far on it stands (street edges run 90-230 m), keeping per-node checks; lines extend on uneven blocks.
- REQ-192 | New lines leave the lattice: every row and column is an axis; PlaceStops sets a stop at every node stationSpacingMeters or more from the one before.
- REQ-193 | Crossings are stations of both lines or the step does not cross: unserved ones drop pieces and stop extensions; every crossing is a transfer, trips change at most once.
- REQ-194 | Functional claim MetroGrowth.APlannedCityGrowsAGridOfLines passes on all 20 seeds (three lines in 15 days; grid invariant).
- REQ-195 | The play save's stalled planner proposes steps again: 3 stations/2 lines grew to 11 stations/3 lines over 4 nights, 40 to 89 track segments.
- Notes: user to check the metro in the game. The crossing gate is conservative by design: mid-line stations are not opened (a follow-up feature task if the user wants denser lines). Diagnosis evidence in a throwaway tool under %TEMP%\opencode\metro-diag\ (save never touched).
### 26. Task AB - A loading screen
- File: docs/tasks/AB-loading-screen.md
- Completed: all (AB1-AB2), 2026-12-15 per the file and commits (the brief's guide row says 2026-12-19)
- Open: none
- Save versions: none (v83 unchanged)
- Sources: app/LoadingScreen.hpp, app/LoadingScreen.cpp, app/Startup.hpp, app/Startup.cpp, app/main.cpp
- Tests: none (window code; the build is the check)
- Modules: loading-screen (new), startup, ui
- REQ-196 | Launching the game shows a black full-viewport window with a centred status line while the world loads: reading the save, rebuilding the city, generating a new one.
- REQ-197 | The last frame "Preparing the game ..." stays until the first game frame; the loading overlay is destroyed before the Game's own ImGui overlay (one context per thread).
- REQ-198 | RunGame starts the game on the loading screen: LoadWorldOnScreen wraps LoadOrCreateWorld, which reports each slow step through a status sink.
- Notes: user to check in the game; build and ctest (487) pass. Stale guide row: the file status and commits (b94e7e4, dd5fa80) say 2026-12-15; the brief's guide row says 2026-12-19.
### 27. Task AC - The loading screen turns
- File: docs/tasks/AC-loading-turns.md
- Completed: all (AC1-AC2), 2026-12-15 per the file and commits (the brief's guide row says 2026-12-19)
- Open: none
- Save versions: none (v83 unchanged)
- Sources: app/LoadingScreen.hpp, app/LoadingScreen.cpp, app/Startup.hpp, app/Startup.cpp
- Tests: none (window code)
- Modules: loading-screen, startup, ui
- REQ-199 | The loading screen shows a spinner under the status: a faint ring with a bright arc, drawn with the ImGui draw list (no raw GL), turning steadily from ImGui's clock.
- REQ-200 | The world load (read save, rebuild, generate) runs on a std::jthread while the main thread keeps the screen alive and responsive.
- REQ-201 | The worker reports steps through a mutex-guarded slot; the main thread shows the latest status, joins, rethrows failures; the slot is declared before the thread, joined before destruction.
- Notes: user to check in the game; ctest (487) pass. Renderer and city view stay on the main thread (GL-bound); backgrounding keeps the window moving, it does not shorten the wall-clock start. Same stale guide row as AB (guide 2026-12-19 vs file/commits 2026-12-15).
### 28. Task AD - Screen-space reflections
- File: docs/tasks/AD-screen-space-reflections.md
- Completed: all (AD0-AD3), 2026-12-19
- Open: none
- Save versions: none (v83 unchanged)
- Sources: app/GameRenderer.hpp, app/GameRenderer.cpp, app/GamePanels.cpp, app/main.cpp
- Tests: none (window and shader code; the build is the check)
- Modules: rendering
- REQ-202 | Screen-space reflections run in the city renderer on the fresh NEE master: deferred march at city scale (80 m, 128 steps), analytic sky fallback, roughness gate (full 0.45, none 0.75).
- REQ-203 | While it rains, streets, walls and grounds mirror the city; wet surfaces reflect more than dry ones.
- REQ-204 | Glass (Gloss 0.22) and metal (1.0/0.3) reflect always, passing the gate with no material work.
- REQ-205 | Rain splits a darkening soak from a water film that drops roughness toward 0.2: drizzle stays matte, a usual rain reflects at half weight, a heavy spell fully.
- REQ-206 | City panel "Force rain" aid: checkbox with slider (10-100, heavy at 80) overriding the weather's rain, to check the wet look without waiting.
- Notes: AD0 bumps external/NEE to origin/master 7967ec5 (PRs #90 async loading, #91 SSR, #92 shadow crossfade). Shader changes live in assets/shaders/Plain.fsh and Textured.fsh (outside sim/ and app/). Later: adopt NEE's AsyncAssetLoader (became task AH), optional ripple normals, march knobs are guesses to tune. User to check with the Force rain aid.
### 29. Task AE - Noir weather
- File: docs/tasks/AE-noir-weather.md
- Completed: all (AE1), 2026-12-19
- Open: none
- Save versions: none (weather's saved fields - rain, changesAt, spells - keep their format; old saves carry on under the new rules)
- Sources: sim/src/Weather.cpp, sim/include/mechapunk/sim/Weather.hpp
- Tests: tests/WeatherTests.cpp (bounds follow the new rules)
- Modules: basics
- REQ-207 | Dry spells last 4-24 hours (was 8-48) and rain spells 1-10 (was 1-8): rain about a quarter of the time instead of a seventh.
- REQ-208 | kMinRain is 25 (was 10): every spell brings real rain or heavier; drizzle is only reachable through the City panel's Force-rain aid.
- REQ-209 | The heaviness square stays, so light rain is still more common than heavy (about two thirds to one third).
- Notes: user to check in the game. Later knobs if the city feels too wet: dry spell bounds and kMinRain in sim/src/Weather.cpp.
### 30. Task AF - Glass roofs over the metro stops
- File: docs/tasks/AF-metro-glass-roofs.md
- Completed: all (AF1), 2026-12-19
- Open: none
- Save versions: none (roof is drawn; the platform's saved state does not change)
- Sources: app/CityStationRoofs.cpp (new), app/CityView.hpp, app/CityView.cpp, app/CityMetro.cpp
- Tests: none
- Modules: station-roofs (new)
- REQ-210 | Each metro stop's canopy carries a semi-transparent glass panel over its whole width and length (box y 3.55-3.60, trains' window-glass tint, opacity 0.3), keeping riders dry.
- REQ-211 | The panel is see-through from above: riders under the roof still show.
- REQ-212 | The panel is drawn every frame from PlatformFrameOf as a transparent mesh (no static transparent batch), stays upright to the axes, follows the platform when a line grows a station.
- Notes: user to check in the game. The open-frame comment in CityMetro.cpp is updated. Came after AE's rainier weather and before AG's ads (the stands' ads were the plan's second half).
### 31. Task AG - Sign ads
- File: docs/tasks/AG-sign-ads.md
- Completed: all (AG1-AG4), 2026-12-19
- Open: none
- Save versions: none (a KitPiece is built for the view and the lab from the building's saved params, never saved itself)
- Sources: app/SignAds.hpp, app/SignAds.cpp, app/BuildingKitInternal.hpp, app/BuildingFeatures.cpp, app/BuildingKit.hpp, app/KitLook.hpp, app/KitLook.cpp, app/GameRenderer.hpp, app/GameRenderer.cpp, app/CityMassing.cpp, app/CityInteriors.cpp, app/BuildingLab.cpp, sim/include/mechapunk/sim/architect/KitPlan.hpp
- Tests: tests/BuildingKitTests.cpp (no chance leaves the roof clear; all of it puts one billboard up)
- Modules: sign-ads (new), building-kit, building-features, view-massing, view-interiors, building-lab, rendering
- REQ-213 | Every PieceKind::Sign piece - rooftop billboards, beacon-beam panels, blade signs, storefront and factory bands - wears a poster of the Ozon671 universe instead of a plain glow.
- REQ-214 | Sixteen posters: four Ozon671 artworks (Brepsi standard and merch, Колхоз vodka, Тихий Дэн audiobook) in four shapes - blade 512x1024, panel 640x800, board 1000x400, band 2048x256.
- REQ-215 | The poster pick is deterministic from the piece's face and the Hash of the building's seed and the sign's number: the same building wears the same ads every session.
- REQ-216 | The hospital's lit cross stays neon (its ad is cleared - the cross is the hospital's own sign).
- REQ-217 | Posters are lit materials: emissive glows at night (SetGlow scales it), metallic 0, roughness 0.4, outdoors so rain wets them; a file that did not load leaves the sign's glow.
- REQ-218 | Billboards stand on some roofs only: KitParams::billboardChance (default 0.1) rolls the building's seed, ~10% of roofs carry one; dishes and antennas stay on every roof; the lab gets a slider.
- Notes: artwork files live in assets/textures/ads/, generated by scripts/make_ad_textures.py as placeholder code-drawn art (real artwork to replace in the same layout). The street-level stands of design A were dropped; their mesh and textures are gone. User to check in the game.
### 32. Task AH - Async asset loading at boot
- File: docs/tasks/AH-async-loading.md
- Completed: all (AH1-AH6), 2026-12-19 (commits 5912c0d..e9dd1dc)
- Open: none
- Save versions: none (v83 unchanged; no simulation code changes, seeds and generation untouched)
- Sources: app/BootAssets.hpp, app/BootAssets.cpp (new), app/GameRenderer.hpp, app/GameRenderer.cpp, app/Startup.hpp, app/Startup.cpp, app/main.cpp, app/Game.hpp, app/GameWindow.cpp, app/CityView.hpp, app/CityMassing.cpp, app/CityStatic.cpp, app/CityTrains.cpp, app/CityInteriors.cpp, app/ModelSet.hpp
- Tests: none new (window code; FigureTests covers the ModelSet change, per AH4)
- Modules: boot-assets (new), rendering, startup, ui
- REQ-219 | Boot assets load through NEE's AsyncAssetLoader: ~49 textures decode and models import on the loader's workers (at most 4) beside the world worker, overlapping instead of following each other.
- REQ-220 | Required assets - the 7 surface textures, flat normal and 3 primitive models - end the boot on failure, rethrown so main logs it and exits.
- REQ-221 | Optional assets (patterns, posters, interiors atlas, kit/part/infra/train meshes) warn per file and degrade; a missing pattern map leaves just that pattern plain.
- REQ-222 | The renderer consumes prepared data (Texture2D(DecodedImage), Mesh(material, ModelData)); without a prepared pointer every load stays exactly as today (the lab).
- REQ-223 | The city's meshes - ornaments with accent/soft variants, robot parts, metro infrastructure, train pieces - consume prepared ModelData, falling back to synchronous import per piece.
- REQ-224 | The renderer's GL work runs as labelled GlSteps (shaders/pipelines, texture uploads/materials, primitive meshes), one per frame under the loading screen; the Game takes the finished renderer.
- REQ-225 | The loading screen shows the world worker's step, then the loader's done-over-total progress, then each GL step's label, then "Preparing the game ..." until the first frame.
- Notes: user to check the boot in the game; build and ctest (490) pass. Out of scope by design: moving CityView's massing off the main thread (it builds GL meshes), async UI fonts, Cancel/re-pick (no menu). mechapunk-buildings compiles the renderer and lab without a boot; synchronous paths kept. This task is the "Later" item AD named for AsyncAssetLoader adoption.
### 33. Task AI - Workplace redevelopment on the wage payback
- File: docs/tasks/AI-workplace-redevelopment.md
- Completed: all (AI1-AI5; 2026-12-19)
- Open: none
- Save versions: none (v83 unchanged; decision 11: Redevelopment is transient, no saved state moves)
- Sources: sim/src/Construction.cpp, sim/src/ConstructionSites.cpp (new), sim/src/ConstructionRedevelopment.cpp, sim/src/ConstructionDemolition.cpp, sim/src/ConstructionWorkplaceRedevelopment.cpp (new), sim/include/mechapunk/sim/World.hpp, sim/include/mechapunk/sim/Construction.hpp
- Tests: tests/ConstructionWorkplaceRedevelopmentTests.cpp (new), tests/StagedCityTests.cpp (the staged demolition scene), tests/ConstructionRedevelopmentTests.cpp (the pattern/check)
- Modules: construction-sites (new), construction-workplace-redevelopment (new), construction-demolition, construction
- REQ-226 | Jobs short: the oldest workplace with a wage payback - new bill over old x paybackNights, against cost - becomes a higher Work Yard; one a night, oldest first. | sim/src/ConstructionWorkplaceRedevelopment.cpp
- REQ-227 | The demolition closes the building's workspace rooms with the venue guards; CloseUnit lays the staff off (LostJob memory, workplace cleared, commute cancelled) and holdsNobody lets the floors come down. | sim/src/ConstructionDemolition.cpp
- REQ-228 | Redevelopment carries the erased building's kind; StartRedevelopmentSites builds it - "Work Yard" with kSiteShift, StyleOf and LotFor of the workplace kind - on the old node, on no plot. | sim/include/mechapunk/sim/Construction.hpp, sim/src/ConstructionSites.cpp
- REQ-229 | Sites start in their own file: ConstructionSites.cpp holds NodesInOrder, StartSite and StartRedevelopmentSites (a pure move; V3's split pulled forward with task X's names). | sim/src/ConstructionSites.cpp
- REQ-230 | Candidates: one-organization workplaces with workspace rooms (malls fall out; cinemas/theaters are Venues; hospitals, warehouses, factories, precincts qualify); dense gate and centrality floor draw mirror the habitat rule, same stream everywhere. | sim/src/ConstructionWorkplaceRedevelopment.cpp
- REQ-231 | The rule's draws move the midnight random stream once jobs are short for streakNights (7); the 6-night quick run never reaches the streak, money still adds up. | sim/src/Construction.cpp
- Notes: The brief's guide line says "(planned 2026-12-19)", but the file's own text - which wins per the hard rules - says AI1-AI5 done 2026-12-19 with every step ticked; the guide's task-list row (IMPLEMENTATION_GUIDE.md:404) is stale. The functional suite passed unchanged, no seed moved. Decision 10 pulled V3 forward; V3's remaining scope (venue sites calling StartSite with a style override) stays in V, whose re-plan finds V3 done.
### 34. Task AJ - Delivery: the game updates itself
- File: docs/tasks/AJ-delivery-and-updates.md
- Completed: AJ1-AJ7 (all steps ticked; no per-step dates in the file); decisions 1-20 landed 2026-12-20/21 - ba3b685 (updater kit its own code, tools/updater/, verified end to end on a scratch install), b7ba01d (static updater link, decision 19), eac49d0 (per-install update state, decision 20), all 2026-12-21; also 5218ac9 (decision 17), aedf8ac/a578ca8 (decision 18), f709021 (decision 15 follow-up)
- Open: the first real release (the user's call; AJ4/AJ5's end-to-end check rides on it); decision 13's out-of-scope list (delta patching, code signing, Linux/macOS bundles, beta channels, winget, auto-relaunch, save slots, F12 screenshots); single-instance (decision 20: two games from one install still race)
- Save versions: none (decision 6: save stays v83, kGameVersion stays 0.83.0; only the files move)
- Sources: app/UserData.hpp, app/Startup.hpp, app/Startup.cpp, app/GameWindow.cpp, app/BuildingLab.cpp, app/main.cpp, app/GamePanels.cpp, app/MainMenu.hpp, app/MainMenu.cpp, app/Updater.hpp, app/Updater.cpp, app/UpdateFiles.hpp, app/Platform.hpp, tools/updater/main.cpp, tools/updater/UpdateApply.hpp, tools/updater/Process.hpp, sim/include/mechapunk/sim/Save.hpp, sim/src/Save.cpp
- Tests: tests/UpdateVersionTests.cpp, tests/UpdateFilesTests.cpp, tests/UpdateApplyTests.cpp, tests/MenuTests.cpp, tests/SaveTests.cpp (all layout_tests)
- Modules: menu (new), updater (new), startup, ui, assets (splash), scripts, tools/updater (new kit)
- REQ-232 | The save and the UI settings move to %LOCALAPPDATA%\Mechapunk (app/UserData.hpp); --save keeps overriding; a one-time pickup moves the working-directory mechapunk-save.json there when continuing. | app/UserData.hpp, app/Startup.cpp
- REQ-233 | The game knows its release version: MECHAPUNK_VERSION compiled in, shown in the menu corner and the City window. | app/GamePanels.cpp, app/MainMenu.cpp
- REQ-234 | A main menu before any world: splash cropped to fill, Continue, New Game (confirms; overwrites at the next save), Quit; any argument skips it, keeping scripts and shots working. | app/MainMenu.hpp, app/MainMenu.cpp, app/main.cpp
- REQ-235 | An update check from the menu on a worker, once per start: releases/latest parsed with glaze (unknown keys allowed), compared component-wise with the compiled-in version; failures are silent and logged. | app/Updater.hpp, app/Updater.cpp
- REQ-236 | The update downloads in-process (libcurl, Schannel on Windows), verifies with the tree's own SHA256 and stages under a per-install update folder (miniz extraction, marker). | app/Updater.cpp, app/UpdateFiles.hpp
- REQ-237 | A tiny updater exe mirrors the staging over the install folder at clean exit - waits for the spawning pid, retries five times, clears the marker; a crash spawns nothing. | tools/updater/main.cpp, tools/updater/UpdateApply.hpp
- REQ-238 | The updater links statically (decision 19) and replaces itself after the mirror (ReplaceOwnUpdater); any failure renames the old back. | tools/updater/UpdateApply.hpp
- REQ-239 | Every install checks and stages by itself (update/<key> from the install path's SHA256); zips, staging and the shared layout's leftovers are cleaned up so the data directory stops growing. | app/UpdateFiles.hpp
- REQ-240 | The menu warns before Continue on a save whose version stands outside the window (ReadSaveStanding + sim::ParseSaveVersion): start the new city or stay. | app/MainMenu.cpp, app/Startup.cpp, sim/src/Save.cpp
- REQ-241 | The publish ritual: scripts/release.ps1 reconfigures with the version, builds the bundle, hashes the zip and gh release create's the tag (with -Confirm for unattended runs). | scripts/release.ps1
- Notes: Decisions 14-20 (all user-driven, 2026-12-20/21) reworked the landed shape: conan libraries (miniz, libcurl 8.24.0 via a conanfile.py) replace the Windows built-ins; the download is in-process; the updater self-replaces and its kit is self-contained; the apply retries; the updater links statically; per-install update state. The game's log rotates under the user's data directory. The first static hop from a dynamic install is manual; from v0.1.4 every bundle carries the static updater.
## Appendix: task files with no completed work (no REQ numbers)

- F-windows.md (deleted in e400599) - dropped 2026-12-07 before any work; was
  waiting for R's exteriors ("After R"). Planned modules: view-massing,
  floor-shell, view-interiors.
- G-unions.md (deleted in e400599) - outline only, dropped before any work.
  Planned modules: money, careers.
- H-engine.md (deleted in e400599) - NEE engine ideas (instance handles, input
  mapping, node hierarchy, more lights, rotating autosaves); pull requests
  only; dropped before any work.
- M-skins.md (deleted in e400599; created by the d1641fa split from
  L-bodies-and-skins.md) - design fixed 2026-11-27 (16-colour matte palette,
  fixed uniforms, derived organization colours, dress codes); 0 of 7 steps
  done; nothing about coverage is saved. Dropped before any work.
- Q-production.md (deleted in e400599) - draft outline, never dispatched;
  phase 2 was to follow P's phase 1. Decision 2026-11-29.
- L-bodies-and-skins.md (deleted in d1641fa) - superseded by the split into
  L-body-parts.md (done, position 7) and M-skins.md (dropped); never carried
  work of its own.
- P-items.md (current stub, re-added c5614e4 2026-12-07) - paused, no steps to
  dispatch; the P0-P2c completion belongs to position 13. User decision
  2026-12-07: keep the items, do not
  finish old P3-P13; items belong to a later, larger plan (production and
  distribution); re-plan after S (at least S7), re-reading the old plan from
  git history.
- V-venue-construction.md - planned 2026-12-12, not started (V1-V5 open).
  Re-plan after X and Y: lots and owners change. Note: decision 10 pulled V3's
  file split forward (AI position 33 did ConstructionSites.cpp); V's re-plan
  finds that split done.
- W-asset-viewer.md - planned 2026-12-12, not started (W1-W4 open).
- Y-businesses.md - the venue part was built as Y-businesses-adjusted.md
  (position 24); the rest (Y1-Y10: business names, Businesses.cpp, industry
  founders, loss-driven closings, owner-manager job keeping, inspector/
  statistics/chronicle pages, balance run) is planned, not started. Takeovers
  are a later task.

## Batch plan for the coder (Gate 3 backfill)

Ground rules, per commit:

1. ONE commit per task file, in ledger order (positions 1-34). Tasks with no
   REQs (J, position 8) get no code commit - their ledger entry is the record
   (decision 4).
2. Changes are COMMENTS ONLY: `// REQ-XXX` at the rule's anchor in C++ code
   and in tests (Gate 3: implementing code AND tests carry the tag; decision
   2); `#` for scripts where the task's Sources name one. One comment may
   carry several REQ ids.
3. Proof per commit: `cmake --build build/build/Release`;
   `ctest --test-dir build/build/Release -j 8 -LE functional`;
   `python scripts/context_budget.py` (comments add bytes - the construction
   module was at 24965 of 25000 during task Z; if a tag pushes a module over
   budget, shorten the comment, never split a file in a backfill commit).
4. Commit message: `Tag task <ID> work with REQ-<range> (retro traceability)`;
   body: files tagged, successions noted (rule 5), proof results. Commit to
   master and push (repo policy; decision 1).
5. A named file that no longer exists (moved/renamed/split): tag the successor
   and record the succession in the commit body. A rule that no longer exists
   (e.g. I's removed styles): note it in the commit body; do not invent an
   anchor.
6. Stage explicitly by path. The working tree carries unrelated changes that
   must NEVER be staged: modified docs/tasks/S6-inside-view.md, untracked
   .specify/ scaffold remnants, .opencode/, tools/comfy/,
   scripts/__pycache__/.
7. If a REQ's anchor is ambiguous, stop and ask - do not guess.

Phases (review groups; commits run in ledger order inside each phase):

- Phase 0 - the ledger itself: copy the assembled draft to
  `.specify/memory/retro-trace-index.md`; commit `Add the retro trace index
  (REQ ledger, Gate 3)`; push. (1 commit)
- Phase 1 - the early sim (positions 1-10, skipping J): A, B, C, D, I, K, L,
  N, O. (9 commits)
- Phase 2 - the rebuild wave (positions 11-16): E, R, P, S umbrella, S3, S4.
  (6 commits)
- Phase 3 - the S tail, trains, lifts, streets (positions 17-23): S6, S7, S8,
  T, U, X, Z. (7 commits)
- Phase 4 - businesses, planner, boot, delivery (positions 24-34): YA, AA,
  AB, AC, AD, AE, AF, AG, AH, AI, AJ. (11 commits)
- Phase 5 - the guide fix (decision 3): ONE docs commit correcting the stale
  rows of docs/IMPLEMENTATION_GUIDE.md's task table - AI's row ("planned
  2026-12-19" -> done, AI1-AI5 done 2026-12-19), AB/AC's rows (dates
  2026-12-19 -> 2026-12-15), O's row (save range v57-v63 -> v59-v63, v57/v58
  having been taken by non-task commits 40b7405 and 6b06bda); verify each row
  against the task file (the ledger's Notes) before editing. Commit
  `Fix stale task-table rows in the implementation guide`; push. (1 commit)

Total: 1 + 9 + 6 + 7 + 11 + 1 = 35 commits. Phases follow ledger order so
lineage flows naturally (I's tags before R's rework notes, P's stock before
the planned items work, S4 before S6's plate deletion note). The guide fix
comes last because the backfill commits must stay comment-only.

## Risks

- Anchor drift: four weeks of refactoring (Behaviour.cpp split into
  Outings.cpp, plates moved to app/Plates.* then deleted from the sim, the
  floor-plan pipeline deleted at S6f) mean some Sources names no longer exist.
  The ledger records names as-of-task; mitigated by ground rule 5 and an
  `rg -n` check before every tag.
- Budget script: comment-only changes still add bytes; modules near budget
  (construction) can fail the check. Mitigated by ground rule 3.
- Dirty working tree: the S6 file's uncommitted edits and the untracked
  scaffold must never be staged. Mitigated by ground rule 6.
- Prose drift: the ledger's one-liners condense the task files; the task file
  (in git history for deleted ones) is the full wording. When in doubt, read
  the file before tagging.
- AJ is in progress (first release pending): its anchors must be re-checked
  against the committed state when phase 4 reaches it.
- Phase 5 edits docs/IMPLEMENTATION_GUIDE.md, which other task files quote:
  keep the fix minimal (the stale rows only) and verify each against the task
  file before editing.

## Decisions (user, 2026-12-21)

1. Branch: straight to master (repo policy; precedent: constitution commits
   ea23058, 9d034ef).
2. Tests tagging: yes - Gate 3 tags implementing code AND tests; the backfill
   tags each task's Tests files as well as its Sources files.
3. Stale guide rows: fix them - phase 5, one docs commit after the backfill.
4. J (zero REQs): skip its commit entirely; the ledger entry is the record of
   the pure move.