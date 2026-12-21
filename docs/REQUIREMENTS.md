# Mechapunk requirements registry

The living registry and the SOLE source of requirements (constitution
v1.1.0, Gate 3: End-to-End Traceability), as of 2026-12-21 - save version 83,
game version 0.83.0, 540 tests passing. REQ-001..REQ-241 are the rules of the
finished work (done, tagged in the implementing code and tests); REQ-242..
REQ-263 are the open or paused steps, one REQ per unfinished step, each
carrying its work instructions. The numbers are FINAL - never renumber, never
reuse. This registry replaces the two retired sources, both deleted 2026-12-21
and recoverable from git history: the retro-trace index
(`.specify/memory/retro-trace-index.md`) and the task files in `docs/tasks/`.
Save-format rules stay with their task's domain - constitution principle III
governs the save format itself.

## How to read this registry

For a small context: NEVER read the whole file (~190 KB). Read the header maps
below, then ONE domain section, or grep a single entry:

```
rg -n "REQ-253" docs/REQUIREMENTS.md
```

Code and tests carry bare tags (`// REQ-XXX` in C++, `# REQ-XXX` in scripts);
`rg "REQ-237" sim app tests` finds a rule's sites, and this registry gives its
text, provenance and notes. Steps are ticked by marking their registry entry
done, in the commit that finishes the step (constitution Gate 4).

The eight domains below split the project by subject. Each domain section holds
its task blocks in the retired ledger's chronology (task position order), each
finished task's provenance verbatim from the ledger, then its REQ entries. The
ledger's process sections (how to read it, the chronology rule, coverage, the
batch plan, risks, decisions) are pure backfill process: they live in git
history, not here - what was kept is in "Lineage & anomalies" below.

## Domains

| Domain | One-line scope |
| --- | --- |
| City & Generation | What the generator lays out: streets, land, lots, building shapes/styles/massing, the building kit in game, floor plans and interior layout, venue styles, city atmosphere (weather). |
| Construction & Growth | Construction projects and sites, site supplies, demolition, redevelopment, a city that grows (newcomers, demand-driven building), construction tooling. |
| Metro & Transit | Guideway and track laying, timetables, trains, the metro authority and growth planner, stations and platform roofs, transit demand. |
| Economy & Society | Money and the closed economy, settlement, businesses and founders, careers and jobs, property and housing classes, City Hall, banks, organizations, gangs, crime, the chronicle, statistics, venue business life-cycles. |
| Robots & Life | Robot behaviour and needs, body parts and injuries, walks, routes, boarding, elevators, social life, outings, items and belongings. |
| View & Interface | The view (massing, interiors, robots, tracks, metro, routes), rendering (SSR, assets, sign ads), the inspector and its pages/lists/links, the building lab and its panels. |
| Testing & Tooling | Staged test worlds, population and functional test methodology, the sanitized test build, the context budget, repo scripts and tools. |
| Shell & Delivery | The game's shell: startup, loading screen, main menu, updater and releases, save and UI settings paths (%LOCALAPPDATA%), the game window and its keys. |

## Task -> domain map

The 34 ledger positions (finished work, in ledger chronology) and the open
tasks. "Position" is the retired ledger's order; open tasks have no position.

| Position | Task | Title | REQ range | Domain(s) | Status |
| --- | --- | --- | --- | --- | --- |
| 01 | A | Organizations in the inspector | REQ-001..REQ-006 | View & Interface | done |
| 02 | B | Gangs | REQ-007..REQ-018 | Economy & Society | done |
| 03 | C | Chronicle | REQ-019..REQ-025 | Economy & Society | done |
| 04 | D | Construction | REQ-026..REQ-035 | Construction & Growth | done |
| 05 | I | Architecture: more building types | REQ-036..REQ-043 | City & Generation | done |
| 06 | K | A city that grows from one dormitory | REQ-044..REQ-055 | Construction & Growth (primary); split: REQ-046, REQ-047, REQ-052, REQ-053, REQ-054 -> Economy & Society, REQ-051 -> Metro & Transit | done |
| 07 | L | Body parts | REQ-056..REQ-067 | Robots & Life | done |
| 08 | J | Performance (J0 only; zero REQs) | - | - (see "Tasks with no REQs") | done (J0) |
| 09 | N | Tracks | REQ-068..REQ-078 | Metro & Transit | done |
| 10 | O | Routes | REQ-079..REQ-088 | Robots & Life | done |
| 11 | E | Level of detail (E2 done) | REQ-089..REQ-091 | Robots & Life (judgment; see splits below) | done |
| 12 | R | Buildings from one generator | REQ-092..REQ-101 | City & Generation | done |
| 13 | P | Items phase 1, OLD file (P0-P2c) | REQ-102..REQ-108 | Robots & Life | done |
| 14 | S | umbrella: the kit in game (S0-S2) | REQ-109..REQ-118 | City & Generation | done |
| 15 | S3 | the architect moves into the sim | REQ-119..REQ-120 | City & Generation | done |
| 16 | S4 | lots and rooms (steps S4a-S5c) | REQ-121..REQ-132 | City & Generation | done |
| 17 | S6 | The inside view is the cutaway | REQ-133..REQ-139 | View & Interface | done |
| 18 | S7 | Demolition and redevelopment | REQ-140..REQ-146 | Construction & Growth | done |
| 19 | S8 | Venue styles in the game | REQ-147..REQ-154 | City & Generation | done |
| 20 | T | Detailed metro trains | REQ-155..REQ-159 | Metro & Transit | done |
| 21 | U | Sanitizer test build; elevator bookings after a raise | REQ-160..REQ-162 (U2) | Robots & Life; U1 (REQ-242, open) -> Testing & Tooling | done (U2) |
| 22 | X | Streets with buildings along them | REQ-163..REQ-172 | City & Generation | done |
| 23 | Z | No empty buildings; staged tests | REQ-173..REQ-182 | Testing & Tooling; Z7 (REQ-262, open) -> Robots & Life | done (Z1-Z6) |
| 24 | Y | Businesses, venue part (adjusted) | REQ-183..REQ-189 | Economy & Society | done |
| 25 | AA | The metro planner grows the metro | REQ-190..REQ-195 | Metro & Transit | done |
| 26 | AB | A loading screen | REQ-196..REQ-198 | Shell & Delivery | done |
| 27 | AC | The loading screen turns | REQ-199..REQ-201 | Shell & Delivery | done |
| 28 | AD | Screen-space reflections | REQ-202..REQ-206 | View & Interface | done |
| 29 | AE | Noir weather | REQ-207..REQ-209 | City & Generation | done |
| 30 | AF | Glass roofs over the metro stops | REQ-210..REQ-212 | Metro & Transit | done |
| 31 | AG | Sign ads | REQ-213..REQ-218 | View & Interface | done |
| 32 | AH | Async asset loading at boot | REQ-219..REQ-225 | Shell & Delivery | done |
| 33 | AI | Workplace redevelopment on the wage payback | REQ-226..REQ-231 | Construction & Growth | done |
| 34 | AJ | Delivery: the game updates itself | REQ-232..REQ-241 | Shell & Delivery | done |
| - | U1 | A sanitized test build (build, tests) | REQ-242 | Testing & Tooling | open |
| - | Y (rest) | Businesses, the rest (steps Y1-Y10) | REQ-243..REQ-252 | Economy & Society | open |
| - | V | Venues in construction (steps V1-V5) | REQ-253..REQ-257 | Construction & Growth (primary); V1 -> City & Generation, V5 -> View & Interface (judgment; see splits below) | open |
| - | W | The asset viewer (steps W1-W4) | REQ-258..REQ-261 | View & Interface | open |
| - | Z7 | A robot rests its full six hours however long the way home was | REQ-262 | Robots & Life | open |
| - | P | Items (the paused stub) | REQ-263 | Robots & Life | planned - paused |

### Splits, judgment calls and deviations from the proposed map

- **E (position 11)** - proposed "likely City & Generation"; placed in
  **Robots & Life** instead. Reason: REQ-089..REQ-091 govern the sim's tick
  rhythm for robot needs, outing/talk scoring and fight wear - robot behaviour
  and needs, domain 5's scope - not what the generator lays out.
- **K (position 06)** - split as proposed: REQ-046 (newcomers' savings),
  REQ-047 (seed-town founding: city hall, central bank, banks, corporations),
  REQ-052 (bank/corporation founding), REQ-053 (the price index and the
  central bank's policy rate) and REQ-054 (gangs and their chronicle events)
  to **Economy & Society**; REQ-051 (metro stations and the Metro Authority)
  to **Metro & Transit**. One judgment inside the split: REQ-049 (immigration
  rate) stays in **Construction & Growth** - domain 2's scope lists newcomers
  under "a city that grows", and the rule is the growth trigger (a free bed
  and a job), not money. REQ-044, REQ-045, REQ-048, REQ-050 and REQ-055 (save
  format - stays with its task's domain) stay in Construction & Growth.
- **O (position 10)** - no split: every REQ's text is walks, routes, boarding,
  elevators or the route's view; none says trains specifically (REQ-082 and
  REQ-083 are boarding rules). All ten stay in **Robots & Life**.
- **V (open)** - judgment recorded: V1 (REQ-253) sits in **City & Generation**
  (it refactors `MakeVenueBuilding`'s hall loop into `sim/architect/PlanRooms.cpp`
  - floor plans, domain 1's subject); V5 (REQ-257) sits in **View & Interface**
  (inspector/statistics text only, domain 6's scope); V2-V4 stay in
  **Construction & Growth**.
- **AE (position 29)** - no split: the weather rules are the city's atmosphere
  (domain 1's scope), so REQ-207..REQ-209 stay in **City & Generation**; only
  the user's check note (the wet look, checked with AD's aid) sits in View &
  Interface's notes.
- **I (position 05)** - kept whole in City & Generation per the proposed map:
  REQ-042/REQ-043 name styles in the inspector and statistics, but their
  subject is the building style (generation's subject); the proposed map
  records no split and none was made.
- **U (position 21), Z (position 23)** - split exactly as proposed: U2's
  REQ-160..REQ-162 (elevator bookings) to Robots & Life, U1 (REQ-242) to
  Testing & Tooling; REQ-173..REQ-182 (staged tests) to Testing & Tooling, Z7
  (REQ-262) to Robots & Life (behaviour).

## Lineage & anomalies

Kept from the retired ledger because they explain where REQ tags sit in the
current code. The ledger's process sections (How to read, Chronology rule,
Coverage, Batch plan, Risks, Decisions) are dropped: they are backfill process
and live in git history (`.specify/memory/retro-trace-index.md`, deleted
2026-12-21). The task files were deleted in the same migration; every task
block's File line says how to recover it.

### Save-version anomalies (evidence, not tasks)

- v28/v29: raised around 2026-11-28 by two settings-groundwork commits
  (60c7e84, d24a010) outside any task file's steps; K's own range is v30-v41.
- v57/v58: raised 2026-11-30 by non-task commits 40b7405 ("Plan a town's metro
  by the travel time it saves", 56->57) and 6b06bda ("Zone a growing city",
  57->58). The guide's "v57-v63" row for O is therefore wrong at its start;
  the O section's Save versions line (per the file text) is authoritative.

### Successions and lineage (read before tagging)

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
  The stub became REQ-263 in the Robots & Life section.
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

Note (2026-12-21): the guide's stale rows named above (AI, AB/AC, O's save
range) were corrected the same day in 25d5cbf; the disagreements are recorded
here as the ledger found them, and the ledger's Notes remain the record of
what each task file actually said.

## Tasks with no REQs

The retired ledger's appendix tasks - no completed work, no REQ numbers - plus
position 08 (J), the ledger's only zero-REQ position. The appendix's P, V, W
and Y entries are superseded by this registry: P -> REQ-263 (Robots & Life),
V -> REQ-253..REQ-257 (Construction & Growth, with V1 in City & Generation
and V5 in View & Interface), W -> REQ-258..REQ-261 (View & Interface),
Y's rest -> REQ-243..REQ-252 (Economy & Society); see the Task -> domain map.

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
- J - Performance (position 08) - zero REQs; its full ledger block follows.

### Task J: Performance (J0 only; zero REQs) (done)

- File: e400599^:docs/tasks/J-performance.md
- Completed: J0 (2026-11-29, commit 15ece63 "Move Decide out of Behaviour.cpp into Outings.cpp")
- Open: J1, J2, J3, J4, J5a, J5b, J6 (a/b), J7, and the task's "Done when"
- Save versions: none (every step says "Save change: no")
- Sources: sim/src/Behaviour.cpp, sim/src/Outings.cpp (new)
- Tests: none new
- Modules: world (done, created module `outings`); planned steps name ui, walks, city-streets, threads (new), outings, runner
- REQs: none - J0 is a pure file split (World::Decide moved unchanged into a new module `outings`); the seed 7 log and save stayed byte-identical, so no observable behavior changed
- Notes: Dropped after J0; J1-J7 never started. Task rule: every step except J1 must leave the seed 7 log and save byte for byte identical. Baseline (2026-11-27): 10000 robots ~4 s/day, 97% in Decide; snapshots cost ~18% of a busy morning; headless 2-day run 8.4 s. Measurements predate tasks N, O, R and E2: before J2, run the timing command again and write the new baseline. scripts/context_budget.py, sim/CMakeLists.txt and docs/MODULES.md were also named in J0's Open/Do lines; no WorldInternal.hpp helper was needed.

## Domain: City & Generation

What the generator lays out: streets, land, lots, building shapes/styles/massing, the building kit in game, floor plans and interior layout, venue styles, city atmosphere (weather).

### Task I: Architecture: more building types (done)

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

### Task R: Buildings from one generator (done)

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

### Task S: umbrella: the kit in game (S0-S2) (done)

- File: git history: `docs/tasks/S-kit-in-game.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/S-kit-in-game.md`).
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

### Task S3: the architect moves into the sim (done)

- File: git history: `docs/tasks/S3-architect-in-sim.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/S3-architect-in-sim.md`).
- Completed: all (S3a done 2026-12-07; S3b done 2026-12-08)
- Open: none
- Save versions: none
- Sources: sim/include/mechapunk/sim/architect/{KitPlan.hpp, KitFloorplate.hpp, LabPlan.hpp, LabTowerHomes.hpp, LabMall.hpp, LabWorkGrid.hpp} (moved from app/), sim/src/architect/{BuildingStyles.cpp, LabInteriorPlan.cpp, LabInteriorWork.cpp, LabInteriorTower.cpp, LabInteriorMall.cpp, LabInteriorHomes.cpp} (moved from app/), app/BuildingKit.hpp, app/BuildingKit.cpp, app/BuildingKitInternal.hpp, app/LabInterior.hpp, app/LabInteriorWalls.cpp, app/LabFurnish.hpp, sim/CMakeLists.txt, CMakeLists.txt
- Tests: none new (throwaway piece-dump test added then deleted); existing lab tests LabInterior*, LabWork*, BuildingKit*, GameKit* pass unchanged in layout_tests
- Modules: building-kit, lab-plan (new in S3a), lab-* topic modules (lab-interior, lab-work, lab-mall, lab-tower, lab-homes, etc. keep names, files move under sim), sim/architect
- REQ-119 | The architect (style rules, massing, floor plans: PlanInterior, PlanWorkInterior, LabStyle, StyleRules, KitParams) lives in the sim library at sim/architect/, usable by the sim without any app/ or glm dependency.
- REQ-120 | Pure move, no behaviour change: piece output byte-identical (42,179,883-byte dump, SHA256 match, 18 styles, seeds 1-3); seed 7 replay byte for byte (save JSON and 286,524 log lines identical).
- Notes: No save change; context budget passes (largest building-kit 24.3k); ctest 398/398 both steps. Guide says keep this file for S4's anchors; guide marks "user to look in the game" although the file states the moves are invisible.

### Task S4: lots and rooms (steps S4a-S5c) (done)

- File: git history: `docs/tasks/S4-lots-and-rooms.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/S4-lots-and-rooms.md`).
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

