# Tasks: Simulation Speed

**Input**: [plan.md](./plan.md), [spec.md](./spec.md), [research.md](./research.md), [data-model.md](./data-model.md), [contracts/speed-report.md](./contracts/speed-report.md), [contracts/same-city.md](./contracts/same-city.md), [quickstart.md](./quickstart.md)

**Tests**: included (spec FR-016, plan). Write each story's tests first and see them fail; a test that only pins today's answers passes before and after.

**Rules for every commit**

- Run quickstart.md "Every step (agent)": build, ctest, budget, quick run.
- From T010 on, any commit that touches `sim/` passes contracts/same-city.md against the commit before it (FR-001, FR-003). A difference is a bug in the step.
- `sim/include/mechapunk/sim/World.hpp` never grows: some modules that hold it have 14 tokens left.
- A new source or test file is listed in `sim/CMakeLists.txt`, `CMakeLists.txt` or `tests/CMakeLists.txt` and in `scripts/context_budget.py` in the same task.
- Tag code and tests `// REQ-XXX`; regenerate `docs/TRACE_REPORT.md` when a tag or registry file changes.
- Commit to `master` and push. No save version change (FR-002). Never drive or screenshot the game window.

**"Close REQ-XXX"** means: run the `reviewer` agent; measure before and after per quickstart.md "Speed" and record both in the entry (FR-017); move the entry to Implemented rules in `docs/requirements/simulation-speed.md`; update `docs/REQUIREMENTS.md`, `docs/IMPLEMENTATION_GUIDE.md`, `ROADMAP.md`, `scripts/trace_report.py`, `docs/MODULES.md`, `docs/DECISIONS.md`, the trace report and `graphify-out/`; commit and push.

## Phase 1: Setup (registry, one commit)

- [X] T001 Create `docs/requirements/simulation-speed.md` with open entries REQ-270 to REQ-276, scope from the table in plan.md, in the registry's step format (Status, Module(s), Save change: no, Depends on, Do, Tests, Check, Open files)
- [X] T002 [P] In `docs/REQUIREMENTS.md` add the feature row, the seven open rows, and the new ranges and counts in the intro
- [X] T003 [P] Add the seven steps to "Recommended next" in `ROADMAP.md` and section 8 of `docs/IMPLEMENTATION_GUIDE.md`, and to `RECOMMENDED_ORDER` in `scripts/trace_report.py`, ahead of REQ-242; extend the REQ range in the head of `ROADMAP.md` and in the guide's section 10
- [X] T004 Regenerate `docs/TRACE_REPORT.md`, run ctest, commit with `specs/003-simulation-speed/` (and `CLAUDE.md` if it was pointed at this plan), and push

## Phase 2: Foundational (blocks every story)

**Purpose**: the measurement every step records with (REQ-270), and room in the timetable's files.

- [X] T005 [P] Create `tests/SpeedReportTests.cpp` for contracts/speed-report.md: which line a minute of the day counts in (0, 10, 30, 31, 1410, 1439), and a line without minutes is left out. Add it to `sim_tests` with `tools/sim_runner` as include directory
- [X] T006 Create `tools/sim_runner/SpeedReport.hpp` and `tools/sim_runner/SpeedReport.cpp`: collect a duration per minute, print the report of contracts/speed-report.md, read peak memory on Windows and Linux; add them to `mechapunk-sim` in `CMakeLists.txt` and module `speed-report` to `scripts/context_budget.py`; tag `// REQ-270`
- [X] T007 Add `--speed` to `tools/sim_runner/main.cpp` (option, usage text, timing only `World::Step`, report on standard error); check that standard output is the same with and without it, apart from the timing line
- [X] T008 Outside the repository, make the saves of quickstart.md "Speed" (city at day 3, town at day 1000) and keep a copy of this build's runner; record the baselines of all four cases in the REQ-270 entry of `docs/requirements/simulation-speed.md`, 10,000 and 30,000 robots side by side with memory (FR-018)
- [X] T009 Document the measurement under "Speed" in section 2 of `docs/IMPLEMENTATION_GUIDE.md` (FR-015); close REQ-270
- [X] T010 Pure move, own commit: `Ride`, `TrainRunAt`, `NextStopAt` and `PlanDriverRun` from `sim/src/Timetable.cpp` to new `sim/src/TimetableQueries.cpp`; add module `timetable-queries` to `scripts/context_budget.py` and `docs/MODULES.md` (research.md R9)

**Checkpoint**: the speed of any build can be measured and compared.

## Phase 3: US1 - Fast-forward keeps its speed in a big, grown city (P1) MVP

