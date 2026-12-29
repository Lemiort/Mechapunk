# Tasks: Hall Glass

**Input**: [plan.md](./plan.md), [spec.md](./spec.md), [research.md](./research.md), [quickstart.md](./quickstart.md)

## Phase 1: Setup

- [X] T001 Write REQ-319 as open in docs/requirements/buildings-and-kit.md and docs/REQUIREMENTS.md

## Phase 2: User Story 1 - A tall hall looks like one hall (P1)

**Independent test**: street views of the three buildings in the object viewer.

- [X] T002 [US1] Write tests that a hall's panes share one box, also when a door or an open floor cuts them, in tests/HallGlassTests.cpp (FR-001, FR-004)
- [X] T003 [US1] Give panes their hall in app/HallGlass.hpp, app/KitHalls.cpp, app/BuildingKitInternal.hpp and app/KitLook.cpp (FR-001, FR-002)
- [X] T004 [US1] Draw the pictures in scripts/make_hall_atlas.py and assets/textures/halls.png (FR-002)
- [X] T005 [US1] Trace the hall in assets/shaders/InteriorWindow.fsh and app/InteriorWindowLook.cpp; load the picture in app/BootAssets.cpp and app/GameRenderer.cpp (FR-001, FR-003, FR-006)
- [X] T006 [US1] Draw the halls of far buildings in app/FacadeKinds.cpp and app/SimpleBuilding.cpp; bake the wall tiles again into assets/textures/facades (FR-004)

## Phase 3: User Story 2 - The theater gets a grand lobby (P2)

- [X] T007 [US2] Give the theater's lobby a glass front in app/BuildingKitInternal.hpp, with its test in tests/HallGlassTests.cpp (FR-005)

## Phase 4: Polish

- [X] T008 Street views of the four buildings in app/ObjectList.cpp or app/LabBuilding.hpp; the user sees the pictures (SC-001)
- [X] T009 Read-only review, findings fixed; ctest, graphics check, speed check (SC-002)
- [X] T010 Tick REQ-319 with its proof; docs/IMPLEMENTATION_GUIDE.md, docs/DECISIONS.md, docs/MODULES.md, trace report, architecture graph

## Dependencies

T003 before T005 to T007. One push, after T008.
