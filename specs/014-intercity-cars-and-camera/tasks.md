# Tasks: Intercity Cars, One Camera Row and Speed

**Input**: [spec.md](./spec.md), [plan.md](./plan.md), [research.md](./research.md), [data-model.md](./data-model.md), [quickstart.md](./quickstart.md)

**Tests**: asked for by the constitution (a rule needs a test of the rule).

## Phase 1: Setup

- [x] T001 Point .specify/feature.json and CLAUDE.md at specs/014-intercity-cars-and-camera

## Phase 2: Foundational

- [x] T002 Extend `TrainCar` and `Selection` (data-model.md, `TrainCar.line`, `TrainCar.train`, `TrainCar.car`) in app/Selection.hpp and Esc in app/PauseMenu.hpp; tests in tests/SelectionTests.cpp and tests/PauseMenuTests.cpp

## Phase 3: User Story 1 - Look once, or lock the camera (P1)

**Goal**: two separate things, the same on both pages. **Independent test**: both on a robot and a car.

- [x] T003 [US1] One lock and one jump in app/Game.hpp, app/GamePanels.cpp, app/GameSelection.cpp and app/GameWindow.cpp (FR-001, FR-002)
- [x] T004 [US1] The shared first rows in app/InspectorInternal.hpp, used by app/InspectorRobot.cpp and app/InspectorTrain.cpp (FR-003)

## Phase 4: User Story 2 - Select an intercity car (P1)

**Goal**: click, outline and page. **Independent test**: all four cars, on the line and in the hall.

- [x] T005 [US2] Tests for the numbers, boxes and facts in tests/IntercityWayTests.cpp and tests/TrainListsTests.cpp (FR-004, FR-005, FR-006)
- [x] T006 [US2] Numbers and boxes (data-model.md, `CarBox.low`, `CarBox.high`) in app/IntercityWay.cpp, app/IntercityTrain.cpp and app/TrainPick.hpp; clicks and outline in app/CityIntercity.cpp and app/CityPicking.cpp
- [x] T007 [US2] `IntercityFacts` (data-model.md, `IntercityFacts.doing`, `IntercityFacts.platform`, `IntercityFacts.arrives`, `IntercityFacts.leaves`) in app/TrainLists.cpp, the page and the station's list in app/InspectorTrain.cpp and app/Inspector.cpp (FR-006, FR-007)
- [x] T008 [US2] The station opens for a car in its hall, in app/CityIntercity.cpp and app/GameSelection.cpp (FR-008)

## Phase 5: User Story 3 - Read the speed (P2)

**Goal**: the speed on both pages. **Independent test**: against the drawn movement.

- [x] T009 [US3] The selected one's speed in app/CityRobots.cpp, app/CityTrains.cpp and app/Speed.hpp (FR-009)

## Phase 6: Polish

- [x] T010 Counted clicks, steps, speeds and pictures in tools/building_trial/Trains.cpp; figures in specs/014-intercity-cars-and-camera/research.md
- [x] T011 Read-only review of the change, findings fixed
- [x] T012 REQ-344..346 with their proof, README.md, docs/MODULES.md, the trace report and the architecture graph
- [ ] T013 The user's look at the game

## Dependencies

T002 before all stories. T005 before T006 and T007. T006 before T008. T009 needs only T002. One commit for all.
