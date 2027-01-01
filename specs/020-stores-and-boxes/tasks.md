# Tasks: Storerooms That Belong to Somebody, Boxes to Select

## Phase 1: User Story 1 - Every storeroom is somebody's (P1)

- [X] T001 [US1] `storeOf` and `backDoorX` in sim/include/mechapunk/sim/architect/LabPlan.hpp, set in sim/src/architect/LabInteriorMall.cpp and sim/src/architect/LabInteriorCivic.cpp, kept free in sim/src/architect/RoomUnits.cpp
- [X] T002 [US1] Doors, walls and shelves in app/LabInteriorWalls.cpp, app/LabFurnish.hpp and app/LabInteriorWorkRooms.cpp
- [X] T003 [US1] Goods, clicks and lamps of a store with its room in app/FloorRooms.cpp, app/CartonRooms.cpp, app/CityInteriors.cpp and app/CityInteriorsLights.cpp
- [X] T004 [US1] Tests in tests/BusinessRoomsTests.cpp and tests/CityHallInteriorTests.cpp

## Phase 2: User Story 2 - A box can be selected (P1)

- [X] T005 [US2] Numbers and shares of boxes in app/StoredBoxes.hpp and app/StoredBoxes.cpp, with tests/StoredBoxesTests.cpp
- [X] T006 [US2] Clicks in app/PickChoice.hpp, app/CityPicking.cpp and app/Selection.hpp, the outline in app/CityCartons.cpp
- [X] T007 [US2] The things of a box in app/SimulationHost.cpp and its page in app/InspectorGoods.cpp

## Phase 3: Polish

- [X] T008 Requirements, decisions, guide and module table
- [X] T009 Whole-city tests and balance over 40 days: 100 towns unchanged, two cities of 10,000 robots within their limits
- [X] T010 Independent review: Esc left the building with a box selected; boxes under the open floor; one rule for shared stores
- [ ] T011 The user's look at the game