### Task S8: Venue styles in the game (done)

- File: git history: `docs/tasks/S8-venue-styles.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/S8-venue-styles.md`).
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

### Task X: Streets with buildings along them (done)

- File: git history: `docs/tasks/X-streets-and-land.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/X-streets-and-land.md`).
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

### Task AE: Noir weather (done)

- File: git history: `docs/tasks/AE-noir-weather.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/AE-noir-weather.md`).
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

### Task V: venues in construction (open) - V1 (REQ-253) sits in this section

- File: git history: `docs/tasks/V-venue-construction.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/V-venue-construction.md`).
- Status: planned 2026-12-12, not started; re-plan now that X and Y's venue part are done (guide section 8). Save version at the start: 78 (stale - see the caveat). Follows task S (S8c's known gap: a growing town raises no cinema or theater).
- Notes: the full Task V block - the SAVE-83 rebase caveat and decisions 1-7 shared by all five entries - sits in the Construction & Growth section (V2-V4, REQ-254..REQ-256, are there; V5, REQ-257, is in View & Interface). V1's entry below carries the caveat in condensed form and points there.

#### REQ-253 (Open): V1 - Halls of a venue building in one function

- Status: Open (planned, dispatchable - after the re-plan above)
- Save-83 rebase caveat: planned 2026-12-12 at save 78 (stale; X took v79-v82 (streets, land, blocks), Y's venue part took v83 - rebase on the next free version when re-planned); the guide (section 8) says V is to be re-planned now that X and Y's venue part are done, and V's decisions predate X (lots, frontages, streets, `LotFor` assumptions) and Y's venue businesses (businesses now own and run venues; `OpenUnit`/`CloseUnit` and chain ownership changed) - the Do-text below must be read against today's code. Full caveat and decisions 1-7: the Task V block's Notes in the Construction & Growth section.
- Module(s): game-kit (the step's header; the code lands in `sim/include/mechapunk/sim/architect/PlanRooms.hpp`, `sim/src/architect/PlanRooms.cpp` and `sim/src/CityBuildings.cpp`)
- Save change: no
- Depends on: nothing
- Do: (1) In `PlanRooms.hpp`, namespace `sim::construction`, declare `[[nodiscard]] std::vector<sim::Room> VenueHallsOf(const sim::Building& building, sim::RoomKind kind, sim::EntityIdAllocator& ids);` with a comment: the rooms of a cinema's screens or a theater's auditorium, read off the building's plan (`PlanInterior(WorkplacePlanParams(building))`). (2) Define it in `PlanRooms.cpp` by moving the loop out of `MakeVenueBuilding` unchanged: for each plan floor below `building.floors`, each Open unit of the hall space (`LabSpace::Cinema` for a cinema, `LabSpace::Auditorium` otherwise), a room named "<building.name> Hall <n>", kind `kind`, that floor, capacity area/10 rounded and clamped to the kind's `FindVenueRules(kind)` min and max, `unit` set; ids are allocated in the same order as before. (3) `MakeVenueBuilding` sets `building.rooms = construction::VenueHallsOf(building, kind, ids);` after the lot is set.
- Tests: none new; `CityVenueStyle.ACinemaAndATheaterStandAsVenueBuildings` covers it.
- Check: build, ctest; the quick run is byte-identical to the one before the step (`--seed 1 --robots 2000 --days 6 --quiet`, compare the whole output).
- Open files: `sim/include/mechapunk/sim/architect/PlanRooms.hpp`, `sim/src/architect/PlanRooms.cpp`, and in `sim/src/CityBuildings.cpp` only `MakeVenueBuilding` (`rg -n "MakeVenueBuilding" -A 50 sim/src/CityBuildings.cpp`).
- Git history: `docs/tasks/V-venue-construction.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/V-venue-construction.md`).

### Notes (open verifications) - City & Generation

- I: user to check in game - I2-I7 not seen; I2's roof tilt signs (gabled slopes, sawtooth teeth) follow glm's right-handed rotation; the open question for the user (functional building kinds a robot can walk into: civic hall, market hall, temple/monument) is undecided.
- R: R5 left - the user checks every style outside and opened, by day and night, both facings; nothing of R2-R4 has been seen on screen yet.
- S: S0-S2 not yet seen in the game (guide: user to look); S3's moves are invisible but the guide marks "user to look in the game".
- S8: user has not yet looked at the venue styles in the game; the known gaps (a growing town raises no cinema or theater; a closed hall becomes a vacant store any venue may reopen) are what task V (REQ-253..REQ-257) picks up.
- X: user to look in the game (streets, blocks, frontages, parks, depots).
- AE: the user's weather check (noir rain) sits in View & Interface's notes - it is checked with AD's Force-rain aid; the rules themselves live here (REQ-207..REQ-209).

## Domain: Construction & Growth

Construction projects and sites, site supplies, demolition, redevelopment, a city that grows (newcomers, demand-driven building), construction tooling.

### Task D: Construction (done)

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

### Task K: A city that grows from one dormitory (done) (task provenance, shared with the Economy & Society and Metro & Transit sections)

This task's REQs split across three sections: REQ-044, REQ-045, REQ-048, REQ-049, REQ-050 and REQ-055 sit here; REQ-046, REQ-047, REQ-052, REQ-053 and REQ-054 sit in Economy & Society; REQ-051 sits in Metro & Transit. The provenance block is repeated in each section it appears in.

- File: 145c810^:docs/tasks/K-growing-city.md
- Completed: all (K1-K20); the file states no per-step dates (K17/K20 check runs dated 2026-11-28 in notes)
- Open: none
- Save versions: v30-v41 (steps take the next free save version; file ends at save version 41, game 0.41.0)
- Sources: sim/src/City.cpp, sim/src/CityBuildings.cpp (new), sim/src/CityInternal.hpp (new), sim/include/mechapunk/sim/City.hpp, sim/include/mechapunk/sim/Settings.hpp, sim/src/Settings.cpp, sim/src/Validation.cpp, sim/src/Generation.cpp, sim/src/LifeCycle.cpp, sim/src/Founding.cpp, sim/src/EconomyInternal.hpp, sim/include/mechapunk/sim/Economy.hpp, sim/src/Construction.cpp, sim/src/ConstructionRules.cpp (new), sim/src/World.cpp, sim/src/Streets.cpp (new), sim/src/Transit.cpp, sim/src/Metro.cpp, sim/include/mechapunk/sim/Metro.hpp, sim/src/Units.cpp, sim/src/MetroAuthority.cpp (new), sim/src/Property.cpp, sim/src/EconomyStatistics.cpp, sim/src/Settlement.cpp, sim/src/Gangs.cpp, sim/src/Chronicle.cpp, sim/include/mechapunk/sim/World.hpp; app/CityView.cpp, app/CityStatic.cpp, app/CityView.hpp, app/CityMetro.cpp, app/Statistics.cpp, app/main.cpp
- Tests: tests/SeedTownTests.cpp (new, module seed-town), tests/StreetsTests.cpp (new), tests/TransitGrowthTests.cpp (new), tests/SiteStyleTests.cpp (K6 said "or a new file" - not named), new fixtures for K16 and K19 (rule 3, not named)
- Modules: generation, city-buildings (new), validation, property, construction, life-cycle, seed-town (new), streets (new), view-core, metro, metro-authority (new), view-robots, statistics, money, gangs, chronicle, runner, ui
- REQ-044 | Seed-town mode: city.seedTown/seedGridSize/seedDormFloors/seedWorkspaces lay out one dormitory with charging bay and diner, one workshop and free plots; the --town CLI turns it on with all town settings.
- REQ-045 | Seed towns run valid: FoundGangs, IndexStations, metro drivers/officers and FoundEconomy fixed so towns without stations, police, crew room or one corporation pass validation.
- REQ-048 | Beds rule: free dorm beds under construction.freeBedsPercent for streakNights nights raise a dormitory owned by the housing trust.
- REQ-049 | Immigration: population.immigration/immigrantsPerNight brings newcomers each night while a free dorm bed and job exist.
- REQ-050 | Streets grow at the edge: ReviewStreets adds a ring of nodes, edges and lots when plots fall under city.freePlotsMin, up to city.maxGridSize; the view draws streets, lamps and parks.
- REQ-055 | save format v30-v41: settings keys, DailyStats.priceIndex and the new EventKind names are saved state; defaults leave full cities and old tests unchanged.
- Notes: K9 skipped its Centrality change (Centrality only sizes the first grid in GenerateCity, never a grown one); K20's 365-day run (seed 1, 30 robots, 5.4 s): town reached 1050 robots in 53 buildings, 5x5 grid, 2 stations with its Metro Authority, 3 banks, 12 industry corporations, 2 venue chains, valid throughout - known gaps for later tasks: price index reached 1582 (venue prices 216%) with the central bank stuck at max rate 50, far over the 1% target; every robot still lives in a dorm bed since the beds rule raises dormitories while the homes rule sees no market homes; K17's 40-day note: inflation ~10%/yr vs 1% target, small towns swing with few venues, the target only moves the rate a step a night; follow-up fix after K: 28a8e15 (2026-11-28) "Fix the view of a growing town: parks, ground, metro, crew rooms, scaffolds"; K20 also touched tools/sim_runner/main.cpp (runner commit then ui commit); user decisions 1-4 recorded in the file on 2026-11-27.

### Task S7: Demolition and redevelopment (done)

- File: git history: `docs/tasks/S7-redevelopment.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/S7-redevelopment.md`).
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

### Task AI: Workplace redevelopment on the wage payback (done)

- File: git history: `docs/tasks/AI-workplace-redevelopment.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/AI-workplace-redevelopment.md`).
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

### Task V: venues in construction (open)

