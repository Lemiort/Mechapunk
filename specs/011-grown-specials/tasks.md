# Tasks: Special Buildings in Growing Towns

**Input**: [plan.md](./plan.md), [spec.md](./spec.md), [research.md](./research.md), [data-model.md](./data-model.md), [quickstart.md](./quickstart.md)

**Tests**: asked for by the constitution (a rule needs a test of the rule).

## Phase 1: Setup

- [X] T001 Count today's special buildings in generated cities and a grown town in specs/011-grown-specials/research.md
- [X] T002 Write REQ-320 as open in docs/requirements/construction.md

## Phase 2: Foundational

- [X] T003 Move the halls of a venue building out of `MakeVenueBuilding` into `VenueHallsOf` in sim/src/CityBuildings.cpp and share `PlaceWorkspaces` and the mall's units through sim/src/CityInternal.hpp; the quick run stays the same byte for byte (REQ-253)
- [X] T004 Give `World::StartSite` a style in sim/src/ConstructionSites.cpp

## Phase 3: User Story 1 - Malls, cinemas and theaters (P1)

**Goal**: they rise with the population. **Independent test**: a town asked for one per few robots.

- [X] T005 [US1] Write tests for each building, one site at a time and packed halls in tests/ConstructionVenuesTests.cpp (FR-001 to FR-006)
- [X] T006 [US1] Add `CitySettings.residentsPerVenue`, `CitySettings.residentsPerMall` and `Project.reason` `VenuesShort` (data-model.md) in sim/include/mechapunk/sim/Settings.hpp, sim/src/Settings.cpp, sim/include/mechapunk/sim/Construction.hpp and sim/src/Save.cpp
- [X] T007 [US1] Add what is short and the end of a special site in sim/src/ConstructionVenues.cpp, called from sim/src/Construction.cpp; no rooms floor by floor in sim/src/ConstructionFloors.cpp
- [X] T008 [US1] Name the kind and the reason in app/InspectorProject.cpp and app/StatisticsConstruction.cpp (REQ-257)

## Phase 4: User Story 2 - Workplaces of every kind (P2)

**Goal**: five in eleven new workplaces are special. **Independent test**: a town short of jobs.

- [X] T009 [US2] Write tests for the share, the rooms and hours, and that they are not rebuilt in tests/ConstructionVenuesTests.cpp (FR-007 to FR-009)
- [X] T010 [US2] Choose the kind in sim/src/ConstructionVenues.cpp; skip special buildings in sim/src/ConstructionWorkplaceRedevelopment.cpp

## Phase 5: User Story 3 - Halls stay halls (P2)

**Goal**: no cinema under a home. **Independent test**: empty every hall and watch.

- [X] T011 [US3] Write the tests in tests/CityVenueStyleTests.cpp (FR-010)
- [X] T012 [US3] Hall kinds and mall units in sim/src/Units.cpp, sim/src/Venues.cpp and sim/include/mechapunk/sim/Venues.hpp (REQ-254)

## Phase 6: Polish

- [X] T013 Save version 96: sim/include/mechapunk/sim/Save.hpp, tests/fixtures/saves/, tests/SaveFixtureTests.cpp
- [X] T014 Add a claim that a grown town has every special building in tests/functional/ (SC-001)
- [X] T015 Run quickstart.md and record the figures in specs/011-grown-specials/research.md
- [X] T016 Read-only review of the change, findings fixed
- [X] T017 Close the requirements with their proof, mend docs/DECISIONS.md, ROADMAP.md and docs/IMPLEMENTATION_GUIDE.md, refresh docs/MODULES.md, the trace report and the architecture graph

- [X] T018 Raise a workplace in a town that stopped growing for want of work: `GrowthStalled` in sim/src/ConstructionRules.cpp, called from sim/src/Construction.cpp, its test in tests/ConstructionWorkplacesTests.cpp (FR-012; found by T015, research.md R8)

## Dependencies

T003 and T004 before T007; T006 before T007; T007 before T010; T012 before T015. One commit for all.
