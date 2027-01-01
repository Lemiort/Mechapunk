# Mechapunk implementation guide

How to continue the game without earlier conversations. Written for models
with a small context (about 57k tokens): everything is split so one step of
one task needs only this guide, one feature file of `docs/requirements/`
and one module.

State as of 2027-01-01: save version 104, game version 0.104.0, 1,189 tests
passing (`sim_tests`, `layout_tests` and `ContextBudget`; ctest counts them
individually, the slowest is a settings sweep of about a minute).

## 1. How to work with a small context

1. Read this guide (about 5k tokens).
2. Pick the next open requirement from section 8 and read its entry under
   `docs/requirements/`, the requirements registry (the sole source of
   requirements; constitution Gate 3). NEVER dump every feature file into
   your context: the index `docs/REQUIREMENTS.md` maps each feature to its
   file; read that one feature file, or grep the single entry with
   `rg -n "REQ-242" docs/requirements`. Each open requirement names the
   module to open and ends in one commit.
3. Open only the files of that step's module, as listed in
   `docs/MODULES.md`. Do not read other big files whole: find a function
   with `rg -n "FunctionName" sim app` and read just those lines.
4. Do one step, build, run the checks the step names (section 2 says which
   check fits which change), commit, push. Then start
   the next step fresh: the commit and the registry entry carry everything
   over. Tick the requirement in `docs/requirements/` (mark its entry
   done) in the same commit.
5. If a step does not fit (a compile error leads into a third module, say),
   stop, commit what builds, and split the step in its registry entry.
6. **Dispatching steps to several models at once:** run `git pull` before
   starting a step and again before pushing. Two steps with a save change
   must never run at the same time: both would take the same next save
   version. Steps name their **Depends on**; never start a step before those
   are ticked. The open tasks and their order are in section 8.
7. **Recipe: making room** when a step would push a module over 25k (the
   step says so, or `ContextBudget` fails): move whole functions, by topic,
   into a new file. Add the file to `sim/CMakeLists.txt` (or the root
   `CMakeLists.txt` for `app/`, `tests/CMakeLists.txt` for tests), to a module in
   `scripts/context_budget.py` (a new module, if the old one is still full),
   and regenerate the table in `docs/MODULES.md` with
   `python scripts/context_budget.py --markdown`. It is a pure move: the seed 7
   headless log and save must stay byte for byte identical (section 2). Step
   I1a of task I is the example (its file is in git history:
   `git log -- docs/tasks/I-architecture.md`). Commit the move on
   its own, before the step's change.

Never paste whole files into your context to "have a look": that is how a
small context runs out. Never refactor outside the step.

## 2. Build, run, check

Windows, LLVM-MinGW clang, Conan, CMake. From the repo root:

```bash
conan install . --output-folder=build --build=missing --build=editable -pr:a mingw   # once
cmake --build build/build/Release                                                    # everything
cmake --build build/build/Release --target sim_tests mechapunk-sim                   # sim only, faster
ctest --test-dir build/build/Release -j 8 -LE "functional|gl"                       # the quick check: unit tests, 8 at a time (about 60 s)
ctest --test-dir build/build/Release -L gl                                           # the start of a game in a hidden window (about 15 s); needs a graphics card, so not in CI
ctest --test-dir build/build/Release -L functional                                   # claims about whole cities on seeds 1-20 (about 40 s)
build/build/Release/tests/sim_tests.exe --gtest_brief=1 --gtest_filter=Economy.*     # some tests
python scripts/context_budget.py                                                     # module sizes
python scripts/trace_report.py --check                                               # the trace report is current
python scripts/coverage.py                                                           # which lines the tests run, against the floors (about 3 min)
python scripts/speed_check.py                                                        # fps, simulation speed and memory against the limits (about 2 min)
```

- **Two kinds of test.** Unit tests (`sim_tests`, `layout_tests`) check a
  rule on a staged scene (`tests/Staged.hpp`) or a pure function and hold on
  every seed. Functional tests (`tests/functional`, label `functional`)
  check claims about whole generated cities across seeds 1 to 20; each claim
  states how many seeds it must hold on and lists every seed it fails on
  (`tests/functional/CityHousingClaims.cpp` is the example: `ExpectHoldsOn`
  runs each claim on the sweep of `kSeeds` = 20 seeds, and all of them must
  hold). Never pick a seed to make a test pass.
- The build tree is `build/build/Release`. A running `mechapunk.exe` or
  `mechapunk-sim.exe` locks its exe and the link fails with "Permission
  denied": stop it first.
- **Which check for which change.** Run the check that fits the change, not
  the biggest one there is:

  | Change | Check |
  | --- | --- |
  | View, interface, tools, docs (`app/`, `tools/`, `docs/`) | build, ctest. No headless run: it does not run that code. The user looks in the game. |
  | Pure move of code (a split, a rename) | build, ctest, and the seed 7 replay below, byte for byte. |
  | A simulation rule (`sim/`) | build, ctest, a test of the rule, and the quick run: `build/build/Release/mechapunk-sim.exe --seed 1 --robots 2000 --days 6 --quiet` (about 2 s). |
  | City generation or growth (what the generator lays out, the metro planner, construction) | the above, plus the functional claims: `ctest -L functional`. |
  | The long-run balance of the economy, crime or growth (prices, wages, rates, who gets built) | the above, plus the long run the step asks for: `--seed 1 --robots 10000 --days 40 --quiet` (4 to 7 minutes) or `--town --days N --quiet`. |
  | Speed | build, ctest, the same city byte for byte (`specs/003-simulation-speed/contracts/same-city.md`), and "Measuring speed" below. |

  The long run is not a stress test and not a routine check: it answers
  whether a balance holds after weeks (do wages drift, does crime settle). A
  step that needs it says so in its **Check** line, with the numbers to
  write down; do not add it to other steps. Run it in the background and
  read its output file.