- File: git history: `docs/tasks/V-venue-construction.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/V-venue-construction.md`).
- Status: planned 2026-12-12, not started; the guide (section 8) says to re-plan now that X and Y's venue part are done. Save version at the start: 78 (stale - see the caveat below). Follows task S (S8c's known gap: a growing town raises no cinema or theater).
- Notes (shared by the five entries REQ-253..REQ-257; V1 (REQ-253) sits in the City & Generation section, V2-V4 are here, V5 (REQ-257) in the View & Interface section):
  - SAVE-83 REBASE CAVEAT: the file was planned 2026-12-12 with "Save version at the start: 78"; V4's decision 7 bumps save "v79". The current save version is 83: X took v79-v82 (streets, land, blocks) and Y's venue part took v83. V's save numbers are stale - rebase on the next free version when re-planned.
  - The guide (section 8) says V is "to be re-planned now that X and Y's venue part are done": V's decisions predate X (lots, frontages, streets, `LotFor` assumptions) and Y's venue businesses (businesses now own and run venues; `OpenUnit`/`CloseUnit` and chain ownership changed), so every V entry's Do-text must be read against today's code, and the entry says so.
  - The ledger's appendix note: decision 10 pulled V3's file split forward - AI (position 33) already did ConstructionSites.cpp, so V3's "make room in construction: sites start in their own file" finds that split DONE; V3 shrinks to whatever remains (check against sim/src/construction* before dispatching).
  - Decisions 1-7 (2026-12-12, carried from the file): (1) Hall kinds - `RoomKind::Cinema` and `RoomKind::Theater` stand only in a venue building's hall (`LabSpace::Cinema` / `LabSpace::Auditorium`, Open); `ReviewUnits` never opens a hall kind in an ordinary empty unit; an empty unit of a venue building reopens only as its building's kind. (2) The shortage - for each hall kind, in the order Cinema, Theater: `wanted = population / city.residentsPerVenue` (integer division; the population is `state_.robots.size()`), plus one while the kind's rooms' average `pricePercent` is at or above `venues.inDemandPercent` (105) and the city has at least one such building; the kind is short when the city's venue buildings of its style (standing or rising) are fewer than `wanted`; no streak. (3) One venue site at a time in the whole city: no new venue site while any `BuildingKind::Venue` building has a `ProjectKind::Build` project; the first short kind in the order above gets the site. (4) The owner - the `Sector::Venues` corporation owning most rooms of the kind; if none owns any, the one owning most venue rooms of every kind; ties go to the first in `economy.organizations` order; no such corporation: no site (no new chain is founded). (5) The building - `BuildingKind::Venue`, style `BuildingStyle::Cinema` or `Theater`, height a pure function of the id (no random draw): a cinema `3 + id % 2` floors, a theater `4 + id % 3`; the lot is `LotFor(kind, style, floors, id, 0.5)` as for every site; zoning puts it with the workplaces; name: the site's prefix is `VenueNames(kind)[id.value % VenueNames(kind).size()]`, so the building is "<name> <id>". (6) Rising and finishing - while it rises a venue site holds only its site office (no rooms are raised on its upper floors: a hall is one room, opened whole); the night its last floor goes up, the office is closed with `CloseUnit` (laying off the builders, as for every site) and then erased from the building, and the halls of the plan are added in its place, owned by the project's owner - the same halls generation gives (`VenueHallsOf`, step V1); each hall counts as a venue opened that day and emits `EventKind::UnitOpened`, as `OpenUnit` does. (7) Save - `ProjectReason::VenuesShort` (saved name "venuesShort") and the setting `city.residentsPerVenue{2500}` (500-50000), which generation reads in place of its literal 2500; one save bump, v79, in step V4 (stale - see the caveat).

#### REQ-254 (Open): V2 - Hall kinds stay in their halls

- Status: Open (planned, dispatchable - after the re-plan above)
- Save-83 rebase caveat: planned 2026-12-12 at save 78 (stale; X took v79-v82 (streets, land, blocks), Y's venue part took v83 - rebase on the next free version when re-planned); the guide (section 8) says V is to be re-planned now that X and Y's venue part are done, and V's decisions predate X (lots, frontages, streets, `LotFor` assumptions) and Y's venue businesses (businesses now own and run venues; `OpenUnit`/`CloseUnit` and chain ownership changed) - the Do-text below must be read against today's code. Full caveat and decisions 1-7: the Task V block's Notes above (this section).
- Module(s): units (the step's header; the code lands in `sim/src/Units.cpp`, `sim/include/mechapunk/sim/Venues.hpp`, `sim/src/Venues.cpp`)
- Save change: no
- Depends on: nothing
- Do: (1) `Venues.hpp`/`Venues.cpp`: `[[nodiscard]] bool IsHallKind(RoomKind kind) noexcept;` (true for Cinema and Theater) and `[[nodiscard]] std::optional<RoomKind> HallKindOf(BuildingStyle style) noexcept;` (Cinema style gives Cinema, Theater style gives Theater, others nothing). (2) `ReviewUnits`: `mostWanted` skips hall kinds. (3) In the `VacantStore` branch, before the workspace and police branches: if `building.kind == BuildingKind::Venue`, the unit reopens only as `HallKindOf(building.style)`, and only when that kind's score (as `mostWanted` computes it: 1000 for a kind the city lacks, else the average price) is at or above `venues.inDemandPercent`; then `continue` - a hall never becomes a workspace, police station or another venue. (4) `OpenUnit`: for a hall kind, keep the room's capacity (`CloseUnit` keeps it) and name it "<building name> Hall" instead of drawing both; no random draw for it.
- Tests: in `CityVenueStyleTests.cpp`: `AHallKindNeverOpensInAShopUnit` - a 2000-robot city (seed 1) with every cinema and theater room set to `VacantStore` (and their buildings' rooms only), run 10 days: no Cinema or Theater room stands in a non-Venue building, and at least one hall reopened as its building's kind. Re-seed any test that moves, measuring as task S8 did (note the seeds scanned in the comment).
- Check: build, ctest, quick run (money adds up; write the new numbers in the Outcome).
- Open files: `sim/src/Units.cpp`, `sim/include/mechapunk/sim/Venues.hpp`, `sim/src/Venues.cpp` (`rg -n "IsVenue|VenueKinds" sim/src/Venues.cpp`), `tests/CityVenueStyleTests.cpp`.
- Notes: read the Do-text against today's code - Y's venue businesses landed after the plan (businesses now own and run venues; `OpenUnit`/`CloseUnit` and chain ownership changed). This step closes S8's second known gap (a closed hall becomes a vacant store that any venue may reopen).
- Git history: `docs/tasks/V-venue-construction.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/V-venue-construction.md`).

#### REQ-255 (Open): V3 - Make room in construction: sites start in their own file

- Status: Open - but the file split this step asked for is DONE; the entry shrinks to whatever remains (see Notes).
- Save-83 rebase caveat: planned 2026-12-12 at save 78 (stale; X took v79-v82 (streets, land, blocks), Y's venue part took v83 - rebase on the next free version when re-planned); the guide (section 8) says V is to be re-planned now that X and Y's venue part are done, and V's decisions predate X (lots, frontages, streets, `LotFor` assumptions) and Y's venue businesses (businesses now own and run venues; `OpenUnit`/`CloseUnit` and chain ownership changed) - the Do-text below must be read against today's code. Full caveat and decisions 1-7: the Task V block's Notes above (this section).
- Module(s): construction (the step's header); the split target `sim/src/ConstructionSites.cpp` already exists (AI1, REQ-229).
- Save change: no
- Depends on: nothing
- Notes: THE SPLIT IS DONE - the ledger's appendix note and AI's decision 10: decision 10 pulled V3's file split forward; AI (position 33) already did ConstructionSites.cpp (`World::NodesInOrder`, `World::StartSite` and `World::StartRedevelopmentSites`; REQ-229, the module "construction-sites" in both tables). So V3's "make room in construction: sites start in their own file" finds that split DONE; V3 shrinks to whatever remains - check against sim/src/construction* before dispatching. AI's Notes name the remaining scope: venue sites calling `StartSite` with a style override (the file's `StartSite` wanted `std::optional<BuildingStyle> style = std::nullopt` replacing `StyleOf(kind, id, floors + 1)` when given; AI1's moved `StartSite` has no style parameter) - V4's decision 5 needs it for the Cinema/Theater styles. The `nearestLot` lambda's fate (V3 wanted `World::NearestPlot`; AI moved `NodesInOrder`) needs checking too.
- Do (as the file wrote it; read against the notes above): (1) Move the `nearestLot` and `startSite` lambdas, unchanged in behaviour, into a new `sim/src/ConstructionSites.cpp` as private members `std::size_t World::NearestPlot(BuildingKind kind) const` and `void World::StartSite(BuildingKind kind, EntityId owner, std::uint32_t floors, std::string_view prefix, ProjectReason reason, std::optional<BuildingStyle> style = std::nullopt)`; `style` replaces `StyleOf(kind, id, floors + 1)` when given. (2) `ReviewConstruction` calls `StartSite` where it called `startSite`. Add the file to `sim/CMakeLists.txt` (next to `ConstructionDemolition.cpp`). (3) `docs/MODULES.md`: a module "construction-sites" (`Construction.hpp`, `ConstructionSites.cpp`, `ConstructionRules.hpp`, `World.hpp`) and a line for the file in the file table; the same module in `scripts/context_budget.py` beside "construction-demolition".
- Tests: none new.
- Check: build, ctest (ContextBudget passes, "construction" now well under 25000); the quick run and `--town --seed 1 --days 40 --quiet` are byte-identical to before the step.
- Open files: `sim/src/Construction.cpp` (the `nearestLot`/`startSite` area - lines 1-160 as of the plan), `sim/include/mechapunk/sim/World.hpp` (`rg -n "ReviewConstruction|StartRedevelopmentSites" -B2 -A6 sim/include/mechapunk/sim/World.hpp`), `sim/src/ConstructionSites.cpp` (as landed by AI), the module tables only by `rg -n "construction-demolition" docs/MODULES.md scripts/context_budget.py` (add beside those lines; do not read the files whole).
- Git history: `docs/tasks/V-venue-construction.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/V-venue-construction.md`).

#### REQ-256 (Open): V4 - Venue sites

- Status: Open (planned, dispatchable - after the re-plan above)
- Save-83 rebase caveat: planned 2026-12-12 at save 78 (stale; X took v79-v82 (streets, land, blocks), Y's venue part took v83 - rebase on the next free version when re-planned); the guide (section 8) says V is to be re-planned now that X and Y's venue part are done, and V's decisions predate X (lots, frontages, streets, `LotFor` assumptions) and Y's venue businesses (businesses now own and run venues; `OpenUnit`/`CloseUnit` and chain ownership changed) - the Do-text below must be read against today's code. Full caveat and decisions 1-7: the Task V block's Notes above (this section).
- Module(s): construction-venues (new module; the code lands in a new `sim/src/ConstructionVenues.cpp`, plus `Construction.hpp`, `ConstructionSites.cpp`, `Construction.cpp`, `World.hpp`, `Settings.hpp/.cpp`, `Save.hpp/.cpp`)
- Save change: yes - the file says v79 (oldest 79), STALE: X took v79-v82 and Y's venue part took v83, so rebase on the next free version (84 or later as of 2026-12-21) when re-planned.
- Depends on: V1, V2, V3.
- Do: (1) `ProjectReason::VenuesShort` after `Redevelopment`; `Save.cpp` names it "venuesShort". Setting `city.residentsPerVenue{2500}` with a comment (decision 2) and a `kEntries` line, range 500-50000. `City.cpp`'s `params.residents / 2500` reads `params.city.residentsPerVenue` (the only edit there). (2) New `sim/src/ConstructionVenues.cpp`: `void World::ReviewVenueSites()` doing decisions 2-5 and calling `StartSite(BuildingKind::Venue, owner, floors - 1, prefix, ProjectReason::VenuesShort, style)` (`StartSite` takes the floors above the ground floor), and `void World::FinishVenueSite(Building& building, const Project& project)` doing decision 6 with `construction::VenueHallsOf(building, kind, state_.ids)`. Declare both private in `World.hpp`. (3) `Construction.cpp`: `raiseFloor` adds no rooms for a `BuildingKind::Venue` building (it still counts the floor); the loop that closes a finished site's office calls `FinishVenueSite` instead of `CloseUnit` for a venue building; `ReviewVenueSites()` is called after the jobs site and before `ReviewRedevelopment`, setting `cityChanged` when it started a site (return a bool). (4) Save v79 (stale - rebase): `Save.hpp` 79, 79, "0.79.0"; regenerate the fixture `v79-city.json` the way `tests/fixtures/saves/README.md` says, delete v78's (today: delete the current fixture and generate the next version's), update the README row and `SaveFixtureTests.cpp`. (5) Module "construction-venues" (`Construction.hpp`, `ConstructionVenues.cpp`, `World.hpp`, `tests/ConstructionVenuesTests.cpp`) in `docs/MODULES.md` and `scripts/context_budget.py`; the test file in `tests/CMakeLists.txt`.
- Tests: new `tests/ConstructionVenuesTests.cpp`, a town (`settings.city.seedTown = 1`) with `city.residentsPerVenue` set to 20, run night by night: `AGrowingTownRaisesACinema` - a Build project with reason `VenuesShort` starts on a Venue building of style Cinema; until it ends the building's only room is its site office; after it ends the office is gone, every room is a Cinema with a unit, owned by a `Sector::Venues` corporation, and `ValidateWorldState` passes every night. `OneVenueSiteAtATime`: never two Venue Build projects at once. `PackedHallsAskForOneMore`: a city at exactly `wanted` cinemas whose cinema rooms all have `pricePercent` 150 starts one more; at 100 it does not.
- Check: build, ctest, quick run, and `--town --seed 1 --days 40 --quiet` (money adds up). Then the 40-day run at 10000 robots (a new building rule): money adds up, no validation failure; note in the Outcome how many venue sites it started.
- Open files: `sim/include/mechapunk/sim/Construction.hpp`, `sim/src/ConstructionSites.cpp`, `sim/src/Construction.cpp` (`rg -n "raiseFloor|SiteOffice|ReviewRedevelopment\(" sim/src/Construction.cpp`), `sim/include/mechapunk/sim/World.hpp` (as in V3), `sim/include/mechapunk/sim/Settings.hpp` (`rg -n "struct CitySettings" -A 12`), `sim/src/Settings.cpp` (`rg -n "city\." sim/src/Settings.cpp | head`), `sim/src/Save.cpp` (`rg -n "ProjectReason|kSaveVersion" sim/src/Save.cpp`), `sim/include/mechapunk/sim/Save.hpp`, `tests/fixtures/saves/README.md`, `tests/ConstructionWorkplacesTests.cpp` (helpers to copy), `tests/SaveFixtureTests.cpp` only by `rg -n "v78" tests/SaveFixtureTests.cpp`, the module tables only by `rg -n "construction-demolition" docs/MODULES.md scripts/context_budget.py`.
- Notes: read the Do-text against today's code - Y's venue businesses landed after the plan (businesses now own and run venues; `OpenUnit`/`CloseUnit` and chain ownership changed): decision 4's owner rule and the "owned by a Sector::Venues corporation" test expectation must be read against today's firm ownership (founders and firms, REQ-183..REQ-189). This step closes S8's first known gap (a growing town raises no cinema or theater).
- Git history: `docs/tasks/V-venue-construction.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/V-venue-construction.md`).

### Notes (open verifications) - Construction & Growth

- D: the user checks the view and pages in the game (scaffolds under construction, the project page, the statistics Construction section).
- K: the user checks the growing town in the game (guide row: "done; user to check in game").
- S7: the user looks in the game (demolition and redevelopment).
- AI: none - no user-check item (the functional suite passed unchanged, no seed moved).
- V: open step; no user-check item - the checks are in the entries (V4: build, ctest, quick run, the 40-day town, the 40-day run at 10000 robots).

## Domain: Metro & Transit

Guideway and track laying, timetables, trains, the metro authority and growth planner, stations and platform roofs, transit demand.

### Task K: A city that grows from one dormitory (done) (task provenance, shared with the Construction & Growth and Economy & Society sections)

This task's REQs split across three sections: REQ-051 sits here; REQ-044, REQ-045, REQ-048, REQ-049, REQ-050 and REQ-055 sit in Construction & Growth; REQ-046, REQ-047, REQ-052, REQ-053 and REQ-054 sit in Economy & Society. The provenance block is repeated in each section it appears in.

- File: 145c810^:docs/tasks/K-growing-city.md
- Completed: all (K1-K20); the file states no per-step dates (K17/K20 check runs dated 2026-11-28 in notes)
- Open: none
- Save versions: v30-v41 (steps take the next free save version; file ends at save version 41, game 0.41.0)
- Sources: sim/src/City.cpp, sim/src/CityBuildings.cpp (new), sim/src/CityInternal.hpp (new), sim/include/mechapunk/sim/City.hpp, sim/include/mechapunk/sim/Settings.hpp, sim/src/Settings.cpp, sim/src/Validation.cpp, sim/src/Generation.cpp, sim/src/LifeCycle.cpp, sim/src/Founding.cpp, sim/src/EconomyInternal.hpp, sim/include/mechapunk/sim/Economy.hpp, sim/src/Construction.cpp, sim/src/ConstructionRules.cpp (new), sim/src/World.cpp, sim/src/Streets.cpp (new), sim/src/Transit.cpp, sim/src/Metro.cpp, sim/include/mechapunk/sim/Metro.hpp, sim/src/Units.cpp, sim/src/MetroAuthority.cpp (new), sim/src/Property.cpp, sim/src/EconomyStatistics.cpp, sim/src/Settlement.cpp, sim/src/Gangs.cpp, sim/src/Chronicle.cpp, sim/include/mechapunk/sim/World.hpp; app/CityView.cpp, app/CityStatic.cpp, app/CityView.hpp, app/CityMetro.cpp, app/Statistics.cpp, app/main.cpp
- Tests: tests/SeedTownTests.cpp (new, module seed-town), tests/StreetsTests.cpp (new), tests/TransitGrowthTests.cpp (new), tests/SiteStyleTests.cpp (K6 said "or a new file" - not named), new fixtures for K16 and K19 (rule 3, not named)
- Modules: generation, city-buildings (new), validation, property, construction, life-cycle, seed-town (new), streets (new), view-core, metro, metro-authority (new), view-robots, statistics, money, gangs, chronicle, runner, ui
- REQ-051 | Metro opens stations as the town spreads (metro.stationReachMeters/minBuildings/stationCost, City Hall pays); the Metro Authority is founded with the first line and a crew room; the view follows.
- Notes: K9 skipped its Centrality change (Centrality only sizes the first grid in GenerateCity, never a grown one); K20's 365-day run (seed 1, 30 robots, 5.4 s): town reached 1050 robots in 53 buildings, 5x5 grid, 2 stations with its Metro Authority, 3 banks, 12 industry corporations, 2 venue chains, valid throughout - known gaps for later tasks: price index reached 1582 (venue prices 216%) with the central bank stuck at max rate 50, far over the 1% target; every robot still lives in a dorm bed since the beds rule raises dormitories while the homes rule sees no market homes; K17's 40-day note: inflation ~10%/yr vs 1% target, small towns swing with few venues, the target only moves the rate a step a night; follow-up fix after K: 28a8e15 (2026-11-28) "Fix the view of a growing town: parks, ground, metro, crew rooms, scaffolds"; K20 also touched tools/sim_runner/main.cpp (runner commit then ui commit); user decisions 1-4 recorded in the file on 2026-11-27.

### Task N: Tracks (done)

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

### Task T: Detailed metro trains (done)

- File: git history: `docs/tasks/T-metro-trains.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/T-metro-trains.md`).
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

### Task AA: The metro planner grows the metro (done)

- File: git history: `docs/tasks/AA-metro-planner.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/AA-metro-planner.md`).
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

