# Tasks: Visible Shopping and Opened Boxes

**Input**: [spec.md](./spec.md), [plan.md](./plan.md), [research.md](./research.md), [data-model.md](./data-model.md), [quickstart.md](./quickstart.md)

**Tests**: asked for by the constitution (a rule needs a test of the rule).

## Phase 1: Setup

- [x] T001 Point .specify/feature.json and CLAUDE.md at specs/015-visible-shopping

## Phase 2: User Story 1 - See a robot shop (P1)

**Goal**: customers at the shelves, with a bag until home. **Independent test**: pictures of shops and walkers.

- [x] T002 [US1] The fist's way and the bag's place in app/RobotHand.cpp and app/RobotStore.cpp; tests in tests/RobotHandTests.cpp (FR-003)
- [x] T003 [US1] The bag in app/Props.cpp; `RobotOutfit.bag` and `CarriedBag.position` (data-model.md) in app/RobotCast.cpp, drawn in app/CityView.cpp (FR-002)
- [x] T004 [US1] Places at the shelves in app/FloorRooms.cpp, taken first (data-model.md, `RoomPlan.sought`) in app/RoomSpots.cpp; tests in tests/RoomSpotsTests.cpp and tests/BusinessRoomsTests.cpp (FR-001)

## Phase 3: User Story 2 - See the shelf change (P1)

**Goal**: open boxes, goods of this minute. **Independent test**: the counts of boxes and things.

- [x] T005 [US2] The open box (data-model.md, `PlacedCarton.open`) in app/CartonShelves.cpp and app/ShelfGoods.cpp; tests in tests/ShelfGoodsTests.cpp and tests/CartonShelvesTests.cpp (FR-004)
- [x] T006 [US2] `StoreCounts` of the opened building (data-model.md, `WorldFrame.opened`) in app/SimulationHost.cpp, used in app/CityCartons.cpp and app/GamePanels.cpp; test in tests/SimulationHostTests.cpp (FR-005)

## Phase 4: Polish

- [x] T007 Read-only review of the change, findings fixed
- [x] T008 REQ-347 and REQ-348 with the documents and the graph; the views timed in four cities (SC-003)
- [ ] T009 The user's look at the game

**Order**: T002 before T003; the two stories stand alone.