- **Quality limits.** `docs/requirements/quality.md` (REQ-298 to REQ-301) says
  how many lines the tests must run, how long a picture and a game minute may
  take and how much memory a city may use; the numbers stand in
  `scripts/quality_limits.json`. Run `scripts/coverage.py` after adding code
  or removing tests, and `scripts/speed_check.py` after changing what is drawn
  each picture or simulated each minute, with nothing else running. Both end
  with 1 when a limit is broken. Making a limit looser is the user's decision.
- **Measuring speed.** `mechapunk-sim ... --quiet --speed` reports on standard
  error how long ordinary minutes, talks (every ten minutes), half hours (when
  shifts end) and midnights took, and the peak memory
  (`specs/003-simulation-speed/contracts/speed-report.md`). The four cases:
  `--seed 1 --robots 10000 --days 3`; `--load` of that city's save at day 3 with
  `--days 3` (by then lines have gained trains); `--seed 1 --robots 30000
  --days 1`; and `--load` of a town grown with `--seed 1 --town --days 1000`
  with `--days 7`. Run the build before and the build after in turn, three times
  each, with nothing else running, and record the best of each in
  `docs/requirements/simulation-speed.md`. ctest never checks a time: it checks
  answers and the amount of work.
- The headless runner prints, each day, walks, visits, careers, metro and
  weather, then `economy:`, `wealth:`, `city hall:`, `homes:` and `crime:`
  lines. **Money adds up** when every `economy:` line has `money` equal to
  `in all` minus `destroyed`.
  `--all` prints every event, `--minutes N --save FILE` writes a save. Never
  print a whole `--all` log into your context: grep it.
- A pure move of code (a split, a rename of a file) must not change
  anything: run `--seed 7 --robots 2000 --days 6 --all --save X.json`
  before and after and compare both files byte for byte, ignoring the last
  two lines of the log (timing and save path).
- The game: `mechapunk.exe --save FILE` continues a save; `--new --save FILE`
  starts a city; `--seed`, `--robots`, `--follow ROBOT_ID`; `--town` starts a seed
  town that grows (30 robots, `sim::TownSettings`; the runner takes it too). Keys: 1-5 speed,
  Space pause, T statistics, F follow, Q/E floors, F12 screenshot.
  **Start it with the working directory `build/build/Release`**: it opens
  `fonts/Roboto-Medium.ttf` and the engine's `shaders/`, `models/` and
  `textures/` by a path relative to the working directory (CMake copies them
  next to the exe) and writes `shader-cache/` there; the ui ini, the save and
  the log live under the user's data directory (`%LOCALAPPDATA%\Mechapunk`,
  `UserData.hpp`) - the log (`mechapunk.log`, rotating) is where the update's
  spawn and the game's errors leave their trace; from the repo root it finds
  no font and no shaders, and `--save FILE` names a file in the working
  directory. `tools/drive-game.ps1` starts it that
  way, with `-WorkingDirectory build/build/Release`. The headless runner needs
  no assets, so the `mechapunk-sim.exe` commands above do run from the repo
  root.
- The object viewer, `mechapunk-buildings.exe`, shows one object of the game
  at a time, without a city: buildings (with every parameter of their
  generation, where building shapes are tried before the game uses them),
  furniture, building parts, street and metro things, robots put together part
  by part, their parts and clothes, in their states and levels of detail.
  It draws them with the game's own code (`ObjectDraws`, `MetroDraws`,
  `RobotLook`), so what changes in how the game draws a thing belongs there.
  `--object <name>` opens one; `--pictures <folder>` saves every object and
  level in a hidden window and fails when one draws nothing. It is in the
  download, without a menu entry (`specs/006-object-viewer/`).