### Task AF: Glass roofs over the metro stops (done)

- File: git history: `docs/tasks/AF-metro-glass-roofs.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/AF-metro-glass-roofs.md`).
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

### Notes (open verifications) - Metro & Transit

- N: user to check decks, rails, crossovers, columns, platform stairs and depot track in game (N6a, N6b, N8b, N9 "not seen in the game").
- T: the user has not seen any of the detailed trains in the game, inside and out (the 2026-12-19 follow-up's painted body and tinted glass included).
- AA: user to check the metro in the game - the play save's planner proposes steps again (3 stations/2 lines grew to 11 stations/3 lines over 4 nights, 40 to 89 track segments) and the functional claim that failed 0 of 20 passes on all 20 seeds.
- AF: user to check the glass roofs in the game (each stop's canopy carries a panel; riders show through from above; rain runs off the glass; the panel follows the platform when a line grows a station) - this rendering check is also listed in View & Interface's notes (the AD/AE/AF/AG grouping).

## Domain: Economy & Society

Money and the closed economy, settlement, businesses and founders, careers and jobs, property and housing classes, City Hall, banks, organizations, gangs, crime, the chronicle, statistics, venue business life-cycles.

### Task B: Gangs (done)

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

### Task C: Chronicle (done)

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

### Task K: A city that grows from one dormitory (done) (task provenance, shared with the Construction & Growth and Metro & Transit sections)

This task's REQs split across three sections: REQ-046, REQ-047, REQ-052, REQ-053 and REQ-054 sit here; REQ-044, REQ-045, REQ-048, REQ-049, REQ-050 and REQ-055 sit in Construction & Growth; REQ-051 sits in Metro & Transit. The provenance block is repeated in each section it appears in.

- File: 145c810^:docs/tasks/K-growing-city.md
- Completed: all (K1-K20); the file states no per-step dates (K17/K20 check runs dated 2026-11-28 in notes)
- Open: none
- Save versions: v30-v41 (steps take the next free save version; file ends at save version 41, game 0.41.0)
- Sources: sim/src/City.cpp, sim/src/CityBuildings.cpp (new), sim/src/CityInternal.hpp (new), sim/include/mechapunk/sim/City.hpp, sim/include/mechapunk/sim/Settings.hpp, sim/src/Settings.cpp, sim/src/Validation.cpp, sim/src/Generation.cpp, sim/src/LifeCycle.cpp, sim/src/Founding.cpp, sim/src/EconomyInternal.hpp, sim/include/mechapunk/sim/Economy.hpp, sim/src/Construction.cpp, sim/src/ConstructionRules.cpp (new), sim/src/World.cpp, sim/src/Streets.cpp (new), sim/src/Transit.cpp, sim/src/Metro.cpp, sim/include/mechapunk/sim/Metro.hpp, sim/src/Units.cpp, sim/src/MetroAuthority.cpp (new), sim/src/Property.cpp, sim/src/EconomyStatistics.cpp, sim/src/Settlement.cpp, sim/src/Gangs.cpp, sim/src/Chronicle.cpp, sim/include/mechapunk/sim/World.hpp; app/CityView.cpp, app/CityStatic.cpp, app/CityView.hpp, app/CityMetro.cpp, app/Statistics.cpp, app/main.cpp
- Tests: tests/SeedTownTests.cpp (new, module seed-town), tests/StreetsTests.cpp (new), tests/TransitGrowthTests.cpp (new), tests/SiteStyleTests.cpp (K6 said "or a new file" - not named), new fixtures for K16 and K19 (rule 3, not named)
- Modules: generation, city-buildings (new), validation, property, construction, life-cycle, seed-town (new), streets (new), view-core, metro, metro-authority (new), view-robots, statistics, money, gangs, chronicle, runner, ui
- REQ-046 | Newcomers arrive with poor-to-rich savings (population.wealthSpread/richPercent/richMultiplier) drawn on fixed stream kWealthStream, never the city random stream.
- REQ-047 | Seed-town founding: city hall, central bank, one bank, housing trust, one corporation per sector with a room; share-sale capital via Pay; central bank lending is the only money created.
- REQ-052 | Banks are founded when robots per bank exceed economy.robotsPerBank, corporations when a sector's corporations own economy.workplacesPerCorporation workplaces; capital from shares, central bank lends the shortfall.
- REQ-053 | A price index (DailyStats.priceIndex, save change) plots in the Economy tab; the central bank steps the policy rate to keep inflation near economy.inflationTargetPermille within its band.
- REQ-054 | Gangs form as the town grows (crime.robotsPerGang/minGangs/maxGangs, symmetric stances); StationOpened, BankFounded, CorporationFounded and GangFormed events are notable in the chronicle.
- Notes: K9 skipped its Centrality change (Centrality only sizes the first grid in GenerateCity, never a grown one); K20's 365-day run (seed 1, 30 robots, 5.4 s): town reached 1050 robots in 53 buildings, 5x5 grid, 2 stations with its Metro Authority, 3 banks, 12 industry corporations, 2 venue chains, valid throughout - known gaps for later tasks: price index reached 1582 (venue prices 216%) with the central bank stuck at max rate 50, far over the 1% target; every robot still lives in a dorm bed since the beds rule raises dormitories while the homes rule sees no market homes; K17's 40-day note: inflation ~10%/yr vs 1% target, small towns swing with few venues, the target only moves the rate a step a night; follow-up fix after K: 28a8e15 (2026-11-28) "Fix the view of a growing town: parks, ground, metro, crew rooms, scaffolds"; K20 also touched tools/sim_runner/main.cpp (runner commit then ui commit); user decisions 1-4 recorded in the file on 2026-11-27.

### Task Y: Businesses, venue part (adjusted) (done)

- File: git history: `docs/tasks/Y-businesses-adjusted.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/Y-businesses-adjusted.md`).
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

### Task Y (rest): businesses that are born, grow and die - steps Y1-Y10 (open)

- File: git history: `docs/tasks/Y-businesses.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/Y-businesses.md`).
- Status: open - the venue part was built 2026-12-15 in adjusted form (Y-businesses-adjusted.md, save v83, REQ-183..REQ-189, the Task Y block above). The rest is still planned, not started. Takeovers are a LATER task.
- Notes (shared by the ten entries REQ-243..REQ-252):
  - Decisions (2026-12-12, with the user) that bound these steps: (1) Businesses are the corporations of Sector::Venues and Sector::Industry; housing, utilities, transit, banks and City Hall stay as they are. (2) Founders are robots: a robot founds a business with its own credits and savings, plus a bank loan for the rest when the bank lets it borrow (MayBorrow); it holds all the shares (10 credits a share, as SellShares). (3) Owner-manager: the founder leaves its job and works in its business's first room (Robot::workspace), at its old job level; while the business is open it never takes another job; if it dies, its shares go to its heir (Bequeath, as now) and the business goes on without it. (4) Growth by profit, not size: each business keeps profitAverage, a running average of its nightly profit (avg = (avg * 6 + profit) / 7, profit = revenue minus wages, supplies, upkeep, rent and taxes, as Settlement.cpp computes it); when a unit opens: with probability business.foundingPercent (60) it goes to a new business founded by a robot who can afford it (decision 6); otherwise, or when no robot can, it goes to the open business of the sector with the highest profitAverage per room it owns, among those with profitAverage > 0, no loan, and credits >= openingCost; with no such business, to a founder after all; with none of those either, to the business of the sector with the most credits; ties go to the lowest id. (5) Decline: a business whose nightly profit is negative counts lossNights (a profitable night sets it to 0); at business.closeAfterLossNights (30) with a loan standing it closes its worst room - the venue with the fewest visits, or the workspace with the fewest staff (CloseUnit) - then lossNights is halved; quiet venues and empty workspaces still close as now. (6) Founding capital: a venue business needs business.venueCapital (600) credits, an industry business business.industryCapital (2500); a robot can found one when its credits plus savings, minus economy.comfortableSavings / 2, plus what its bank would lend it, reach the capital; it must not be an officer, not in a gang, have a home, and not run an open business already; of those who can, the richest founds; ties go to the lowest id. (7) Winding up: a business that owns no open room (only vacant units or nothing) and no building under construction is wound up the night after - its loan is paid from its credits and the rest written off (state_.today.writtenOff, as Bequeath does); its remaining credits are paid out to its owners by shares; its owners are cleared and closedAt is set; the organization stays in economy.organizations (history, chronicle, links), closed and never chosen again; its vacant rooms keep it as owner until they reopen. (8) Names: a new business is named from its founder or from word lists (BusinessName, step Y2); industry names end in an industry word. (9) At the start, generation founds its chains as now, but only for a third of each kind's venues; every other venue room gets an independent business founded by a robot as in decision 6 (capital from its starting money; skipped when nobody can afford it, and then the room goes to a chain). (10) Save: Organization gains founder, foundedAt, closedAt, profitAverage and lossNights; settings gain the business group; one bump, v81, in Y1.
  - What was built 2026-12-15, and what was adjusted (the file's end section - each entry below notes its share, so a dispatcher does not redo landed work): the venue businesses were built in adjusted form - the five steps of Y-businesses-adjusted.md (commits 5bbb899, 7d94a60, 519c37a, 03f08ad and the test rework that follows) - at save v83, not v81; where this file and the adjusted one differ, the adjusted one wins. Adjusted and deferred: foundingPercent is NOT built (every newly opened venue room goes to a founder robot; the fallback is the debt-free venue firm with the most spare credits, else the unit stays empty; decision 4's profit-based opening and decision 6's eligibility list (officer, gang, home) are not built either - a founder qualifies by resting, being debt-free and holding the capital beyond its pocket money, and the capital is the room's own (CapitalFor), not a flat venueCapital); BusinessSettings is NOT added (step Y1 item 2: nothing reads profitAverage or lossNights yet, so no config group exists); the decline rule is DEFERRED (decision 5: lossNights counts the nightly losses, but no room closes for losses yet; quiet venues and empty workspaces close as before); FOUNDERS EXPAND (adjusted decision 2: a founder that already owns an open venue firm adds new rooms to it, so decision 6's "not run an open business already" and the old RunsOwnVenue exclusion are gone; a founder starts junior (jobLevel = 0, adjusted decision 4); decision 3's owner-manager rules - leaving its job at its old level, never taking another - are not built); the start spread is ONE FOUNDER PER VENUE ROOM (adjusted decision 3), replacing decision 9's chains for a third of the rooms; WIND-UP KEEPS THE HUSK (adjusted decision 8: the wound-up firm stays in economy.organizations, closed, its loan paid or written off and its credits paid out to its owners as decision 7 says). NOT touched: the BusinessNames module (Y2 - firm names keep the forms FoundVenueFirm uses), the Businesses.cpp module (Y3 - the venue code stays in VenueFirms.cpp), industry founders (Y5), loss-driven closings in a nightly review (Y6), owner-manager job keeping (Y7), the inspector/statistics/chronicle pages (Y9) and the balance run (Y10).
  - Each step: build, ctest, the step's check, commit and push with the step ticked. Every sim step runs the quick run (--seed 1 --robots 2000 --days 6 --quiet), and money must add up.

