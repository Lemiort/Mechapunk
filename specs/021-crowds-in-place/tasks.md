# Tasks: Crowds in Their Place

Each story ends with the gates of the constitution: build, unit and game-start tests, `python scripts/context_budget.py`, and an independent review.

## Phase 1: Setup

- [x] T001 Register REQ-361 to REQ-364 as open steps in docs/REQUIREMENTS.md, docs/requirements/rendering-and-weather.md, docs/requirements/walks-and-routes.md and docs/requirements/quality.md

## Phase 2: User Story 1 - Hospital staff on their feet (P1)

**Goal**: nobody lies down at work. **Independent test**: SC-001.

- [x] T002 [US1] Test in tests/FloorRoomsTests.cpp: beds in a workspace give standing places that face them, beds in a clinic and a home lying ones; bring tests/PlaceRulesTests.cpp in line
- [x] T003 [US1] The rule in `FormOf` in app/FloorRooms.cpp
- [x] T004 [US1] Test over two cities and a day in tests/BusinessRoomsTests.cpp: no worker lies down, no two share a place; pictures of a ward, a clinic and a precinct with tools/building_trial
- [x] T005 [US1] Gates, docs, commit and push

## Phase 3: User Story 2 - A place for each robot that waits (P1)

**Goal**: no two share a place before the lift doors. **Independent test**: SC-002.

- [x] T006 [P] [US2] Tests in tests/LiftQueueTests.cpp: places apart and off the doors' middle, kept while others come and go, clear of walls, a full hall, a building without a shaft
- [x] T007 [US2] Places and who has them in app/LiftQueue.hpp and app/LiftQueue.cpp, with a module in scripts/context_budget.py and the CMake lists
- [x] T008 [US2] The walk to the place, the wait there, the way in, and the way over to the second car in app/CityRoutes.cpp and app/RouteWalks.hpp
- [x] T009 [US2] Test in tests/LiftQueueTests.cpp: a robot followed through its wait in small steps never moves faster than it walks; a morning in two cities for SC-002
- [x] T010 [US2] Gates, docs, pictures of a full hall, commit and push

## Phase 4: User Story 3 - A smooth picture in the rush hour (P2)

**Goal**: 33.3 ms with 23,000 robots at 06:30. **Independent test**: SC-003. Needs the PC free for timing.

- [x] T011 [US3] A rush-hour case in tools/building_trial/Rush.cpp: the views with the city's clock running, the time split into placing robots, handing them on and drawing, and the same without robots, without shadows and without reflections
- [x] T012 [US3] Measure and write the findings into specs/021-crowds-in-place/research.md (R3). **Stop and plan again if walking robots are not the cause**
- [x] T013 [P] [US3] Tests in tests/StepWaysTests.cpp: kept points equal points built anew at every minute of a route, and are dropped when the route, the building or the lift changes
- [x] T014 [US3] Keep the points of a step in app/StepWays.hpp and app/StepWays.cpp, used by app/CityRoutes.cpp
- [x] T015 [US3] Leave out what cannot be seen: robots out of sight between their turns, and those at lift doors in buildings not open, in app/CityView.cpp
- [x] T016 [US3] Place far robots every few pictures (app/RobotPace.cpp) and carry them on in between
- [x] T017 [US3] The same robots in the same places: compared as numbers on the user's city (research.md, R3a)
- [x] T018 [US3] The rush hour in scripts/speed_check.py and scripts/quality_limits.json, with tests/quality_scripts_test.py and docs/requirements/quality.md
- [x] T019 [US3] Full speed check, gates, docs, commit and push. The limit is not met in three rush-hour views: REQ-363 stays open (research.md, R3a)

## Phase 5: User Story 4 - Robots step aside (P3)

**Goal**: walkers near the camera pass beside each other. **Independent test**: SC-005. Starts after T019.

- [ ] T020 [P] [US4] Tests in tests/StepAsideTests.cpp: two that meet pass apart, one that overtakes goes round, alone there is no shift, small steps give small shifts, never into a wall
- [ ] T021 [US4] The shift and the grid of cells in app/StepAside.hpp and app/StepAside.cpp, with a module in scripts/context_budget.py and the CMake lists
- [ ] T022 [US4] Use it in app/CityView.cpp for robots near the camera, with the click marker and the outline
- [ ] T023 [US4] Count overlapping pairs before and after for SC-005; pictures of a pavement and a corridor
- [ ] T024 [US4] Full speed check, gates, docs, commit and push

## Phase 6: Polish

- [ ] T025 The same city byte for byte before and after the feature (SC-006)
- [ ] T026 docs/IMPLEMENTATION_GUIDE.md, docs/MODULES.md, docs/TRACE_REPORT.md and the architecture graph
- [ ] T027 The user's look at the game

## Dependencies

- T001 comes first. Stories 1 and 2 need nothing else and may go in either order.
- Story 3 needs neither, but T008 and T014 both change app/CityRoutes.cpp, so they go one after the other.
- Story 4 needs Story 3.
- In parallel: T006 beside Story 1, T013 beside T011, T020 beside T018.

## Smallest useful part

Stories 1 and 2 alone fix two of the faults the user saw, and only change the drawing.