**Goal**: days 4 to 6 at 10,000 robots in 8 s or less, no slower than 20% behind days 1 to 3.

**Independent test**: quickstart.md "Speed", the two city cases, and contracts/same-city.md.

### REQ-271: the next train by binary search

- [X] T011 [US1] Create `tests/TimetableRideTests.cpp`: on a generated city whose lines get extra `TransitLine::trains` until a run is over 60 minutes late (assert that one is), `Ride` equals a plain search over all runs of the day before, the day and the day after, for every station pair at minutes across a day, including around midnight, 01:00 and 05:00; and the runs examined stay within a small fixed bound, the same as without the late runs (FR-004)
- [X] T012 [US1] In `sim/include/mechapunk/sim/Timetable.hpp` and `sim/src/Timetable.cpp` build data-model.md `Peak arrivals.peak[run]` when a line's day is placed; in `sim/src/TimetableQueries.cpp` start `Ride` at the first run found by binary search over it and report data-model.md `Peak arrivals.examined` in `Boarding`; remove `maxLateMinutes` if nothing else reads it; tag `// REQ-271` (research.md R2)
- [X] T013 [US1] Close REQ-271 in `docs/requirements/simulation-speed.md`

### REQ-272: remembered rides and a cheaper outing

- [X] T014 [P] [US1] Create `tests/RideMemoryTests.cpp`: the same question twice searches once; two questions that share a place both get right answers; "no ride" is remembered too; another timetable empties it, also when the old one is already gone; its size does not depend on the number of stations (FR-005, FR-006, FR-019)
- [X] T015 [P] [US1] In `tests/TransitTests.cpp` add: `PlanTrip` of a world that has run for days equals that of the same world freshly loaded from its save; after the metro grows a trip uses the new network; two worlds with different navigation settings in one process each get their own floor minutes (FR-006, spec Edge Cases)
- [X] T016 [US1] Pure move, own commit: `Trip`, `ScaledForLegs` and the metro fare from `sim/include/mechapunk/sim/World.hpp` to new `sim/include/mechapunk/sim/Trip.hpp`, included by `World.hpp` (research.md R9)
- [X] T017 [US1] Create `sim/include/mechapunk/sim/RideMemory.hpp` and `sim/src/RideMemory.cpp`: data-model.md `Ride memory.timetable`, data-model.md `Ride memory.places`, data-model.md `Ride memory.place: from, to, minute`, data-model.md `Ride memory.place: found, off, via` and data-model.md `Ride memory.searches`, with the state table there; give `Metro` in `sim/include/mechapunk/sim/Metro.hpp` an accessor for its shared timetable; add module `ride-memory`; tag `// REQ-272` (research.md R3)
- [X] T018 [US1] In `sim/src/Transit.cpp` ask the ride memory for estimates (a booked route still asks the metro itself), add `PlanTrip` and `TravelMinutesFor` for rooms already found, and use data-model.md `Floor minutes`, one per world and remade when the settings differ; the members go into `World.hpp` within the tokens T016 freed (research.md R4)
- [X] T019 [US1] In `sim/src/Outings.cpp` make `Decide` pass the rooms it holds and test opening on arrival before planning the way home; the venues that reach the whim's random draw, and their order, stay the same (FR-007, research.md R4)
- [X] T020 [US1] Check SC-001, SC-003 and SC-007 (time to load a 30,000 robot save and peak memory, against the REQ-270 runner); add the ride memory and floor minutes to the unsaved caches in section 4 of `docs/IMPLEMENTATION_GUIDE.md`; close REQ-272

**Checkpoint**: a grown city keeps up with x10000. Usable alone.

## Phase 4: US2 - A town grown from one dormitory stays fast (P1)

**Goal**: at day 1000 a week in 2 s or less, midnights 0.15 s on average and 0.4 s at worst.

**Independent test**: quickstart.md "Speed", the town case, and contracts/same-city.md with the town at days 500 and 1000.

### REQ-273: the metro's night