#### REQ-243 (Open): Y1 - Business records and settings

- Status: Open (planned, dispatchable)
- Module(s): saves, settlement (the step's header)
- Save change: yes - the file says v81, STALE: the save bump landed at v83 with the adjusted venue part (adjusted decision 9), and the records themselves are already saved.
- Depends on: task X done (done).
- Do: (1) `Organization`: `EntityId founder;`, `Tick foundedAt{};`, `Tick closedAt{};` (0 = open), `std::int64_t profitAverage{};`, `std::uint32_t lossNights{};`, each with a comment. Add `[[nodiscard]] bool IsOpen(const Organization&) noexcept` (closedAt == 0) and `[[nodiscard]] bool IsBusiness(const Organization&) noexcept` (a Corporation of Venues or Industry). (2) Settings: a `BusinessSettings business` group with `foundingPercent{60}` (0-100), `venueCapital{600}` (50-100000), `industryCapital{2500}` (100-1000000), `closeAfterLossNights{30}` (1-365). Add them wherever the other groups' ranges are validated and listed. Follow `EconomySettings`'s pattern. (3) `SettleEconomy`, after the employers' pay step: for each business, profit = today's revenue - (wages + supplies + upkeep + rent + taxes). Update `profitAverage` and `lossNights` per decisions 4 and 5. Nothing reads them yet. (4) Save v81, oldest v81, game version 0.81.0, new fixture (guide, rule 3).
- Tests: `Economy.ProfitAverageFollowsTheBooks`: one settlement with a known revenue and wages gives the expected average and loss count.
- Check: build, ctest, the quick run.
- Open files: `sim/include/mechapunk/sim/Economy.hpp` (`struct Organization`), `sim/include/mechapunk/sim/Settings.hpp` (`struct EconomySettings` and the settings root: `rg -n "struct .*Settings|EconomySettings economy" sim/include/mechapunk/sim/Settings.hpp`), `sim/src/Settlement.cpp` (`SettleEconomy`), `Save.hpp`.
- Y-adjusted note (do not redo landed work): MOST of Y1 has landed - the Organization's five fields and the IsOpen/IsBusiness helpers (REQ-183, REQ-189) and the nightly profit in SettleEconomy (REQ-184) are built at save v83, and Economy.ProfitAverageFollowsTheBooks has landed. NOT built: the BusinessSettings group (adjusted decision 7 - nothing reads profitAverage/lossNights yet, so no config group exists). Y1 shrinks to the settings group, and even that the re-plan may defer to the step that first reads the fields.
- Git history: `docs/tasks/Y-businesses.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/Y-businesses.md`).

#### REQ-244 (Open): Y2 - Business names

- Status: Open (planned, dispatchable)
- Module(s): business-names (new module; the step's header)
- Save change: no
- Depends on: nothing
- Do: new `sim/include/mechapunk/sim/BusinessNames.hpp` and `sim/src/BusinessNames.cpp`: `[[nodiscard]] std::string BusinessName(Sector sector, RoomKind kind, std::string_view founder, Pcg32& random);` - half the time, `"<founder's last word>'s <kind word>"` ("Rook's Diner"); otherwise `"<adjective> <noun> <kind word>"` from lists of at least 24 adjectives and 24 nouns, in the cyberpunk tone of the existing names. Kind words: one list per venue kind (at least 3 words each, e.g. Bar: "Bar", "Tavern", "Lounge"). Industry: "Works", "Fabrication", "Systems", "Labs", "Industries", "Assembly". Exactly two draws from `random`, so callers can count them. Add the module to `context_budget.py` and `docs/MODULES.md`.
- Tests: `BusinessNames.SameDrawsSameName`, and 200 names for one kind give at least 100 different names.
- Check: build, ctest.
- Open files: `sim/include/mechapunk/sim/Venues.hpp` (`VenueNames`), `sim/src/Founding.cpp`'s `ChainKind` and name lists (`rg -n "ChainKind|kChainNames" -A 12 sim/src/Founding.cpp`) for the tone, `sim/include/mechapunk/sim/Random.hpp` (`Pcg32`), `sim/CMakeLists.txt`.
- Y-adjusted note: NOT touched - firm names keep the forms `FoundVenueFirm` uses; this module is new work.
- Git history: `docs/tasks/Y-businesses.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/Y-businesses.md`).

#### REQ-245 (Open): Y3 - A robot founds a business

