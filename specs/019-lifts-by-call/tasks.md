# Tasks: Lifts Come When Called

## Phase 1: User Story 1 - Straight to the lift (P1)

- [X] T001 [US1] `LiftHallOf` in app/RouteWalks.hpp and the halls in app/CityRoutes.cpp, with the test in tests/LiftTests.cpp

## Phase 2: User Story 2 - The lift comes when called (P1)

- [X] T002 [US2] The cars, their calls and events in sim/include/mechapunk/sim/Elevators.hpp and sim/src/Elevators.cpp
- [X] T003 [US2] Planning by the worst case and moving the rest of the route in sim/src/Walks.cpp and sim/src/Transit.cpp
- [X] T004 [US2] Save version 104 in sim/src/Save.cpp, checks in sim/src/ValidationRoutes.cpp, fixture tests/fixtures/saves/v104-city.json
- [X] T005 [US2] The real cars in app/LiftRide.hpp, app/CityLifts.cpp, app/CityRoutes.cpp, app/SimulationHost.cpp and app/RouteLists.cpp
- [X] T006 [US2] Tests in tests/ElevatorTests.cpp, tests/LiftTests.cpp and tests/NavigationTests.cpp

## Phase 3: Polish

- [X] T007 Speed, waits and balance over 40 days against the version before: 10,000 robots 2,113 against 2,209 game minutes a second, 30,000 332 against 337; a wait of 18 s on average, 36 s for 95 of 100
- [X] T008 Requirements, decisions, guide and module table
- [X] T009 Independent review
- [ ] T010 The user's look at the game