- [X] T021 [P] [US2] In `tests/DepotTrackTests.cpp` add: `Timetable::TrainsFor` equals the profile's trains of a full timetable for every line, with `TransitLine::trains` 0 and set. In `tests/MetroAuthorityTests.cpp` add: after a midnight that changed no station, line, train or track, `GetMetro()` still answers from the same timetable; after a night that laid track, from a new one (FR-020)
- [X] T022 [P] [US2] Create `tests/TrackMarksTests.cpp`: for a grown town, blocks with track from data-model.md `Track marks` equal `BlocksWithTrack` worked out afresh, with nothing ignored and with each line's tail ignored
- [X] T023 [US2] Add `Timetable::TrainsFor(guideway, line)` to `sim/include/mechapunk/sim/Timetable.hpp` and `sim/src/Timetable.cpp`, building the one profile; use it in `Lay` in `sim/src/DepotTrack.cpp` so that no timetable is built there; tag `// REQ-273` (research.md R5)
- [X] T024 [US2] Add data-model.md `Track marks` to `sim/include/mechapunk/sim/TrackLaying.hpp` and `sim/src/TrackPaths.cpp`; make them once in `PlanNetwork` in `sim/src/NetworkPlan.cpp` and pass them to its checks as a parameter, not through a global as the prototype did
- [X] T025 [US2] Run `ctest --test-dir build/build/Release -L functional` and compare its failures with the commit before; compare the town at day 1000 too; close REQ-273 in `docs/requirements/simulation-speed.md`

### REQ-274, first half: openings