- Status: Open (planned, dispatchable)
- Module(s): businesses (new module; the step's header)
- Save change: no
- Depends on: Y1, Y2
- Do: new `sim/src/Businesses.cpp` (and a `businesses` module), `World` members declared in World.hpp: (1) `std::int64_t CapitalFor(Sector sector) const`: decision 6's capital. (2) `Robot* FounderFor(Sector sector)`: decision 6's candidate, or null. (3) `EntityId FoundBusiness(Robot& founder, Sector sector, RoomKind kind)`: allocate the organization (Corporation, sector, `founder`, `foundedAt` = now, `bank` = the founder's bank, name = `BusinessName(..., state_.random)`); the founder pays the capital: credits first, then `Withdraw` from its savings down to half `comfortableSavings`, then `Lend` to the founder for the rest; it gets shares = capital / 10; `IndexEconomy()`; emit `EventKind::CorporationFounded` with `.robot = founder.id`. The job is not set here (Y4 does that once the room exists).
- Tests: `Businesses.AFounderPaysForItsBusiness`: a robot with enough credits founds one; its credits drop by the capital, the business holds it and has one owner. Money adds up (the economy's money invariant).
- Check: build, ctest, the quick run (nothing calls it yet; same output as before).
- Open files: `sim/include/mechapunk/sim/World.hpp` (`rg -n "SellShares|Lend|MayBorrow|Withdraw|IndexEconomy|EmployerForNewWorkplace" sim/include/mechapunk/sim/World.hpp`), `sim/src/Corporations.cpp` (a model of founding), `sim/src/Money.cpp` (`Lend`, `MayBorrow`, `Withdraw`, `Pay`), `BusinessNames.hpp`, `sim/CMakeLists.txt`.
- Y-adjusted note: NOT touched - the venue code stays in `VenueFirms.cpp`. Read decision 6 against the adjusted capital rule: a founder qualifies by resting, being debt-free and holding the capital beyond its pocket money, and the capital is the room's own (`CapitalFor`), not a flat `venueCapital` (the file's "What was built 2026-12-15" section).
- Git history: `docs/tasks/Y-businesses.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/Y-businesses.md`).

#### REQ-246 (Open): Y4 - Who opens a venue

- Status: Open (planned, dispatchable)
- Module(s): units, businesses (the step's header)
- Save change: no
- Depends on: Y3
- Do: (1) `EntityId World::OwnerForNewUnit(RoomKind kind)` in Businesses.cpp: decision 4 for `Sector::Venues`, with one `state_.random.UniformInt(1, 100)` draw for the founding chance. It founds the business when a founder wins. It returns the owner, plus the founder (or none) through an out parameter. (2) `OpenUnit` uses it for venue kinds, in place of "the chain with most venues". When a founder won, after the room is set up: the founder takes the room as its job (`workspace`, `commuteAt` planned as a hire does, keeping its `jobLevel`); it leaves its old job first, as `CloseUnit` lays a robot off (without the LostJob memory). (3) Every choice of an owner skips closed organizations (`IsOpen`).
- Tests: `Businesses.NewVenuesGoToManyOwners`: a 2000 robot city run 20 days has more venue businesses than at the start, and at least one founded by a robot who now works in it. Money adds up.
- Check: build, ctest, the quick run. Write down in this file how many businesses were founded in 6 days.
- Open files: `sim/src/Units.cpp` (`OpenUnit`), `sim/src/Businesses.cpp`, `World.hpp` (its declarations), `sim/src/Careers.cpp` (`rg -n "workspace =|jobLevel" sim/src/Careers.cpp`: how a robot is hired).
- Y-adjusted note (do not redo landed work): the venue side HAS landed in adjusted form - every newly opened venue room goes to a founder robot (REQ-185), founders expand (REQ-186), every organization-choice loop skips closed organizations (REQ-189). NOT built: decision 4's profit-based opening, decision 6's eligibility list and the `foundingPercent` draw (adjusted decision 1). What remains of Y4 is reconciling decision 4's `OwnerForNewUnit` mechanics with the built venue path (`sim/src/VenueFirms.cpp`); do not redo the landed founder flow.
- Git history: `docs/tasks/Y-businesses.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/Y-businesses.md`).

#### REQ-247 (Open): Y5 - Who builds a workplace

- Status: Open (planned, dispatchable)
- Module(s): corporations (the step's header)
- Save change: no
- Depends on: Y4
- Do: `EmployerForNewWorkplace`: when `workplacesPerCorporation` is 0 or every industry business is full, it calls decision 4 for `Sector::Industry` (through `OwnerForNewUnit`'s sector logic: split it into `OwnerFor(Sector, RoomKind)`). The old share-selling founding stays as the last fallback only when no robot can found and no business qualifies. A founder of an industry business takes a job in the new workplace when the site finishes. Until then it keeps its job: store nothing new; the construction finish step looks up `founder` of the owner and hires it into the first workspace room.
- Tests: `Businesses.RobotsFoundIndustry`: in a growing town (`TownSettings`, 300 days), at least one industry business has a robot founder.
- Check: build, ctest, `--town --days 300 --quiet`.
- Open files: `sim/src/Corporations.cpp`, `sim/src/Businesses.cpp`, `World.hpp`.
- Y-adjusted note: NOT touched - industry founders are new work.
- Git history: `docs/tasks/Y-businesses.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/Y-businesses.md`).

#### REQ-248 (Open): Y6 - Losing businesses close and are wound up

- Status: Open (planned, dispatchable)
- Module(s): businesses, settlement (the step's header)
- Save change: no
- Depends on: Y4
- Do: (1) `void World::ReviewBusinesses()`, called nightly right after `SettleEconomy`: decision 5's closing of the worst room; decision 7's winding up, using `IsUnderConstruction` for the building rule. (2) Emit a new `EventKind::BusinessClosed` (`.account` = the business, `.robot` = its founder) and count `state_.today.businessesClosed` (a new daily counter, next to `venuesClosed`). A founder who is alive remembers it (`MemoryKind::BusinessFailed`, new). (3) If the event or memory enums are saved by name, add their names where the others are listed.
- Tests: `Businesses.AnEmptyBusinessIsWoundUp`: a business whose only room is closed is wound up the next night; its loan is written off, its credits go to its owners, money adds up. `Businesses.LossesCloseTheWorstRoom`.
- Check: build, ctest, the quick run.
- Open files: `sim/src/Businesses.cpp`, `sim/src/Settlement.cpp`, `sim/src/Property.cpp` (`Bequeath`'s write-off), `sim/src/Units.cpp` (`CloseUnit`), `World.hpp`.
- Y-adjusted note (do not redo landed work): the husk mechanism HAS landed - wind-up keeps the husk (REQ-188: a wound-up firm stays in economy.organizations, closedAt set, owners cleared, credits paid out). NOT built: `ReviewBusinesses` (decision 5's closing of the worst room and decision 7's winding up in a nightly review), `EventKind::BusinessClosed`, the `businessesClosed` counter and `MemoryKind::BusinessFailed`; the decline rule is deferred (lossNights counts, but no room closes for losses yet).
- Git history: `docs/tasks/Y-businesses.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/Y-businesses.md`).

#### REQ-249 (Open): Y7 - Owner-managers stay

- Status: Open (planned, dispatchable)
- Module(s): careers (the step's header)
- Save change: no
- Depends on: Y4
- Do: a robot who is `founder` of an open business and works in a room that business owns is never moved to another job by `ReviewJobs`. Give `World` a `RunsBusiness(const Robot&)` helper, using an index built in `IndexEconomy`.
- Tests: `Businesses.OwnerManagersKeepTheirJob` over 20 days.
- Check: build, ctest, the quick run.
- Open files: `sim/src/Careers.cpp` (`ReviewJobs`, `OpeningsFor`), `Economy.hpp`.
- Y-adjusted note: NOT touched - decision 3's owner-manager rules (leaving its job at its old level, never taking another while the business is open) are not built; founders start junior (`jobLevel = 0`, adjusted decision 4).
- Git history: `docs/tasks/Y-businesses.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/Y-businesses.md`).

#### REQ-250 (Open): Y8 - Independents at the start

- Status: Open - SUPERSEDED IN PART: do not dispatch as written (see the note below)
- Module(s): founding (the step's header)
- Save change: no
- Depends on: Y4
- Do (as the file wrote it): decision 9. The chains take every third venue room of a kind (index % 3 == 0). Each other room gets `FounderFor(Venues)`, then `FoundBusiness` and the owner-manager job as in Y4, after the robots have their starting money. When nobody can afford it, the room goes to the chains as now.
- Tests: `Businesses.ACityStartsWithManyVenueOwners`: seed 1, 2000 robots, at least 20 venue businesses at the start. Re-pick seeds of seed-dependent tests by sweep.
- Check: build, ctest, the quick run.
- Open files: `sim/src/Founding.cpp` (`rg -n "Venues: up to three chains" -A 30 sim/src/Founding.cpp`), `sim/src/Businesses.cpp`.
- Y-adjusted note (do not redo landed work): decision 9's start spread HAS BEEN REPLACED - adjusted decision 3 (REQ-187): one founder per venue room at the start; every affordable room of a new city gets a random robot founder; unaffordable rooms fall back to the debt-free firm with the most spare credits, else stay empty. Decision 9's chains-for-a-third spread is NOT to be built as written; the landed start spread must not be redone. What remains of Y8: at most re-checking the start spread and its test (`Businesses.ACityStartsWithManyVenueOwners`, or the reworked VenueFirmsTests start check) against the re-plan.
- Git history: `docs/tasks/Y-businesses.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/Y-businesses.md`).

#### REQ-251 (Open): Y9 - Businesses in the inspector, statistics and chronicle

- Status: Open (planned, dispatchable)
- Module(s): inspector, statistics, chronicle (the step's header)
- Save change: no
- Depends on: Y6
- Do: the organization page shows the founder (a link), founded and closed dates, and "closed" for a wound-up business. The organization list can hide closed ones (on by default). Statistics shows businesses open and founded or closed today. The chronicle has texts for founding by a robot and for `BusinessClosed`.
- Tests: `OrganizationListsTests` for the closed filter.
- Check: build, ctest. The user looks in the game.
- Open files: the organization page (`rg -n "DrawOrganization" app`), `app/OrganizationLists.cpp`, `app/Statistics.cpp` (the economy tab), `app/ChronicleLists.cpp` (event texts).
- Y-adjusted note: NOT touched - the inspector/statistics/chronicle pages are new work.
- Git history: `docs/tasks/Y-businesses.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/Y-businesses.md`).

#### REQ-252 (Open): Y10 - Balance

- Status: Open (planned, dispatchable)
- Module(s): businesses (the step's header)
- Save change: no
- Depends on: Y5-Y8
- Do: run `--seed 1 --robots 10000 --days 40 --quiet` and `--town --days 600 --quiet`. Write down in this file the number of open businesses per sector on days 1, 10, 20 and 40, founded and closed in total, and the day-40 `economy:` line. Healthy means: open businesses neither run away (more than one per 3 venue rooms) nor die out; closings happen; money adds up. If not, tune only the four `business` settings (one at a time, written down here), never the rules.
- Tests: the runs above.
- Check: the runs above.
- Open files: the four `business` settings (if the re-plan adds the BusinessSettings group; see REQ-243's Y-adjusted note).
- Y-adjusted note: NOT touched - the balance run is new work.
- Git history: `docs/tasks/Y-businesses.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/Y-businesses.md`).

### Notes (open verifications) - Economy & Society

- B: user to check the Crime tab, the gang page and the gang colours in the game.
- C: user to check in game (the chronicle pages).
- Y (Y9): when the business pages land (inspector, statistics, chronicle), the user looks in the game.
- Y (Y10): the balance runs are the check (10000 robots/40 days and a 600-day town); the record lines get written down in the task file.

## Domain: Robots & Life

Robot behaviour and needs, body parts and injuries, walks, routes, boarding, elevators, social life, outings, items and belongings.

### Task L: Body parts (done)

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

### Task O: Routes (done)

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

### Task E: Level of detail (E2 done) (done)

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

### Task P: Items phase 1, OLD file (P0-P2c) (done)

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

### Task U: Sanitizer test build; elevator bookings after a raise (done)

(U2's REQs sit in this section; U1's open step is REQ-242 in the Testing & Tooling section.)

- File: git history: `docs/tasks/U-sanitizer-and-lifts.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/U-sanitizer-and-lifts.md`).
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

### Task Z7: A robot rests its full six hours however long the way home was (open)

- File: git history: `docs/tasks/Z-rooms-and-staged-tests.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/Z-rooms-and-staged-tests.md`).
- Status: open - task Z's last step (Z1-Z6 done 2026-12-13; task Z's staged-test REQs REQ-173..REQ-182 sit in the Testing & Tooling section).
- Notes: Z7 is a behaviour fix found during task Z's staged tests; it sits here because the rule is robot behaviour, not test methodology.

#### REQ-262 (Open): Z7 - A robot rests its full six hours however long the way home was

- Status: Open (planned, dispatchable)
- Module(s): behaviour (the step's header; `sim/src/Behaviour.cpp`)
- Save change: no
- Depends on: nothing
- Found in Z3 (2026-12-13): `World.RobotsRestBeforeEveryShift` fails on seeds 3 and 9 of 16 (it runs seed 10 until this is fixed): a robot came home 340 minutes before it left for work, not 360. `LatestHomeTick` (`sim/src/Behaviour.cpp`, end of file) sets when a robot must be home from `MaxCommuteLead`, an ESTIMATE of the trip; when the real trip home is longer (stairs in a tall tower, a full train) it arrives late and still leaves at `commuteAt`.
- Do: leave for home by the latest tick minus the trip home as the route planner would plan it NOW (`PlanRoute` from the venue), not the estimate, so the robot is home by `LatestHomeTick`; then put the test back on seed 9 and make it run seeds 1 to 16 in a loop.
- Tests: `World.RobotsRestBeforeEveryShift` - currently run on seed 10 only; after the fix it runs on seed 9 and loops seeds 1 to 16, and must pass on all of them.
- Check: build, ctest, the quick run.
- Open files: `sim/src/Behaviour.cpp` (`LatestHomeTick`, `PlanAtHome`, `MaxCommuteLead`), and where a visit decides to leave for home (`rg -n "LatestHomeTick" sim/src`).
- Git history: `docs/tasks/Z-rooms-and-staged-tests.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/Z-rooms-and-staged-tests.md`).

### Task P (stub): items (planned - paused)

- File: git history: `docs/tasks/P-items.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/P-items.md`). The completed P0-P2c work lives in the OLD deleted file (position 13, `e400599^:docs/tasks/P-items.md`); the Task P block above in this section is its record.
- Status: paused 2026-12-07, no steps to dispatch; to be planned again as items' production and distribution.

#### REQ-263 (Planned - paused): P - items (the plan to make a plan)

- Status: Planned - paused (2026-12-07; no steps to dispatch)
- Module(s): items (module `items`: `sim/include/mechapunk/sim/Items.hpp`, `sim/src/Items.cpp`); the later plan will add more (the old plan named item-uses, item-lists, and pages)
- Save change: no (planning only)
- Depends on: nothing dispatchable; the re-plan waits for the city's buildings and rooms to settle - after task S, at least S7 (done).
- What exists (P0-P2c, done - REQ-102..REQ-108, in this domain too): `sim/include/mechapunk/sim/Items.hpp`, `sim/src/Items.cpp` (module `items`): an item's kind, material, quality and place; the `items` settings group; items are saved with the city. `StockCity` stocks every new city (the v68 fixture holds about 550), and arriving robots bring theirs (`sim/src/LifeCycle.cpp`). Nothing reads them yet: they are created, saved and loaded, nothing more. Leave them in place; do not delete them as dead code.
- Decision (the user, 2026-12-07): keep the items. Do not finish the old steps P3-P13 as they stand. Items belong to a much later, larger plan: how items are produced and distributed (factories and workshops making them, transport, stores' stock, robots buying, using, wearing out and throwing them away). Robots' belongings may also become selectable then.
- Plan to make a plan (when the city's buildings and rooms have settled - after task S, at least S7, done): (1) re-read the old plan from git history and keep what still fits (validation on load, what a robot holds, venues using stock, tools, batteries, weapons, item props, pages); (2) check it against what S4-S7 changed: rooms now come from the architect's units, buildings have lots, buildings can be demolished (items in a demolished building must go somewhere); (3) design where items come from and how they move, with the user, before cutting steps.
- Pointers: the full first plan with steps P0-P13 is in git history: `git show e400599^:docs/tasks/P-items.md`; the stub itself was deleted 2026-12-21 in the migration (git history: `docs/tasks/P-items.md`; recover with `git log -- docs/tasks/P-items.md`).

### Notes (open verifications) - Robots & Life

- L: L14/L15 not seen in the game - the user checks arm/dent/tool placement; the guide's row: the figure and the robot page were not looked at.
- O: most view steps not seen - the user checks elevator rides, booked boarding and the route table; the guide's row: the elevator and train views were not looked at.
- E: E4 (compact the biggest save keys, ~40 MB at 10000 robots) and E5 (interpolate needs bars in the view) are open steps of the dropped task E; E1 and E3 moved to task J (J2-J4), which was dropped after J0 - none is dispatched from this registry until re-planned.
- P: paused - REQ-263; no steps to dispatch (the user's decision 2026-12-07).
- Z7: open - the check is in the entry (build, ctest, the quick run; `World.RobotsRestBeforeEveryShift` on seeds 1 to 16).

## Domain: View & Interface

The view (massing, interiors, robots, tracks, metro, routes), rendering (SSR, assets, sign ads), the inspector and its pages/lists/links, the building lab and its panels.

### Task A: Organizations in the inspector (done)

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

### Task S6: The inside view is the cutaway (done)

- File: HEAD:docs/tasks/S6-inside-view.md (read from committed HEAD; the working-tree copy carries uncommitted formatting edits and was NOT used); git history: `docs/tasks/S6-inside-view.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/S6-inside-view.md`).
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

### Task AD: Screen-space reflections (done)

- File: git history: `docs/tasks/AD-screen-space-reflections.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/AD-screen-space-reflections.md`).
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

### Task AG: Sign ads (done)

- File: git history: `docs/tasks/AG-sign-ads.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/AG-sign-ads.md`).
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

### Task V: venues in construction (open) - V5 (REQ-257) sits in this section

- File: git history: `docs/tasks/V-venue-construction.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/V-venue-construction.md`).
- Status: planned 2026-12-12, not started.
- Notes: the full Task V block - the SAVE-83 rebase caveat and decisions 1-7 shared by all five entries - sits in the Construction & Growth section (V2-V4, REQ-254..REQ-256, are there; V1, REQ-253, is in City & Generation). V5's entry below carries the caveat in condensed form and points there.