- **Model files are made with sculta** (`D:\Projects\sculta`, a headless
  modeling engine; `sculta.exe` and `sculta-mcp.exe` in its
  `target/release`, the MCP server `sculta` in Claude Code). It is for props
  and parts that are meshes (task P's step P9: `models/props/<name>.obj`),
  and for the ornaments the building kit puts on its buildings
  (`assets/forma/<name>.forma` to `assets/models/deco/<name>.obj`; those are
  written straight in the game's axes, Y up and front +z, as a wall relief
  is easiest drawn with `extrude2d` in the xy plane). The buildings
  themselves the building kit makes in code. sculta is Z up (right-handed)
  and in meters; the game is Y up, base on y = 0, front +z. Build the part with
  its base on z = 0 and its front toward **-y**, and end with
  `rot(-90, 0, 0)`: sculta's z becomes the game's y and -y its +z (checked
  2026-12-06 on an `.obj` export, which keeps sculta's axes as they are).
  Example: `printf 'cup = cyl(0.04, 0.09) | align_z0(0) | rot(-90, 0, 0)\n' |
  sculta.exe eval --out cup.obj --render cup.png -`. Exports are checked
  watertight (`--strict`, the default; never pass `--no-strict`); look at the
  `--render` PNG before using a model. `sculta spec` lists every operation.
- **Newer props are made in Blender** by a script without a window:
  `blender -b --factory-startup --python art/props/make_props.py -- [--preview DIR] [names]`
  writes `assets/models/deco/<name>.obj` and its `_soft`, `_dark` and `_accent`
  parts; look at the preview before using a model (REQ-350).
- **Do not drive or screenshot the game window unless the user says the
  machine is free.** `tools/drive-game.ps1` activates the window and clicks
  can land in other applications; a screen capture may show the user's
  private windows. Interface work is checked by unit tests of the data it
  shows, by building, and by the user in the game.
- Floor plans can be checked without the game: a throwaway GoogleTest that
  calls `mechapunk::ReplanInterior(building, {})` and
  `mechapunk::RoomsOfFloor(building, replan, floor)` and dumps the read's
  pieces and the rooms' spots as JSON, drawn with Python and Pillow (`python -I`). Remove the
  throwaway test afterwards.

## 3. Rules that must never break

1. **Determinism.** The same `WorldState` and the same `SimSettings` give the
   same future on every machine. Settings (`sim/include/mechapunk/sim/Settings.hpp`)
   are the knobs of the simulation (239 of them: crime, construction,
   behaviour, careers, the city's layout, money, population, social life,
   venues, items' stock; defaults = the game's values; `mechapunk-sim --list-settings`) - passed with the seed to
   `World::Generate` (`WorldParams::settings`) or to `World::FromState`, set
   in a test with `ApplySetting` or `World::SetSettings`, and on the command
   line with `mechapunk-sim --set crime.robberyPercent=100`. They are **saved**
   with the city (`WorldState::settings`, since save version 28), checked on load
   by `ValidateSettings`, and `--load` keeps them unless `--set` changes one. A new
   tunable number goes into `SimSettings` and its table in `Settings.cpp`,
   not into a `constexpr` in a source file. All simulation randomness comes from `state_.random` (a saved
   `Pcg32`) or `Pcg32::FromSeed(seed, stream)` with a fixed stream during
   generation. Robots act in id order. Never let the iteration order of an
   `unordered_map`/`unordered_set` decide an outcome or a random draw:
   iterate vectors, sorted maps or `state_.robots`, or sort first.
2. **Money adds up.** Credits move only with `World::Pay`, `PayOrBorrow`,
   `PayBill`, `Sell`, `Lend`, `Withdraw` (all in `Money.cpp`); money is
   created or destroyed only by `World::ChangeMoney`, which logs an
   `Emission`. `ValidateEconomy` checks robots' and organizations'
   credits plus the supply market equal `created - destroyed`. Savings are
   not money: `Robot::savings` is what the bank owes. In tests change
   credits only with `sim::SetCredits`.
3. **Saves of the current version load.** Any change to `WorldState` or a
   type inside it (a field, an enum value) is a save format change. Saves of
   versions before `kOldestSupportedSaveVersion` (`Save.hpp`) are **not
   supported**: their migrations, fixtures and tests were removed, so the
   game refuses them with a plain message. For a format change:
   1. Bump `kCurrentSaveVersion` and `kGameVersion` in `Save.hpp`.
   2. Either raise `kOldestSupportedSaveVersion` to the new version (old
      saves stop loading; no migration), or keep the previous version
      loading: add a `Migration` to the `kMigrations` table in `Save.cpp`
      (empty now) that edits the untyped JSON and never calls game code.
      Reading uses `error_on_missing_keys`, so **every new key must be
      added** to the old save's JSON. Where a new field goes depends on its
      type:

      | New field in | JSON paths to add it to |
      | --- | --- |
      | `Robot` | every `world.robots[i]` |
      | `WorldState` | `world` |
      | `Economy` | `world.economy` |
      | `Project` | every `world.projects[i]` |
      | `DayCounters` | `world.today` and every `world.history[i].counted` |
      | `DailyStats` | every `world.history[i]` |
      | `Books` | every `world.economy.organizations[i].today` and `.yesterday` |

      A migration kept for a supported version is frozen once released.
   3. New enum values get a name in the `glz::meta` specializations at the
      top of `Save.cpp`.
   4. New fixture: `mechapunk-sim --seed 11 --robots 100 --minutes 28440
      --save tests/fixtures/saves/vN-city.json`, plus a row and a sentence
      in `tests/fixtures/saves/README.md`; delete the fixture of a version
      that is no longer supported.
   5. In `tests/SaveFixtureTests.cpp`, point
      `CurrentVersionFixtureLoadsAndRoundTrips` at the new fixture (check
      the new data); a migration kept for the previous version gets its own
      `VersionN-1FixtureMigratesAndRuns`.
   **Recipe: adding a setting** (a tunable number; most new rules need one):
   1. Add the field with its default and a comment to its group's struct in
      `sim/include/mechapunk/sim/Settings.hpp` (`std::int64_t name{default};`).
      A new group needs a struct, a member of `SimSettings` and
      `operator==` like the others.
   2. Add `MECHAPUNK_SETTING(group, name, minimum, maximum),` to `kEntries` in
      `sim/src/Settings.cpp`. A range must never let the simulation divide by
      zero, loop forever or draw from an empty range. A `minX`/`maxX` pair
      also gets a line in `kPairs`.
   3. Read it as `state_.settings.group.name` (a `World` member) or through
      `CityParams::city` (generation), cast to the type the code needs. Free
      functions get the value as a parameter; never use a global.
   4. It is saved state: bump the version, and the migration writes the
      default into `world.settings.group.name` (and creates `world.settings.group`
      for a new group). Then a new fixture and the two fixture tests, as above.
   5. `Settings.EverySettingAtItsLimitsKeepsTheCityRunning` then runs it at both
      ends of its range. If it fails, narrow the range; never skip the test.
4. **No teleporting robots.** Robots walk through doors, corridors, stairs,
   streets and metro platforms; `CityView::RobotPosition` and
   `DriverPlacement` build every path. Hiding robots nobody can see is
   fine; jumping is not. The simulation decides which room a robot is in;
   the view decides how it gets there.
5. **Validation.** `ValidateWorldState` (`Validation.cpp`, plus
   `ValidateEconomy` and `ValidateSocial`) runs on every load. Keep it in
   step with new state.
6. **Small modules.** No source file over 10k tokens, no module over 25k
   (`scripts/context_budget.py`, run by ctest as `ContextBudget`). Every
   new source file goes into a module in that script. A new feature with
   its own data gets its own files (`Gangs.hpp`, `Gangs.cpp`,
   `GangTests.cpp`) instead of growing `World.hpp` or a big file. The
   `construction-demolition` module stands at 24998/25000 (2026-12-21): a
   step that touches it begins with the split of the making-room recipe
   (section 1), not with its feature.
7. **Workflow.** Game work is committed straight to `master` and pushed,
   one commit per step. NEE (`external/NEE`) changes only through GitHub
   pull requests that the user merges. Commit messages: a short imperative
   title, a body that explains, and the attribution line the session gives.
8. **Style.** clang-format/clang-tidy as configured. Comments are full,
   plain sentences explaining why. UI: plain Dear ImGui calls. The user
   wants **more detail, never less**.

## 4. How the simulation runs

`World::Step` advances one minute: robots whose `nextActionAt` has come
act in id order (`Act` in `Behaviour.cpp`), needs change every 30
minutes (`kNeedPeriod`; effects are written per ten minutes and scaled by
`kPeriodScale`, `WorldInternal.hpp`), and at midnight (`MinuteOfDay == 0`):
`CollectRent` → `AgeRobots` → `ReviewHomes` → `ReviewJobs` → `FadeBonds`
→ `ForgetDeparted` → `TradeProperty` → `SettleEconomy` → `ReviewBanks` → `ReviewStreets` → `ReviewTransit` → `ReviewMetroAuthority` → `ReviewConstruction`
(last, after the books roll over, so a site's supplies count into the new day).
`SettleEconomy`: supply market → interest and repayments → supply price →
employers' pay → `RunCityHall` → `SetPolicyRate` → dividends → deposits →
`ReviewUnits` → `SetPrices` → `RecordStatistics` → books roll over.

Unsaved caches in `World`, rebuilt on load: `routes_`, `rooms_` (call
`IndexRooms()` after rooms are added, removed or change kind: `venueEnds_`,
what trips need to know about every venue, must go with it, and does with the
stations and streets as well),
`metro_`, `reserved_`/`guests_` (venue occupancy; only guest trips count,
see `IsGuestTrip`), `residents_`, `loanOf_`, `rides_` (the metro's answers;
empties itself when the timetable is another), `floorTimes_` (minutes between
floors and along streets, for the current settings), `cityVersion_` (bump when rooms change so
the view reloads them).

The game (`app/`) runs the World on a worker thread (`SimulationHost`),
which publishes an immutable `WorldFrame` of a minute when the game has read
the last one (`PublishPolicy`: every minute at speeds the pictures can follow,
the current one after a pause, a step, a change of speed or a while without
pictures): `RobotFrame`s,
`EconomyFrame` (organizations, loans, emissions, history, the owner of
every room) and the city when rooms changed. The UI reads only frames. Data
the UI needs goes into `RobotFrame` or `EconomyFrame` in
`SimulationHost.hpp` and is filled in `SimulationHost::Publish`.

Which file holds what: `docs/MODULES.md`.

## 5. Pitfalls met before

- Edits by exact string anchors fail when the anchor appears twice; use a
  longer anchor. Some files mix LF and CRLF.
- Robots going to work at a venue are not its guests (`IsGuestTrip`), and
  nobody goes out to the venue it works at.
- A room can only change kind when nobody is in it or on the way to it.
- Tests that script one or two robots are fragile: many systems act on
  them. Prefer population-level tests (run a city for N days, check all
  robots), or set the exact state a minute before midnight and run one
  minute. A test that picks "the first robot such that" must pick one whose
  next event is soon, or days off change everything.
- A population test that waits for something rare (a fight, a robbery, an
  arrest) should raise its rate with a setting rather than run a bigger city
  for longer: `crime.fightPercent` and `crime.robberyPercent` at 100 show in
  a 1500 to 4000 robot town in 5 to 20 days what took 6000 robots 40 days
  (`Gangs.RivalMembersMeetAtGangOutings` is the example: both ways of a rule,
  ten days each). **Run such a test both ways**: with the rule off (its
  setting at 0, or a control run where the cause is switched off) it must
  fail, or the raised rate is doing the work instead of the rule - at
  `crime.robberyPercent` 100 officers make as many arrests without the
  patrol rule as with it, so `World.OfficersPatrolWhereTheCityWasRobbed`
  keeps the default rates. Arrests need a police station, which a town under about
  4000 robots does not have. Keep every test under about 15 seconds.
- Thresholds in population tests move when the random stream changes (a new
  random draw anywhere shifts every later draw). Leave margin.
- Integer money: small percentages round to zero on small amounts.
- Small towns (60 to 400 robots) lack some classes of home and venue.
- A change to the economy's balance (a price, wage, rent or interest rule)
  shows only over weeks: such a step asks for the 40 day run at 10000
  robots. Watch: `created` per day (small), `wages at N%`, debts, Gini,
  broke robots, homes. A rule that only moves money correctly from one
  place to another is checked by its test and the quick run.
- Dear ImGui needs unique ids: two robots can share a name, so every
  clickable label ends in `##<kind><id>`.
- A test must never skip itself (`GTEST_SKIP`) because it found no data:
  ctest counts a skip as a pass, and that hid a function that always
  returned an empty list. Make the data the test needs, or assert it exists.
- Every `*Link` function in `app/Links.hpp` draws the name itself and
  returns something only when clicked. Never add an `else` that draws the
  name again; put text before a link and `ImGui::SameLine()` between them.
- In an ImGui table, call `TableNextColumn()` after `TableNextRow()` before
  drawing the first cell. Long lists use `ImGuiListClipper` for every
  length, not only past some size.
- Interface code cannot be seen by a model (no driving the game window), so
  put the logic in plain functions with tests (`app/OrganizationLists.*`
  is the example) and keep the drawing code simple.
- Far buildings wear facade tiles, pictures of the real walls in
  `assets/textures/facades`. After a change to the building styles, the
  facade code, the colours of pieces, the ornament models or the window
  shader `FacadeTiles.AreCurrent` fails and names the outdated tiles. Bake
  them in `build/build/Release` with
  `mechapunk-facade-bake --out ../../../assets/textures/facades` (45 s, no
  window appears), look at the pictures and commit them with the change. The
  test does not see a change to the brick and concrete pattern pictures:
  bake after those too.

## 6. Economy constants worth knowing

In `sim/src/EconomyInternal.hpp`, the economy file that uses them, or
`Economy.hpp`: upkeep 50% of rent; a home costs 100 nights of rent; supply
shares (venues: market `supplyPercent`, utilities and transit 95%, housing
50%); budget 80% of pay after tax plus a tenth of savings beyond 30 nights of
bills; mortgage 20% down, up to 60 shifts' pay, interest at most a third of
pay; venue prices ±1% a night (50% to 300%); market rents ±1% a night by
vacancy (5% / 15%); units close after 10 quiet nights; taxes 10% of wages, 5%
of rent, 20% of profits; support 40 a night; policy rate 2 to 50 in 10000 a
night. Police and drivers: three 8-hour shifts at wage 120, paid by City
Hall and the Metro Authority.

## 7. Done so far

M1 to M5 and most of M6 (see `ROADMAP.md`): the city, robots' days, careers,
social life, the metro with right-hand double tracks and depots, the closed
economy with banks, a central bank, City Hall, property and apartment
classes, venues opening and closing, statistics, police officers who patrol
venues hourly, and metro drivers who walk to their trains and drive them.
Then tasks A to D, I, K, L, N, O and R (section 8): organizations and links,
gangs, the chronicle, construction, a town that grows from one dormitory,
body parts, track as Bézier segments with a timetable, every walk a booked
route through rooms, elevators and trains, and ten building styles from
floor plates. Then task S (the game builds with the lab's kit, S0 to S8:
exteriors, the architect's plan in the sim, lots and rooms, the inside view,
demolition and redevelopment and the venue styles; saves 68 to 78), task T
(detailed metro trains), task X (streets with buildings along them, blocks
of different sizes, the land a 1 m grid; saves 79 to 82), the venue
businesses of task Y (save 83) and task Z's staged tests. Since 2026-12-15
the metro planner grows the metro again (AA) and the game starts on a
loading screen that turns (AB, AC). Most of the view side of these was
never looked at in the game: the "user to check in game" notes in section 8.

## 8. Tasks

Each task's plan, status and provenance live in the requirements registry -
the index `docs/REQUIREMENTS.md` and the per-feature files under
`docs/requirements/`: grep the task's REQ range (the Plan column names it),
then read that entry in its feature file - never every file. The task files
in `docs/tasks/` were retired to git history on
2026-12-21; the Plan column keeps the git-history pointer. **Still open:**
U (the sanitized test build, U1 = REQ-242;
U2 is done), the rest of Y (the
venue businesses are built, save 83; audited 2026-12-22 - REQ-243, 245, 246,
248, 249 and 250 landed in adjusted form, what remains is REQ-244, 247, 251
and 252), Z's
last step (Z7 = REQ-262). P (items) goes on as goods and trade
(REQ-322 to REQ-327 done; `specs/012-goods-and-customs/`). **Done since
2026-12-07:** V (venues in construction, REQ-253..REQ-257, with GS), CC (the civic centre, REQ-302..REQ-316), S (the kit in the game, S0
to S8), T, X, AA, AB, AC, AK and AL (simulation speed). E, F, G, H, J, M and Q were dropped as outdated
(2026-12-07). Read a task's registry entry first: some were planned before
later tasks changed the code they name, and say so.

| Task | Plan | Modules | Save change |
| --- | --- | --- | --- |
| A. Organizations in the inspector; every name a link (done; user to check in game) | done, file removed (git history: `docs/tasks/A-organizations-and-links.md`) | inspector, statistics | no |
| B. Gangs (B1-B11d done, all steps) | done, file removed (git history: `docs/tasks/B-gangs.md`) | gangs, inspector, statistics | done (v18) |
| C. Chronicle (done; user to check in game) | done, file removed (git history: `docs/tasks/C-chronicle.md`) | chronicle-lists, statistics, inspector | yes (v21) |
| D. Construction (done; user to check in game) | done, file removed (git history: `docs/tasks/D-construction.md`) | generation, saves, construction, site-supplies, careers, life-cycle, property, view-core, ui, project-lists, construction-counters, statistics, project-pages, inspector, robot-pages | yes (v25, and v26 for step D5e2a's counters) |
| E. Simulation level of detail (E2 done; E1 and E3 moved to J; E4 open) | dropped as outdated (2026-12-07), file in git history: `docs/tasks/E-level-of-detail.md` | world | maybe |
| F. See-through windows | dropped as outdated (2026-12-07), file in git history: `docs/tasks/F-windows.md` | view-core, view-interiors | no |
| G. Unions | dropped as outdated (2026-12-07), file in git history: `docs/tasks/G-unions.md` | money, careers | yes |
| H. Engine (NEE, pull requests only) | dropped as outdated (2026-12-07), file in git history: `docs/tasks/H-engine.md` | external | no |
| I. Architecture: more building types (done; user to check in game) | done, file removed (git history: `docs/tasks/I-architecture.md`) | generation, saves, view-core, construction, inspector, statistics | yes (v27) |
| J. Performance: snapshots at render rate, cheaper trips, trip planning on all cores | dropped as outdated (2026-12-07), file in git history: `docs/tasks/J-performance.md` | ui, world, metro, city-streets, threads (new) | no |
| K. A city that grows from one dormitory: newcomers, buildings, metro, banks, corporations, gangs (done; user to check in game) | done, file removed (git history: `docs/tasks/K-growing-city.md`) | generation, validation, money, life-cycle, construction, metro, careers, view-core, property, gangs, chronicle, statistics, runner | done (v30 to v41) |
| L. Body parts (done; user to check in game: the figure and the robot page were not looked at) (head, torso, hands, legs): walking, holding things, working, injuries, replacement parts | done, file removed (git history: `docs/tasks/L-body-parts.md`) | bodies (new), saves, world, life-cycle, metro, units, careers, social, money, gangs, chronicle, view-robots, robot-pages, statistics | done (v42 to v51) |
| M. Skins: basic chameleon coverage on every body part; own colours, dress codes on duty, gang colours | dropped as outdated (2026-12-07), file in git history: `docs/tasks/M-skins.md` | skins (new), city-buildings, settings, ui, rendering, view-core, view-interiors, robot-pages, inspector | yes |
| N. Tracks (done; user to check in game): a saved guideway of Bézier track segments; lines as paths that turn, branch and share track; a timetable that keeps trains apart; growth lays track round corners | done, file removed (git history: `docs/tasks/N-tracks.md`) | guideway, track-laying, timetable, saves, validation, metro, view-tracks, view-metro, line-lists, inspector | done (v52 to v56) |
| O. Routes (done; user to check in game: the elevator and train views were not looked at): every walk a saved, booked list of steps (rooms, stairs, elevator cars, streets, platforms, a place in a train car, its doors); elevators and trains fill up | done, file removed (git history: `docs/tasks/O-routes.md`) | walks (new), routes (new), elevators (new), boarding (new), saves, validation, ui, view-routes (new), floor-plans, metro-authority, route-lists (new), robot-pages, statistics | done (v59 to v63) |
| P. Items, phase 1: plates, cups, bottles, meals, batteries, tools, weapons as saved objects with material, quality and wear; venues serve from stock and run out; meshes and item pages | dropped as outdated (2026-12-07), file in git history: `docs/tasks/P-items.md` | arrivals (new), items (new), item-uses (new), saves, validation, bodies, careers, gangs, rendering, ui, view-core, view-interiors, item-lists (new), inspector, statistics | yes |
| Q. Items, phase 2: production, skills, trade and hauling (**draft, not to be dispatched before it is re-planned**) | dropped as outdated (2026-12-07), file in git history: `docs/tasks/Q-production.md` | - | yes |
| R. Buildings: ten styles (slab, setback, terraced, deck-access, stacked, staggered, point tower, skyscraper, twin towers, shed) whose floor plates shape both the outside and the floor plans; cutaway of the open floor (R1-R4 done, R5 left: user to check in game; follow-up in its "After R" section) | dropped as outdated (2026-12-07), file in git history: `docs/tasks/R-buildings.md` | building-form (new), plates (new), floor-shell (new), city-buildings, construction, saves, view-massing, floor-plans, view-interiors | done (v64) |
| S. The game builds with the lab's kit: no Stacked and Staggered, exteriors from kit pieces, one description for sim and view, lots, new venue styles (done 2026-12-12, S0-S8; user to look in the game) | git history: `docs/tasks/S-kit-in-game.md` | generation, saves, view-massing, game-kit (new) | yes (v68 to v78) |
| S3. The architect's plan moves into the sim (done 2026-12-08; user to look in the game) | git history: `docs/tasks/S3-architect-in-sim.md` (done, keep for S4's anchors) | building-kit, lab-plan, lab-*, sim/architect (new) | no |
| S4-S5. Lots of every size; rooms from the architect's units; plates go (S4a done 2026-12-08, save 69; S5a done 2026-12-08, save 70; S5b done 2026-12-08, save 71; S5c done 2026-12-09, save 72 - the sim's plates are gone, the view's copy in `app/Plates.*` until S6c; S6 next) | git history: `docs/tasks/S4-lots-and-rooms.md` | saves, city-buildings, construction, view-massing, game-kit | yes, each step |
| S6. The inside view is the lab's cutaway; robots at its furniture and on its ways (S6a-S6f done 2026-12-11; user to look at the cutaway, the workplaces' ground floors first) | git history: `docs/tasks/S6-inside-view.md` | view-interiors, view-robots, view-routes, floor-plans | yes in S6a only |
| S7. Demolition and redevelopment when the extra rent pays (done 2026-12-11, S7a-S7c; user to look in the game) | git history: `docs/tasks/S7-redevelopment.md` | construction, careers, property, saves | yes (v74 to v76) |
| S8. The venue styles in the game: bigger blocks (140 m), the six workplace venue styles, cinema and theater as standalone venue buildings (done 2026-12-12, saves 77 and 78; user to look in the game) | git history: `docs/tasks/S8-venue-styles.md` | city-buildings, city-styles, generation, saves, validation, outings, units, careers, view-massing, view-core | yes (v77, v78) |
| T. Detailed metro trains from sculta, inside and out; two doors a side (done 2026-12-12; user to look in the game) | git history: `docs/tasks/T-metro-trains.md` | assets, boarding, view-metro, metro-look (new), view-robots | no |
| U. A sanitized test build (libc++ hardening + UBSan; ASan has no runtime in this toolchain) and lift places after a raise (U2 done 2026-12-12; U1 open; the bad_alloc fix dce0773 done) | git history: `docs/tasks/U-sanitizer-and-lifts.md`; open step U1: REQ-242 | build, tests, elevators | maybe (U2) |
| V. Venues in construction: a town raises cinemas and theaters as it grows or as their halls fill; hall kinds stay in their halls (planned 2026-12-12, done 2026-12-30 with GS) | git history: `docs/tasks/V-venue-construction.md`; REQ-253..REQ-257 | game-kit, units, construction, construction-sites (new), construction-venues (new), inspector, statistics | yes |
| W. The object viewer: any object of the game in any of its states and levels of detail, without running a city; robots put together part by part, and their parts as objects (done 2026-12-27; the user confirmed it works) | `specs/006-object-viewer/`, `docs/requirements/building-lab.md`; steps W1-W8: REQ-258..REQ-261, REQ-293..REQ-296 | object-list, object-draws, metro-draws, object-view, robot-editor, loose-parts (all new), robot-look, building-lab, metro-look, view-metro, robot-crowds | no |
| X. Streets with buildings along them: 22 m streets, blocks of different sizes, the land a 1 m grid, every building on a frontage of its street, corners gone (done 2026-12-13; user to look in the game) | git history: `docs/tasks/X-streets-and-land.md` | depot-track, view-core, view-metro, generation, streets, land (new), saves, city-buildings, validation, construction, construction-redevelopment, metro-authority, view-massing, view-interiors, view-robots, construction-plots, project-lists | yes (v79 to v82) |
| Y. Businesses that are born, grow and die: the venue part is built (robots found venue businesses that grow and close, save 83, 2026-12-15); audited 2026-12-22 - REQ-243, 245, 246, 248, 249 and 250 landed in adjusted form; the rest is planned | git history: `docs/tasks/Y-businesses-adjusted.md` (the venue part), `docs/tasks/Y-businesses.md` (the rest); open steps Y2, Y5, Y9, Y10: REQ-244, 247, 251, 252 | saves, settlement, business-names (new), businesses (new), units, corporations, careers, founding, inspector, statistics, chronicle | yes (v83) |
| Z. No empty buildings (homes towers laid out as offices, malls with no shops) and staged tests that build a tiny world by hand (Z1-Z6 done 2026-12-13; Z7 open) | git history: `docs/tasks/Z-rooms-and-staged-tests.md`; open step Z7: REQ-262 | architect, city-buildings, generation, staged-tests (new) | no |
| AA. The metro planner grows the metro again: extensions step to the next node on the axis, `ArrivesFrom` reads the arriving segment's span, new lines leave the lattice, and a crossing is a station of both lines or the step does not cross (done 2026-12-15; user to check the metro in the game) | git history: `docs/tasks/AA-metro-planner.md` | transit-growth, network-plan, tests | no |
| AB. A loading screen while the city starts: a black window with the status of the step loading - the save is read and rebuilt, the renderer and the city view are prepared (done 2026-12-15; user to check the loading screen in the game) | git history: `docs/tasks/AB-loading-screen.md` | loading-screen (new), startup, ui | no |
| AC. The loading screen turns while the world loads on a worker thread: a spinner under the status, the world loaded on a worker while the screen stays alive (done 2026-12-15; user to check the loading screen in the game) | git history: `docs/tasks/AC-loading-turns.md` | loading-screen, startup | no |
| AD. Screen-space reflections: wet streets, walls, glass and metal mirror the city on the fresh NEE master (done 2026-12-19; user to check in the game) | git history: `docs/tasks/AD-screen-space-reflections.md` | rendering | no |
| AE. Noir weather: the city rains often - dry spells 4-24 hours, rain 1-10, every spell real rain (done 2026-12-19; user to check in the game) | git history: `docs/tasks/AE-noir-weather.md` | basics | no |
| AF. Glass roofs over the metro stops: a semi-transparent panel over each canopy keeps the riders dry and visible from above (done 2026-12-19; user to check in the game) | git history: `docs/tasks/AF-metro-glass-roofs.md` | station-roofs (new) | no |
| AG. Sign ads: every `PieceKind::Sign` piece - billboards, beam panels, blade signs, storefront and factory bands - wears a poster of the Ozon671 universe (Brepsi, Колхоз, Тихий Дэн) in one of four shapes; the hospital's lit cross stays neon; AG4 keeps billboards off most roofs, ~10% of them carrying one (done 2026-12-19; user to check in the game) | git history: `docs/tasks/AG-sign-ads.md` | sign-ads (new), building-kit, building-features, view-massing, view-interiors, building-lab, rendering | no |
| AH. The boot loads through NEE's AsyncAssetLoader: the textures decode and the models import on the loader's workers beside the world worker, the renderer and the city view consume what they prepared, and the renderer's GL steps run under the loading screen (done 2026-12-19; user to check the boot in the game) | git history: `docs/tasks/AH-async-loading.md` | boot-assets (new), rendering, startup, ui, view-massing, view-interiors, metro-infra, view-trains | no |
| AI. Workplace redevelopment on the wage payback: while jobs are short, the oldest workplace whose owner sees a wage payback in rebuilding it goes down for a taller Work Yard; the demolition closes its workspaces and the staff are laid off (done 2026-12-19) | git history: `docs/tasks/AI-workplace-redevelopment.md` | construction, construction-demolition, construction-redevelopment, construction-sites (new), construction-workplace-redevelopment (new) | no |
| AJ. Delivery: the save and the UI settings move to %LOCALAPPDATA% so an update never touches a city; a main menu (splash, Continue, New Game) comes first and asks GitHub Releases for a newer version from there - optional, staged, applied by a tiny updater exe the game spawns at clean exit (re-planned 2026-12-20: itch.io dropped over its AI-content rules, then the menu added; reworked 2026-12-20: decision 14 swaps the Windows built-ins for conan libraries and the updater exe; the download moves to libcurl with Schannel, decision 15) | git history: `docs/tasks/AJ-delivery-and-updates.md` | startup, ui, menu (new), updater (new) | no |
| AK. The settings screen and the pause menu: settings with Save and Cancel, an Esc pause menu with a live preview, exits to the desktop and the main menu (done 2026-12-23; follows the graphics settings menu, REQ-264..REQ-266) | `specs/002-pause-settings-screens/`; H1-H3: REQ-267..REQ-269 | graphics-settings, menu, ui, pause-menu, updater | no |
| AL. Simulation speed: a speed report, faster ride lookups, nights without repeated work, frames on demand; every city's future unchanged (planned 2026-12-24) | `specs/003-simulation-speed/`; done | runner, timetable, metro, outings, walks, depot-track, careers-homes, careers, ui, speed-report (new), timetable-queries (new), ride-memory (new), free-homes (new), openings (new), simulation-host (new) | no |
| AM. Animated robots: robots drawn from body parts and clothes that are items of the city, with animation and levels of detail; the box figures are gone (done 2026-12-25; the steps are named AR1-AR8 in the plan) | `specs/004-animated-robots/`; done | wardrobe, dressing (new), robot-assets (new), robot-crowds (new), robot-look (new), robot-motion (new), robot-trial (new), robot-pictures (new), items, generation, life-cycle, saves, validation, boot-assets, simulation-host, view-robots, rendering | yes (v84) |
| AN. Building levels of detail: full, medium and simple buildings by distance, shared facade tiles, a simpler viaduct from afar (done 2026-12-26; the steps are named BL1-BL7 in the plan) | `specs/005-building-lod/`; REQ-285..REQ-291 | building-levels (new), facade-tiles (new), simple-buildings (new), building-districts (new), building-trial (new), facade-bake (new), view-core, view-metro, boot-assets, rendering | no |
| CC. The civic centre: a central square with City Hall and an intercity station, newcomers by train, life on the square, the metro below it (done 2026-12-29, saves 85 to 94; the user was shown each part and said to go on) | `specs/008-civic-centre/`; `docs/requirements/civic-centre.md`, REQ-302..REQ-316 | centre (new), city-grid (new), intercity (new), newcomers (new), square-life (new), generation, network-plan, view | yes |
| OA. Open arrivals: a growing town takes as many newcomers as it has beds, jobs and train seats for (done 2026-12-29, save 95) | `specs/009-open-arrivals/`; REQ-318 | newcomers, life-cycle | yes |
| HG. Hall glass: one painted hall behind the glass of City Hall, malls, cinemas and theaters (done 2026-12-29; the user was shown the pictures) | `specs/010-hall-glass/`; REQ-319 | hall-glass (new) | no |
| GS. Special buildings in growing towns: malls, cinemas and theaters by population, workplaces of every kind (done 2026-12-30, save 96) | `specs/011-grown-specials/`; REQ-253, REQ-254, REQ-256, REQ-257, REQ-320, REQ-321 | construction-venues (new), city-fit-out (new), construction, units | yes |
| P. Items: made, brought, sold and used since 2026-12-30 (goods and customs, save 98 to 103); dropped body parts and clothes are left (REQ-263, paused) | `specs/012-goods-and-customs/`; REQ-322..REQ-330 | items, goods | yes, but REQ-263 |

## 9. Detail pages (the pattern from task A)

The user wants every new thing in the game to be inspectable in detail and
every name to lead somewhere. Each task that adds a kind of thing (a gang, a
chronicle entry, a construction project, a union) ends with a **details**
step that does what task A did for organizations:

1. **A page in the inspector** for the new thing: `Selection` gains its
   id; `DrawInspector` dispatches to `Draw<Thing>` in its own
   `app/Inspector<Thing>.cpp` (declared in `InspectorInternal.hpp`). The
   page has a title, its facts, and its **lists** (members, rooms,
   entries...), each a scrolling table at most 12 rows high drawn with
   `ImGuiListClipper` for every length (`InspectorOrganization.cpp` is the
   model to copy).
2. **A link** `<Thing>Link` in `app/Links.*`, built on the private `Link()`
   there (link colour, tooltip, `##<kind><id>` label, repeat-safe ids).
   Never call `ImGui::Selectable` or `ColorButton` with an empty or shared
   label yourself.
3. **Links back**: every page that relates to the new thing names it as a
   link (a robot to its gang, a building to the project on it, an
   organization to its union), and every robot, building, room and
   organization on the new page is a link.
4. **Testable lists**: the code that picks and sorts a page's rows is a plain
   function in `app/<Thing>Lists.hpp/.cpp`, in the `mechapunk_layout`
   library, with tests in `layout_tests` that build a `WorldFrame` from a
   generated city (`tests/OrganizationListsTests.cpp` shows how) and never
   skip. The drawing code only draws what those functions return.
5. **Frame data by id, not by look-alike**: put the thing's id in
   `RobotFrame` (or a shared list in `WorldFrame`), never match on a name
   or a colour.
6. Add the new files to modules in `scripts/context_budget.py`.

## 10. REQ tags (the requirements registry)

Every rule carries a REQ number in the requirements registry - the index
`docs/REQUIREMENTS.md` and the per-feature files under `docs/requirements/`
- the sole source of requirements: REQ-001..REQ-241 are implemented rules,
final - never renumber; open and paused steps carry REQ-242..REQ-316, one
per step. A rule's site in the code carries a bare tag - `// REQ-XXX` in
C++, `# REQ-XXX` in scripts; the chain runs both ways, requirement to code
and code back to requirement (the constitution's Gate 3,
`.specify/memory/constitution.md`). Find a rule's site with `rg "REQ-237"`;
the index maps each feature to its file, and the entry gives the rule's
full text and its current code and test anchors (read one feature file or
grep the REQ id, never every file). The design decisions behind the
systems live in `docs/DECISIONS.md`. The registry replaced the retro-trace
index (`.specify/memory/retro-trace-index.md`) and the task files
(`docs/tasks/`), both retired to git history on 2026-12-21. The backfill
ran one commit per task with REQs - 33 in all, J carrying none - from
bea7b30 (task A) to efe2dfb (task AJ, 2026-12-21); a backfill commit is
comments only, proven by build and ctest - 32 of 33; task O's backfill,
3d3d349, was proven by diff review instead (every hunk a pure insertion,
zero deletions). The traceability report `docs/TRACE_REPORT.md` (generated
by `python scripts/trace_report.py`, checked by ctest as `TraceReport`)
ties the registry to the code both ways: regenerate it in the same commit
that changes a requirement status or a REQ tag; never edit it by hand.
Mark a rule that only a look at the screen can check with `[visual]` at the
start of its text: the report then expects no test for it. A rule with logic
a test could check stays unmarked, and shows as a test gap until it has one.
`[measured]` marks a limit a script measures instead of ctest
(`docs/requirements/quality.md`).
The `TraceReport` ctest fails when there are more gaps than `--max-gaps` in
`tests/CMakeLists.txt` allows: lower the number with every gap closed.