- [X] T026 [P] [US2] Create `tests/OpeningsTests.cpp`: the shared list equals `OpeningsFor` for robots of every shift slot, before and after a job fills; the number of slots is a multiple of every venue kind's shifts, so a new kind cannot break it silently
- [X] T027 [US2] Create private `sim/src/Openings.hpp` and `sim/src/Openings.cpp` holding data-model.md `Openings`, and use them in `ReviewJobs` in `sim/src/Careers.cpp`; random draws stay in the same order, one per robot looking and one per robot with openings; add module `openings`; tag `// REQ-274` (research.md R6)
- [X] T028 [US2] Compare the town at day 1000; measure SC-008 and record it in the open REQ-274 entry of `docs/requirements/simulation-speed.md`. If the week is above 2 s, profile the rest (the staff count made for every newcomer in `sim/src/LifeCycle.cpp` and construction's floor plans come first), and bring the numbers to the user before changing the target. Commit and push

**Checkpoint**: New Game towns keep their pace for years.

## Phase 5: US3 - Midnight passes without a stall (P2, REQ-274 second half)

**Goal**: midnight in 0.15 s at 10,000 robots and 1 s at 30,000.

**Independent test**: the midnight line of the speed report for both cities, and contracts/same-city.md.

- [X] T029 [US3] Create `tests/FreeHomesTests.cpp`: against a plain scan of all apartments in city order, over seeded random rents with many ties, the same answer for the dearest home a renter, an owner and a sharer can pay for and for the cheapest home; the same again after homes are taken and given back, and with a flatmate staying behind; homes in buildings going up never appear (FR-008)
- [X] T030 [US3] Create private `sim/src/FreeHomes.hpp` and `sim/src/FreeHomes.cpp`: data-model.md `Free homes.market`, data-model.md `Free homes.dorms` and data-model.md `Free homes.home: rent, order, room`, with the rules there; add module `free-homes`; tag `// REQ-274` (research.md R6)
- [X] T031 [US3] Use it in `ReviewHomes` in `sim/src/CareersHomes.cpp` for eviction, moving up and sharing; remove the scan it replaces
- [X] T032 [US3] Check SC-004 and SC-005; compare the town at day 1000; close REQ-274 in `docs/requirements/simulation-speed.md`

**Checkpoint**: no visible stop at midnight.

## Phase 6: US4 - Fast-forward spends its time on the city, not on unseen pictures (P2, REQ-275)

**Goal**: frames are made only when the screen asks, and a pause shows the exact minute.

**Independent test**: tests below; quickstart.md "In the game", by the user.

- [X] T033 [P] [US4] Create `tests/PublishPolicyTests.cpp` in `layout_tests` for every row of data-model.md "Publishing", including a second pause during a flush, a step while a flush is due, and a flush that ends running or paused as the player left it
- [X] T034 [P] [US4] Create `tests/SimulationHostTests.cpp` in `layout_tests`, compiled with `app/SimulationHost.cpp`, on a small world: at full speed fewer frames than minutes (FR-010); at a speed the reader can follow every minute (FR-011); after a pause or speed change the frame's minute equals the world's, and a step is shown (FR-012); `IsPaused` never reports the host's own pause; bonds and economy are never over ten minutes behind their frame; a robot's events, the chronicle and the statistics are complete (FR-013); `RenderTick` is never over a minute past the frame (FR-014); a save holds the current minute. Wait on conditions with a time limit, never on fixed sleeps
- [X] T035 [US4] Create `app/PublishPolicy.hpp`, pure and header-only: the states and events of data-model.md "Publishing"; tag `// REQ-275`
- [X] T036 [US4] In `app/SimulationHost.hpp` and `app/SimulationHost.cpp` publish by the policy; copy bonds, memories, economy and gangs by the ten minutes they belong to instead of the minute dividing by ten; flush after a pause or speed change without waiting; keep the player's own pause apart from the host's; hold `RenderTick` to at most one minute past the frame shown (research.md R7)
- [X] T037 [US4] In `app/GamePanels.cpp` take the frame once a picture, before `RenderTick`, also while a menu is open; check that the pause menu in `app/GamePause.cpp` and the exits in `app/GameWindow.cpp` work with a flush under way
- [X] T038 [US4] Move the host from module `ui` to new module `simulation-host` in `scripts/context_budget.py`; correct "publishes after each step" in section 4 of `docs/IMPLEMENTATION_GUIDE.md`; close REQ-275 with its pending user check, and hand the user quickstart.md "In the game" steps 1 to 7 (SC-002)

**Checkpoint**: the game itself, not only the runner, passes a day at x10000 in 10 s or less.

## Phase 7: US5 - Cities with many venues stay fast (P3, REQ-276)

**Goal**: weighing a venue costs less, if it is worth it.

**Independent test**: a day at 30,000 robots before and after this story alone.

- [X] T039 [US5] In `tests/VenueTests.cpp` add: within one minute a robot choosing after another sees the place it took, a changed price, and a venue that opened or closed (FR-009). It pins today's behaviour and stays whatever T040 finds
- [X] T040 [US5] In a throwaway copy outside the repository try research.md R8 (two distance trees per outing, a row per venue) and measure the 30,000 robot day; write the numbers into the REQ-276 entry of `docs/requirements/simulation-speed.md`
- [X] T041 [US5] If the trial saves at least a quarter of that day: implement it in `sim/src/Outings.cpp` and `sim/src/Transit.cpp`, rows remade when rooms, streets or settings change, price, guests and places read where they live; check SC-005; close REQ-276. If not: set REQ-276 to Paused with the numbers and the reason in `docs/requirements/simulation-speed.md` and `docs/REQUIREMENTS.md`; commit with T039 and push

## Phase 8: US6 - Speed is measured and does not slip back (P3)

**Goal**: prove that the measurement repeats and the guards guard.

**Independent test**: T042 and T043.

- [ ] T042 [US6] Run each case of quickstart.md "Speed" twice on one build and record the spread in the REQ-270 entry of `docs/requirements/simulation-speed.md`; check that ctest gives the same result with the PC busy (spec US6 scenario 3)
- [ ] T043 [US6] In a throwaway copy bring back each old way in turn and see a test fail: `Ride` starting as far back as the latest run (`tests/TimetableRideTests.cpp`), a ride memory that never remembers, and one that is not emptied (`tests/RideMemoryTests.cpp`). Strengthen a test that does not fail (FR-016)
- [ ] T044 [US6] Record 10,000 and 30,000 robots side by side after all steps, with time per game minute and memory, and what that means for 10 million robots at x1 (FR-018); check that kept data at 30,000 is at most four times that at 10,000 (FR-019); in the REQ-270 entry of `docs/requirements/simulation-speed.md`

## Phase 9: Polish

- [ ] T045 Run contracts/same-city.md between the REQ-270 runner and the last build, all four cases and the town at day 1000 (SC-006); confirm that `git log -p` since T004 shows no change (FR-002) to `sim/include/mechapunk/sim/Save.hpp`, `tests/fixtures/` or the settings
- [ ] T046 Fill a last column of measured results into "Targets confirmed" in `specs/003-simulation-speed/plan.md`; tick this file; commit and push
- [ ] T047 Report to the user: results against SC-001 to SC-008, the in-game checks still to do, and the late trains (research.md R10) as a candidate for `/speckit-bug-assess`

## Dependencies and order

- T001-T004, then T005-T010, then the stories.
- US1: REQ-271 before REQ-272, so each one's gain is measured alone.
- US2 needs T010 (room for `TrainsFor`) and nothing from US1; its target needs both.
- US3 shares REQ-274 with US2 and closes it.
- US4 needs nothing from the others, but SC-002 is reached only after US1 and US3.
- US5 comes after US1 to US3: its stop rule is judged on what they leave.
- US6 closes last: T043 needs US1's tests, T044 every step.

## Parallel opportunities

- Setup: T002 and T003.
- US1: T014 and T015. US2: T021 and T022 together; T026 once REQ-273 is closed. US4: T033 and T034.
- US4 touches only `app/` and can run beside US2 or US3 in its own worktree. Do not measure while another build or test runs.
- Everything else shares files or needs the measurement before it.

## Strategy

The MVP is US1 (T001 to T020): it removes most of the time in created cities. US2 follows at once, because New Game starts a town. Every "Close REQ-XXX" leaves a game that builds, plays and saves as before, so work can stop after any of them.