#### REQ-257 (Open): V5 - Venue sites in the view

- Status: Open (planned, dispatchable - after the re-plan)
- Save-83 rebase caveat: planned 2026-12-12 at save 78 (stale; X took v79-v82 (streets, land, blocks), Y's venue part took v83 - rebase on the next free version when re-planned); the guide (section 8) says V is to be re-planned now that X and Y's venue part are done, and V's decisions predate X (lots, frontages, streets, `LotFor` assumptions) and Y's venue businesses (businesses now own and run venues; `OpenUnit`/`CloseUnit` and chain ownership changed) - the Do-text below must be read against today's code. Full caveat and decisions 1-7: the Task V block's Notes in the Construction & Growth section.
- Module(s): inspector, statistics (the step's header; this is the view-side half of task V)
- Save change: no
- Depends on: V4 (REQ-256)
- Do: (1) Both `KindOf`: a Venue building reads "a venue" / "venue". (2) `ReasonOf`: `VenuesShort` reads "venues short: the city has fewer cinemas or theaters than one per {city.residentsPerVenue} robots, or its halls are packed" (pass the city settings in beside the construction ones).
- Tests: none (view text).
- Check: build, ctest; quick run byte-identical to V4's.
- Open files: `app/InspectorProject.cpp`, `app/StatisticsConstruction.cpp` (`rg -n "KindOf" -A6 app/StatisticsConstruction.cpp`).
- Notes: read the Do-text against today's code (the guide's re-plan note above).
- Git history: `docs/tasks/V-venue-construction.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/V-venue-construction.md`).

### Task W: the asset viewer (open)

- File: git history: `docs/tasks/W-asset-viewer.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/W-asset-viewer.md`).
- Status: planned 2026-12-12, not started. No save change.
- Notes (shared by the four entries REQ-258..REQ-261):
  - What and why: the building lab (`mechapunk-buildings.exe`, `app/BuildingLab.cpp`) shows one building of the kit with every option of its generation. The game's other building blocks have no such place: to see a prop, the robot figure in a pose, the metro car or one of the sculta models, you have to find it in the running city. This task turns the lab into the game's asset viewer: an Asset choice at the top of its window - Building (the lab as it is), Prop, Robot, Metro car, sculta model - and for each the asset alone on the lab's ground, under the lab's camera and light, with its generation options in the panel and a list of what it is made of. It shows assets, not the city's entities: nothing reads a save.
  - Decisions (2026-12-12): (1) One program - the lab grows the viewer; the executable keeps its name (`mechapunk-buildings.exe`, the guide and scripts name it) and its window is titled "Mechapunk lab". Building stays the first and default asset. (2) What each asset shows and lets you change - Prop: every `PropKind`, picked by name; a tint colour (the colour a `tinted` part takes; default `{0.6, 0.6, 0.65}`). Robot: `RobotFigure` with its pose (Standing, Walking, Sitting, Lying), the walking phase (0 to 2 pi, or "animate", 1 cycle a second), the accent colour, and the `FigureBody` fields: limp, left hand, right hand, a dent checkbox for each `sim::BodyPart`, shopping, parcel, baton, tool. Metro car: `CarDraws` with turned, the doors' slide (0 to `kDoorSlideMeters`, both sides), the lamps (none, head, tail), seats (0 to 30) and standing places (0 to 40), how far it has rolled (or "animate", 10 m a second), "two cars" (the second turned, 13.6 m behind, as `kCarOffsets` stand them), and a checkbox per `TrainPiece` to hide it; at night (the Light panel's daylight under 1) the lab lights its saloon lamp and head lamp beam where `CarLightsOf` puts them. sculta model: every `.obj` in `models/deco` and `models/metro` (the lab's working directory, as it loads ornaments), `*_accent` files left out of the list and drawn glowing with their model; a colour and an accent colour; its size from the mesh's bounds; the source file it is exported from (`assets/forma/<name>.forma`). (3) What it is made of: under the options, for every asset but Building, a "Parts" list: how many draws, the size of their bounding box in meters, and one line per draw - the mesh ("box" or the file name), its colour, and "glows" or "glass" when so. (4) Geometry apart from drawing: what to draw comes from a new file in the layout library, `app/AssetDraws.hpp/.cpp`: plain draws in meters (mesh path or box, colour, glow, glass, transform), with tests. The lab only turns them into batches. The ImGui panels go in `app/AssetPanels.hpp/.cpp` (lab target only, like `LabPanels.cpp`). (5) The camera: choosing an asset re-aims the orbit camera at the middle of its bounding box, at a distance of 2.5 times its largest side (at least 2 m), in world units (`kS` = 0.05 per meter). Building keeps the lab's own camera start.

#### REQ-258 (Open): W1 - A prop's parts without CityView

- Status: Open (planned, dispatchable)
- Module(s): rendering (the step's header; the guide's W row: rendering, asset-draws (new), lab-assets (new), building-lab - this step is the rendering part)
- Save change: no
- Depends on: nothing
- Do: (1) In `Props.hpp` declare `void ForEachPropPart(const PropModel& model, glm::vec3 origin, float yawDegrees, float tiltDegrees, float scale, const std::function<void(const PropPart&, const Transform&)>& part);` (include `<functional>` and `"Transform.hpp"`), with the comment of `CityView::ForEachPart`. Move the body of `CityView::ForEachPart` into `Props.cpp` unchanged; `CityView::ForEachPart` becomes a one-line call to it (keep the member, its callers stay as they are). (2) Declare `inline constexpr int kPropKinds = static_cast<int>(PropKind::Basket) + 1;` after the enum and `[[nodiscard]] const char* PropKindName(PropKind kind);` - the enumerator's name in lower case words ("ceiling lamp", "car lift"), one `case` per kind, `""` for none. (3) `[[nodiscard]] const char* PoseName(Pose pose);` - "standing", "walking", "sitting", "lying".
- Tests: in `tests/FigureTests.cpp`: `Props.EveryKindHasANameAndParts` - for every kind below `kPropKinds`, the name is not empty and unique, and `Prop(kind)` has at least one part. `Props.ForEachPropPartMatchesThePivots` - a one-part model with `pivot {0,1,0}`, `base {0,0.5,0}`, `angleX` 90 gives a transform whose position is `{0, 1, 0.5}` (within 1e-5) at origin 0, yaw 0, tilt 0, scale 1.
- Check: build, ctest.
- Open files: `app/Props.hpp`, `app/Props.cpp` (only `rg -n "^[A-Za-z].*\\(|kKinds|switch \\(kind\\)" app/Props.cpp` and the `Prop(` function), and in `app/CityInteriors.cpp` only `CityView::ForEachPart` (`rg -n "void CityView::ForEachPart" -A 20 app/CityInteriors.cpp`); `app/CityView.hpp` only by `rg -n "ForEachPart" app/CityView.hpp`.
- Git history: `docs/tasks/W-asset-viewer.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/W-asset-viewer.md`).

#### REQ-259 (Open): W2 - What an asset draws

