# Implementation Plan: Full Requirement Test Coverage

**Date**: 2026-12-27 | **Status**: phases 0 to 2 done, REQ-113 open

## Goal

Every implemented rule either carries a test tag or a marker saying why no
test is expected: "genuine test gaps" in `docs/TRACE_REPORT.md` goes from 82
to 0. This is requirement coverage, not line coverage. Rules, saves and game
behaviour do not change.

A tag is earned: the test must fail when the rule is broken. A test that only
covers part of a rule gets the missing assertion before it gets the tag.
No rule is marked `[visual]` just because testing it is work.

## Phases

| Phase | What | Rules | Gaps left |
| --- | --- | ---: | ---: |
| 0 | Ratchet, and markers for rules with nothing left to test | 9 | 73 |
| 1 | Tests that seem to exist: read, complete, tag | 24 | 49 |
| 2 | New tests on code the test programs already reach | 29 | 20 |
| 3 | Move logic out of window code, then test it | 12 | 8 |
| 4 | Hidden-window boot test and a release script test | 7 | 1 |

### Phase 0: ratchet and markers

- `trace_report.py --check --max-gaps N`, used by the `TraceReport` ctest:
  fails when there are more than N gaps. N drops with every commit below and
  ends at 0, so a new rule cannot land without a test or a marker.
- `[retired-save]`: REQ-100, 109, 110 (formats 64 to 68; the oldest supported
  is 84).
- `[historical-proof]`: REQ-139, 229, 255 (code moved or deleted), REQ-291, 296
  (a one-off measurement and a release check).
- `[alias: REQ-165]`: REQ-026. Its saved corner lots were removed by REQ-169;
  free land is REQ-165's grid. It is closed once REQ-165 is tagged in phase 1.
- Code side: REQ-280 is the one remaining rule without a code tag; tag the
  script that packs the parts. Leave exempt rules out of the code coverage
  figure, as the test figure already does.

### Phase 1: existing tests

Every candidate was read. REQ-039, 097 and 098 moved to phase 2: their tests
check only a part of the rule. Eight new tests and a few added assertions
complete the others.

| Rules | Candidate tests |
| --- | --- |
| REQ-114 | `MassingTests` |
| REQ-092 | `PlanFitsShellTests` |
| REQ-095 | `CityWorkplaces.AWorkplacesHeightIsTheLeastThatCovers` |
| REQ-137, 173 | `PlanWaysTests`, `LabWorkInteriorTests` |
| REQ-102, 103 | `ItemTests` |
| REQ-088, 104, 133, 145, 146, 152, 153 | `SaveTests`, `SaveFixtureTests`, `NavigationTests`, `CityVenueStyleTests`, the redevelopment tests: old formats, but the fields are still saved |
| REQ-116, 118 | `BuildingBatchesTests`, `BuildingLevelTests`, `WindowMap.TheSameWindowsAreLit` |
| REQ-123 | `BuildingPlan.LotFitsTheStylesRules` |
| REQ-159, 210, 211 | `MetroModel.SeatedRidersFaceTheAisle`, `TheDriverSitsInTheCab`, `MetroDraws.TheRoofIsOnePaneOfGlassInACurb` |
| REQ-161 | `Elevators.APassBookedBeforeARaiseServesTheNewFloors` |
| REQ-165, 168 | `LandTests`, `ParkPlanTests` |
| REQ-227 | `StagedCityTests`: `ADemolitionClosesAWorkplaceAndLaysItsStaffOff` |

### Phase 2: new tests, no change to the game

The tests are in `LifeRulesTests`, `CityRulesTests`, `FacadeRulesTests` and
`PlaceRulesTests`. REQ-113 stays a gap: the game breaks it. It wants the
street door at the lobby door, but `PlanParamsOf` leaves `doorX` unset, so the
door is drawn in the middle of the front, about 2 m from the robots' way out on
most homes with an off-centre core and 7 to 9 m on towers. Either the door
moves or the rule changes; then it gets its test and the last gap closes.

| Group | Rules and what to assert |
| --- | --- |
| Life and money | REQ-101 too many newcomer interests still ends; REQ-107 a new city and a newcomer's home are stocked; REQ-249 an owner is never fired; REQ-091 a fight stops at `kMaxWear`; REQ-089 needs change every 30 minutes and day totals hold |
| Travel | REQ-085 a late commuter leaves earlier, up to its limit; REQ-180 no arrival a minute late from rounding; REQ-074 track is paid per block and an unconnected station waits |
| Construction | REQ-231 the random stream moves only once jobs are short |
| Land and saves | REQ-121 a lot outside its limits is refused; REQ-169 a building without a frontage is refused; REQ-163 street widths and fronts |
| Facades and roofs | REQ-039, 097: each style's windows, facade and roof pieces |
| Floor plans | REQ-098 penthouses, galleries and plant floors; REQ-094, 096, 113, 129, 136, 154, 175, 176 over all styles and several seeds |
| Kit and signs | REQ-213 every sign has a poster; REQ-215 same seed, same poster; REQ-216 the hospital's cross has none; REQ-212 the roof follows its platform |
| Host and robots | REQ-016 a gang's colour is in the frame; REQ-284 a missing catalogue is reported, not fatal |
| Structure | REQ-119 a script check that `sim/architect` includes nothing from `app/` or glm |

### Phase 3: logic out of window code

Each becomes a small plain function in `mechapunk_layout`; the game calls it,
so its behaviour stays the same. One commit per row.

| Rules | What moves |
| --- | --- |
| REQ-006 | The selection rules of `Game::ApplySelection`, without camera or city view |
| REQ-040 | Reuse of retired lights in `CityLights.cpp` |
| REQ-043 | The count of buildings per style in `Statistics.cpp` |
| REQ-124 | A building's pick box in `CityPicking.cpp` |
| REQ-158 | Which end carries head and tail lamps in `CityTrains.cpp` |
| REQ-201 | The world worker's status slot in `Startup.cpp` |
| REQ-219, 220, 221 | `BootAssets.cpp` built into the tests: all files queued, a required failure found, an optional one only noted |
| REQ-232 | The one-time pickup of an old save, tested in a temporary folder |
| REQ-233, 266 | The version text, and the main menu's settings draft |

### Phase 4: the rest

- REQ-197, 198, 200, 222, 223, 224: one test program boots the game's loading
  path in a hidden window, as the trial tools do. It checks the order of the
  steps and that a prepared and an unprepared load give the same meshes. It
  needs a graphics card, so it gets the ctest label `gl` and does not run in CI.
- REQ-241: run `release.ps1` with a malformed version and expect a refusal.
  That check comes before any build or GitHub call. Publishing itself is never
  run by a test.

## Checks

Every commit: build, `ctest --test-dir build/build/Release -j 8 -LE functional`,
`context_budget.py`, a fresh trace report. After phase 4 is added, the quick
command and CI also need `-LE "functional|gl"`. Phase 3 changes view code only,
so it needs no simulation run. A new test that finds a real bug: fix the bug in
its own commit and say so.

## Risks

- Phase 3 touches working code. Phases 0 to 2 are useful without it.
- New test files must fit the module budget: split by topic.
