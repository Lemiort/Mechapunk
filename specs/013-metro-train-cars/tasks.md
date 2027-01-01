# Tasks: Metro Cars You Can Select

**Input**: [spec.md](./spec.md), [plan.md](./plan.md), [research.md](./research.md), [data-model.md](./data-model.md), [quickstart.md](./quickstart.md)

**Tests**: asked for by the constitution (a rule needs a test of the rule).

## Phase 1: Setup

- [X] T001 Write REQ-342 and REQ-343 as open in docs/requirements/metro.md and docs/REQUIREMENTS.md
- [X] T002 Point .specify/feature.json and CLAUDE.md at specs/013-metro-train-cars

## Phase 2: Foundational

- [X] T003 Add `TrainCar`, `Selection.train` and `Selection.car` (data-model.md, `Selection.train`, `Selection.car`) in app/Selection.hpp, and count them as selected in app/PauseMenu.hpp; tests in tests/SelectionTests.cpp and tests/PauseMenuTests.cpp

## Phase 3: User Story 1 - Click a metro car (P1)

**Goal**: a click selects and outlines one car. **Independent test**: click cars that run, stand and wait.

- [X] T004 [US1] Write tests for the box, the choice between robot, car and building, and the car that keeps its number over a service day in tests/TrainPickTests.cpp and tests/PickChoiceTests.cpp (FR-001, FR-003, FR-004)
- [X] T005 [US1] Add the car's box and `AheadCar` in app/TrainPick.hpp and the train in app/PickChoice.hpp
- [X] T006 [US1] Remember the drawn cars in app/CityTrains.cpp and meet them in app/CityPicking.cpp; select in app/GameSelection.cpp
- [X] T007 [US1] Outline the selected car in app/TrainModels.cpp, app/SelectionOutline.cpp, app/GameRenderer.cpp and app/GamePanels.cpp (FR-002)

## Phase 4: User Story 2 - Read about the car and its train (P1)

**Goal**: a page for the car. **Independent test**: compare page and picture.

- [X] T008 [US2] Write tests for what a train does, its stops and its riders in tests/TrainListsTests.cpp (FR-005, FR-006)
- [X] T009 [US2] Add `TrainFacts` and `Rider` (data-model.md, `TrainFacts`, `Rider`) in app/TrainLists.hpp and app/TrainLists.cpp
- [X] T010 [US2] Draw the page in app/InspectorTrain.cpp, called from app/Inspector.cpp; the driver from app/CityDrivers.cpp (FR-006, FR-007)

## Phase 5: User Story 3 - Reach a train from other pages (P2)

**Goal**: links to trains. **Independent test**: from a line's page to a train.

- [X] T011 [US3] Add `TrainLink` in app/Links.cpp and use it in app/InspectorLine.cpp and app/InspectorRobot.cpp; "Look at" goes to the selected car (FR-008, FR-009)

## Phase 6: Polish

- [X] T012 Add pictures and counted clicks to tools/building_trial/ and run quickstart.md; record the figures in specs/013-metro-train-cars/research.md
- [X] T013 Read-only review of the change, findings fixed
- [X] T014 Close the requirements with their proof, refresh docs/MODULES.md, the trace report and the architecture graph
- [ ] T015 The user's look at the game

## Dependencies

T003 before all stories. T005 before T006 and T009. T006 before T007. T009 before T010, T010 before T011. One commit for all.
