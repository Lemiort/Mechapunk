# Tasks: Open Arrivals

**Input**: [plan.md](./plan.md), [spec.md](./spec.md), [research.md](./research.md), [data-model.md](./data-model.md), [quickstart.md](./quickstart.md)

**Tests**: asked for by the constitution (a rule needs a test of the rule).

## Phase 1: Setup

- [X] T001 Record today's figures for 20 towns and the trials in specs/009-open-arrivals/research.md
- [X] T002 Write REQ-318 as open in docs/requirements/construction.md and docs/REQUIREMENTS.md

## Phase 2: Foundational

- [X] T003 Share one `Openings`, the free homes and the banks among the newcomers of a night in sim/src/Newcomers.cpp and sim/src/LifeCycle.cpp; a seed-7 save stays the same byte for byte

## Phase 3: User Story 1 - Newcomers fill the room there is (P1)

**Goal**: beds, jobs and seats are the only limits. **Independent test**: known numbers of each, one midnight, count `expected`.

- [X] T004 [US1] Write tests for beds, seats, seats already taken, no trains and a full shift in tests/ArrivalLimitsTests.cpp (FR-002, FR-004)
- [X] T005 [US1] Add `World::ExpectImmigrants` in sim/src/Newcomers.cpp and call it from sim/src/LifeCycle.cpp in place of the loop (FR-002, FR-004, FR-005)
- [X] T006 [US1] Remove `PopulationSettings.immigrantsPerNight` (data-model.md) from sim/include/mechapunk/sim/Settings.hpp, sim/src/Settings.cpp and the tests that set it (FR-001)
- [X] T007 [US1] Save version 95: sim/include/mechapunk/sim/Save.hpp, tests/fixtures/saves/v95-city.json, its README.md, tests/SaveFixtureTests.cpp, tests/SaveTests.cpp (FR-006)

## Phase 4: User Story 2 - The town's own jobless come first (P1)

**Goal**: nobody is brought for a job a resident waits for. **Independent test**: as many jobless as free jobs, nobody comes.

- [X] T008 [US2] Write tests with as many jobless as places and with fewer in tests/ArrivalLimitsTests.cpp (FR-003)
- [X] T009 [US2] Take the jobless from the free places in sim/src/Newcomers.cpp (FR-003)

## Phase 5: Polish

- [X] T010 Run quickstart.md: 20 towns against SC-001 to SC-003, the full-size city (SC-005), a full day's trains timed (SC-004), the functional claims
- [X] T011 Read-only review of the change, findings fixed
- [X] T012 Tick REQ-318 with its proof, mend REQ-049 in docs/requirements/, docs/IMPLEMENTATION_GUIDE.md and docs/DECISIONS.md, refresh docs/MODULES.md, the trace report and the architecture graph

## Dependencies

T003 before T005; T005 before T006; T006 before T007; T009 needs T005. US2 is not shipped apart from US1: without it the towns run into debt (research.md R1). One commit for T003 to T012.