- Status: Open (planned, dispatchable)
- Module(s): asset-draws (new; the step's header)
- Save change: no
- Depends on: W1
- Do (1): new `app/AssetDraws.hpp`, namespace `mechapunk` - the interface to carry:

```cpp
// One thing to draw of an asset, in meters: a unit box (mesh empty) or the
// OBJ at `mesh` (a path under the working directory, "models/...").
struct AssetDraw {
    std::string mesh;
    glm::vec3 color{1.0F};
    glm::vec3 glow{0.0F};  // Black for none.
    bool glass{false};
    Transform transform;
};
struct RobotLook {
    Pose pose{Pose::Standing};
    float phase{0.0F};
    glm::vec3 accent{0.9F, 0.5F, 0.1F};
    FigureBody body;
};
struct CarLook {
    bool turned{false};
    float slide{0.0F};
    CarLamps lamps{CarLamps::Head};
    std::uint32_t seats{16};
    std::uint32_t standing{24};
    float rolled{0.0F};
    bool twoCars{false};
    std::array<bool, kTrainPieces> hidden{};
};
[[nodiscard]] std::vector<AssetDraw> PropDraws(PropKind kind, glm::vec3 tint);
[[nodiscard]] std::vector<AssetDraw> RobotDraws(const RobotLook& look);
[[nodiscard]] std::vector<AssetDraw> CarAssetDraws(const CarLook& look);
// A sculta model and, when `accent` is not empty, its lit parts glowing.
[[nodiscard]] std::vector<AssetDraw> ModelDraws(const std::string& mesh, const std::string& accent,
                                                glm::vec3 color, glm::vec3 accentColor);
// The box round the draws, in meters; unit boxes by their transform, a
// mesh draw by its position and scale only (the lab widens it by the
// mesh's bounds).
struct AssetBounds { glm::vec3 minimum{0.0F}; glm::vec3 maximum{0.0F}; };
[[nodiscard]] AssetBounds BoundsOf(const std::vector<AssetDraw>& draws);
```

- Do (2): `app/AssetDraws.cpp`: `PropDraws`: `ForEachPropPart(Prop(kind), {0,0,0}, 0, 0, 1, ...)`; colour `tint` for a `tinted` part, else `part.color`; glow = colour times 3 for a `glows` part; `glass` from the part. `RobotDraws`: the same over `RobotFigure(look.pose, look.phase, look.accent, look.body)` with tint `look.accent`. `CarAssetDraws`: `CarDraws({0,0,0}, {0,0,1}, look.turned, look.slide, look.slide, look.lamps, look.seats, look.standing, 1.0F, look.rolled)`; with `twoCars`, also the second car at `{0, 0, kCarOffsets[0] - kCarOffsets[1]}` (-13.6 m), turned the other way, lamps `Tail` when the first has `Head` and none otherwise; each draw: mesh `"models/metro/" + TrainPieceName(piece) + ".obj"`, colour, glow and glass from `TrainPieceLookOf`; pieces with `hidden` set are left out; use the literal 13.6 with a comment naming `kCarOffsets` (CityViewInternal.hpp is the view's private header). `ModelDraws`: one draw of `mesh` (identity transform, scale 1) in `color`, and when `accent` is set one of `accent` in `accentColor` with glow `accentColor * 2`. `BoundsOf`: a unit box's draw spans x and z `position +- scale / 2` and y `position.y` to `position.y + scale.y` (the cube's base sits on its position, as the city draws boxes); rotation is ignored (a box's rotated corners stay within its widest side times 1.42, so widen x and z by `max(scale) * 0.21` when any rotation is not zero).
- Do (3): add both files to `mechapunk_layout` in the root `CMakeLists.txt`.
- Do (4): `docs/MODULES.md`: a module "asset-draws" (`AssetDraws.hpp`, `AssetDraws.cpp`, `Props.hpp`, `TrainLook.hpp`, `AssetDrawsTests.cpp`) and lines for the files in the file table; the same module in `scripts/context_budget.py`.
- Tests: new `tests/AssetDrawsTests.cpp` (add to `layout_tests`): `AssetDraws.EveryPropDrawsWithinAFewMeters` - every kind gives draws, all boxes, and `BoundsOf` lies within x, z +-4 m and y -0.1 to 7 m. `AssetDraws.ALostHandIsNotDrawn` - `RobotDraws` with `body.leftHand = false` gives fewer draws than with both hands. `AssetDraws.TheCarDrawsItsWheelsAndHidesWhatIsHidden` - four draws of "models/metro/metro_wheelset.obj"; with `hidden` set for `Wheels` none; `twoCars` doubles the body draws and puts the second car's middle 13.6 m behind. `AssetDraws.AModelDrawsItsAccentGlowing` - two draws, the second with a glow.
- Check: build, ctest (ContextBudget passes).
- Open files: `app/Props.hpp`, `app/TrainLook.hpp`, `app/CityViewInternal.hpp` only by `rg -n "kCarOffsets" app/CityViewInternal.hpp`, `external/NEE/include/Transform.hpp`, the root `CMakeLists.txt` (the `mechapunk_layout` list), `tests/CMakeLists.txt` (the `layout_tests` list); the module tables only by `rg -n "metro-look" docs/MODULES.md scripts/context_budget.py` (add beside those lines).
- Git history: `docs/tasks/W-asset-viewer.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/W-asset-viewer.md`).

#### REQ-260 (Open): W3 - The asset panels

- Status: Open (planned, dispatchable)
- Module(s): lab-assets (new; the step's header)
- Save change: no
- Depends on: W2
- Do: new `app/AssetPanels.hpp/.cpp` (add the .cpp to `mechapunk-buildings` beside `LabPanels.cpp`), each function drawing ImGui widgets and true when a value changed: (1) `bool PropPanel(PropKind& kind, glm::vec3& tint);` - a combo of `PropKindName` for every kind, a `ColorEdit3` "tint". (2) `bool RobotPanel(RobotLook& look, bool& animate);` - a combo of `PoseName`; a `SliderFloat` "phase" 0 to 6.2832, disabled while "animate" is checked; `ColorEdit3` "accent"; checkboxes for limp, left hand, right hand, shopping, parcel, baton, tool; a checkbox per body part setting its bit in `dents` (bit = the part's number), named "head", "torso", "left hand", "right hand", "legs". (3) `bool CarPanel(CarLook& look, bool& animate);` - checkboxes "turned" and "two cars"; `SliderFloat` "doors open" 0 to `kDoorSlideMeters`; a combo "lamps" (none, head, tail); `SliderInt` "seats" 0 to 30 and "standing" 0 to 40; `SliderFloat` "rolled (m)" 0 to 50, disabled while "animate" is checked; under a "Pieces" tree node a checkbox per `TrainPiece`, named by `TrainPieceName`, checked = shown. (4) `bool ModelPanel(const std::vector<std::string>& names, int& chosen, glm::vec3& color, glm::vec3& accentColor);` - a combo over `names` (with a text filter above it: `InputText` "filter", case-insensitive substring) and the two `ColorEdit3`s. (5) `void PartsList(const std::vector<AssetDraw>& draws, glm::vec3 size);` - the "Parts" list of decision 3 (count, size "%.2f x %.2f x %.2f m", then a line per draw in a child region 240 px high). (6) `docs/MODULES.md` and `scripts/context_budget.py`: a module "lab-assets" (`AssetDraws.hpp`, `AssetPanels.hpp`, `AssetPanels.cpp`, `LabPanels.hpp`).
- Tests: none (ImGui widgets); it builds with the lab.
- Check: build, ctest.
- Open files: `app/AssetDraws.hpp`, `app/LabPanels.hpp`, `app/LabPanels.cpp` (the ImGui style the lab's panels use), `app/Props.hpp`, `app/TrainLook.hpp`, `sim/include/mechapunk/sim/Body.hpp` only by `rg -n "enum class BodyPart" sim/include/mechapunk/sim/Body.hpp` (Head, Torso, LeftHand, RightHand, Legs; it has no name function); the root `CMakeLists.txt` (the `mechapunk-buildings` list); the module tables by `rg -n "lab-panels" docs/MODULES.md scripts/context_budget.py`.
- Git history: `docs/tasks/W-asset-viewer.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/W-asset-viewer.md`).

#### REQ-261 (Open): W4 - The lab shows every asset

- Status: Open (planned, dispatchable)
- Module(s): building-lab (the step's header)
- Save change: no
- Depends on: W3
- Do: (1) `enum class Asset { Building, Prop, Robot, MetroCar, Model };` and a member `asset_` (Building). At the top of the window (renamed from "Building generator" to "Lab"), a combo "asset" with "building", "prop", "robot", "metro car", "sculta model". Building shows the panels as today; any other shows its panel (W3) and `PartsList`, then the Light panel (keep that one for every asset). Changing the asset sets `dirty_` and re-aims the camera (decision 5) once the new draws are made: `camera_ = OrbitCamera(middle * kS, std::max(2.0F, 2.5F * largest) * kS);`. (2) State for each asset: `PropKind propKind_{PropKind::Bed}`, `vec3 tint_`, `RobotLook robot_`, `bool robotAnimate_{false}`, `CarLook car_`, `bool carAnimate_{false}`, `std::vector<std::string> modelNames_`, `int model_{0}`, the two model colours. `modelNames_` is filled once, the first time Model is chosen, from `std::filesystem::directory_iterator` over "models/deco" and "models/metro" (entries "deco/<name>" and "metro/<name>", sorted, `_accent` files left out); the draw's mesh is "models/" + entry + ".obj", its accent the "_accent.obj" next to it when `std::filesystem::exists`. Under the panel, the line "from assets/forma/<name>.forma". (3) `Regenerate` for any asset but Building: the asset's draws (W2), turned into batches the way it groups pieces today - by mesh and material (`palette.Get(color)`, or `GetGlowing(color, glow)` when the glow is not black); each transform's position and scale times `kS`. Meshes come from a cache `std::map<std::string, std::unique_ptr<Mesh>> meshes_`, loaded with `std::make_unique<Mesh>(gsl_lite::not_null{renderer_.Assets().ground}, path)` as `LoadOrnaments` does; one that fails to load is warned about once and left out. Glass draws go to `queue_.SubmitTransparentMesh` in `Render` with opacity 0.35 (keep them in their own list, not in `batches_`). The bounds for the camera and `PartsList`: `BoundsOf` widened by each mesh draw's `Mesh::GetBounds()` scaled by its transform. The tile grid stays (a 20 m square round the origin when the asset is not Building); the lot's street is drawn only for Building. (4) Animation: while "animate" is checked, each frame adds the frame's seconds (`glfwGetTime` difference) times 2 pi to `robot_.phase` (wrapped at 2 pi) or times 10 to `car_.rolled` (wrapped at 1000), and sets `dirty_`. (5) Night for the car: in the constructor add one `PointLight` (power 0.009, as the city's lamps) and one `SpotLight` (cutoff 14 degrees) far under the ground. In `Render`, for Metro car with daylight under 1, put them where `CarLightsOf({0,0,0}, {0,0,1}, car_.turned, kS)` says (the spot only with lamps Head), colours `{1.0, 0.8, 0.55}` and `{1.1, 1.05, 0.95}` times `1 - daylight`; otherwise back under the ground with colour 0 (a spot by its target equal to its position, as the street lamps by day). (6) The window title becomes "Mechapunk lab". The guide's lab paragraph: the lab shows a building of the kit or any asset - a prop, the robot figure, the metro car, a sculta model - with its generation options.
- Tests: none new (the draws are tested in W2).
- Check: build, ctest. Run `mechapunk-buildings.exe` from `build/build/Release` only if the user says the machine is free; otherwise say in the Outcome that the viewer was not looked at.
- Open files: `app/BuildingLab.cpp`, `app/AssetDraws.hpp`, `app/AssetPanels.hpp`, `app/OrbitCamera.hpp`, `app/TrainLook.hpp`, `external/NEE/include/Mesh.hpp` (`GetBounds`); the guide only by `rg -n "The building lab" -A 4 docs/IMPLEMENTATION_GUIDE.md`.
- Git history: `docs/tasks/W-asset-viewer.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/W-asset-viewer.md`).

### Notes (open verifications) - View & Interface

- A: user to check in game (the inspector's pages, links and lists - the task's last Done-when item).
- S6: user has not yet looked at the cutaway; look at the workplaces' ground floors first (known soft spot: a room without a valid saved unit gets the next free one in room order, which after kind changes can put a robot in the next unit).
- AD: user to check in the game with the City panel's "Force rain" aid (SSR, wet streets, glass and metal).
- AE: user to check the weather in the game (noir rain; the rules live in City & Generation - REQ-207..REQ-209; checked with AD's aid).
- AF: user to check the glass roofs in the game (also listed in Metro & Transit's notes).
- AG: user to check in the game (every sign kind wears a poster in its own shape; the hospital's cross stays neon; a poster glows at night and wets in the rain; the same building wears the same ads every session).

## Domain: Testing & Tooling

Staged test worlds, population and functional test methodology, the sanitized test build, the context budget, repo scripts and tools.

### Task Z: No empty buildings; staged tests (done)

(Z1-Z6's REQs sit in this section; Z7's open step is REQ-262 in the Robots & Life section.)

- File: git history: `docs/tasks/Z-rooms-and-staged-tests.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/Z-rooms-and-staged-tests.md`).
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

### Task U1: A sanitized test build (build, tests) (open)

- File: git history: `docs/tasks/U-sanitizer-and-lifts.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/U-sanitizer-and-lifts.md`).
- Status: open - task U's sanitized-build step (U2 is done; its REQ-160..REQ-162 sit in the Robots & Life section; the bad_alloc fix dce0773 landed 2026-12-11, before the task's steps).
- Notes: context - the task was started 2026-12-11 after a play-test crash: `Simulation failed: std::bad_alloc` a few seconds into a new town at the top speed (x1000000), not reproducible after. Static reading found the cause most likely: `ElevatorBookings` sized a pass's floor masks at its first booking, and `Construction.cpp` raising the building let later rides read and write past them (heap corruption). Fixed in dce0773 with a test (`Elevators.APassBookedBeforeARaiseServesTheNewFloors`). The user's order was S, then T, then this (both done).

#### REQ-242 (Open): U1 - A sanitized test build (build, tests)

- Status: Open (planned, dispatchable)
- Module(s): build, tests (the task's step header) - process, not sim code
- Save change: no
- Depends on: nothing (the user's order - S, then T, then this - is satisfied)
- Toolchain facts: the toolchain is llvm-mingw, MSVCRT variant: it has no AddressSanitizer runtime (only UCRT llvm-mingw or clang-cl with MSVC has one). What it has, and what this step uses: libc++ hardened mode (every `vector[i]` checked, traps on the first out-of-range index) and UBSan.
- Configure, build and ctest (from the repo root, Git Bash; `LLVM` is the llvm-mingw folder `CMAKE_CXX_COMPILER` in build/build/Release/CMakeCache.txt points into):

```
cmake -S . -B build/sanitize -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=$PWD/build/build/Release/generators/conan_toolchain.cmake \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=$LLVM/bin/clang++.exe \
  -DCMAKE_C_COMPILER=$LLVM/bin/clang.exe \
  "-DCMAKE_CXX_FLAGS=-m64 -stdlib=libc++ -g -D_LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_DEBUG -fsanitize=undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer" \
  -DCMAKE_EXE_LINKER_FLAGS=-fsanitize=undefined
cmake --build build/sanitize --target sim_tests layout_tests mechapunk-sim
ctest --test-dir build/sanitize -j 8 --output-on-failure
```

- To do: (1) Run the suite; fix every trap or `runtime error` it finds (each its own commit with a test), or record why it is a false alarm. (2) Run the crash's case: `build/sanitize/mechapunk-sim.exe --town --days 4000 --quiet` (a town fast-forwarded for years; the plain build did 60 days fine, a 4000-day run was stopped unfinished). (3) Make it one command: a CMake preset or `scripts/sanitize.sh`, and a line in IMPLEMENTATION_GUIDE.md section 2 (when to run it: sim containers, bookings, anything indexed by floor, line or station).
- Check: the sanitized ctest passes; the 4000-day town finishes.
- State 2026-12-11: `build/sanitize` was configured with the commands above and `sim_tests` built; with the old `Elevators.cpp` the raise test trapped at `vector.h:414: libc++ Hardening assertion __n < size() failed`, so the build catches the bug class. The whole suite had not run sanitized yet (the session ended).
- State 2026-12-12: the sanitized ctest ran (438 tests, about 85 s; build about 2 min). One trap, in test code: World.RobotsGoOutAgain... read the null robot of an event about no robot - fixed in c886247. Now all pass. The 4000-day town reached day 1694 in about 25 min (it slows as the town grows to 4000 robots), no trap, memory flat near 40 MB from day 1340 on; then the machine crashed (BSOD, not the game). Still open: the full 4000-day run (expect well over an hour; send the output to a file, --quiet prints only the daily reports) and the one-command script.
- Open files: the build configuration (a CMake preset or `scripts/sanitize.sh`), `docs/IMPLEMENTATION_GUIDE.md` section 2 (the when-to-run line); the suite itself: `sim_tests`, `layout_tests`, `mechapunk-sim`.
- Git history: `docs/tasks/U-sanitizer-and-lifts.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/U-sanitizer-and-lifts.md`).

### Notes (open verifications) - Testing & Tooling

- Z: the functional gaps measured 2026-12-13 - "every class of home" 13/20 (no penthouse on seeds 6, 7, 9, 13, 14, 18, 19) stands; "three metro lines in 15 days" (2/20) and the grid claim were later fixed by task AA (REQ-194: the claim passes on all 20 seeds); homes match plans 20/20 and beds 20/20 held. The construction module was at 24965 of 25000 during task Z - split before adding (AI1's ConstructionSites.cpp move gave it room).
- U1: open - the check is in the entry (the sanitized ctest passes; the 4000-day town finishes).

## Domain: Shell & Delivery

The game's shell: startup, loading screen, main menu, updater and releases, save and UI settings paths (%LOCALAPPDATA%), the game window and its keys.

### Task AB: A loading screen (done)

- File: git history: `docs/tasks/AB-loading-screen.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/AB-loading-screen.md`).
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

### Task AC: The loading screen turns (done)

- File: git history: `docs/tasks/AC-loading-turns.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/AC-loading-turns.md`).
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

### Task AH: Async asset loading at boot (done)

- File: git history: `docs/tasks/AH-async-loading.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/AH-async-loading.md`).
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

### Task AJ: Delivery: the game updates itself (done)

- File: git history: `docs/tasks/AJ-delivery-and-updates.md` (deleted 2026-12-21; recover with `git log -- docs/tasks/AJ-delivery-and-updates.md`).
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

### Notes (open verifications) - Shell & Delivery

- AB: user to check the loading screen in the game (a black window with the status of each step while the world loads, then "Preparing the game ..." until the first frame).
- AC: user to check the loading screen in the game (the spinner turns under the status while the world loads on a worker thread).
- AH: user to check the boot in the game (the screen turns through the asset loads and the renderer's GL steps with their labels, then the city appears when they are done).
- AJ: the first real release is the user's call - AJ4/AJ5's end-to-end check rides on it.
- AJ: decision 13's out-of-scope list stays out of scope: delta patching, code signing, Linux and macOS bundles, beta channels, winget manifests, an automatic relaunch after the apply, save slots, and moving the F12 screenshots.
- AJ: single-instance is a door of its own (decision 20: two games from one install still race - the updater waits for the pid that spawned it, and a sibling's mapped files still block the mirror).
