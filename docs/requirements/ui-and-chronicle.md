# Inspector and chronicle

The inspector's organization pages, links and lists, and the saved chronicle of notable events with its pages.

REQ coverage: REQ-001..REQ-006, REQ-019..REQ-025, REQ-257 (open), REQ-292.

## Implemented rules

- REQ-001 | [visual] The inspector shows an organization: kind, sector, facts, books, owners with shares, every owned room grouped by building, every worker with shift and job. | app/InspectorOrganization.cpp
- REQ-002 | [visual] Banks show loans given per borrower and savers count; industry shows pay percent; property and worker lists clip smoothly with thousands of rooms. | app/InspectorOrganization.cpp
- REQ-003 | [visual] Every robot, organization, building and room name in the inspector and statistics is a link that switches the inspector to that object; double-click on a robot still jumps the camera. | app/Links.hpp
- REQ-004 | [visual] BuildingLink, OrganizationLink and AccountLink select their object; a scrapped robot reads as plain text; accounts with none read "nobody". | app/Links.cpp
- REQ-005 | Property, worker and loan lists are plain sorted functions (OrganizationLists) tested without a window; order never jumps between frames. | app/OrganizationLists.cpp, tests/OrganizationListsTests.cpp
- REQ-006 | Selecting an organization keeps the open building; selecting a robot, room or building clears it; statistics names open pages through the same request. | app/GameSelection.cpp
- REQ-019 | Save format v19: a saved chronicle of up to 5000 notable events (scrapped, arrived, friends/rivals, fired, promoted, evicted, bought home, unit opened/closed, gang events, big emissions), oldest first. | sim/include/mechapunk/sim/World.hpp, tests/ChronicleTests.cpp
- REQ-020 | Chronicle entries survive saves and migrations; validation rejects out-of-order or overfull chronicles. | sim/src/Validation.cpp, tests/ChronicleTests.cpp, tests/SaveTests.cpp
- REQ-021 | Save format v21: each chronicle entry carries the account its money moved for; older entries carry none, so an organization's money history starts when the game runs the save. | sim/include/mechapunk/sim/Chronicle.hpp, tests/ChronicleTests.cpp
- REQ-022 | The Statistics Chronicle tab: newest first, clipped, every robot, room, building and organization a link; filters by group, day range and name search. | app/StatisticsChronicle.cpp, tests/ChronicleListsTests.cpp
- REQ-023 | The robot page's History section shows that robot's entries. | app/InspectorHistory.cpp, tests/ChronicleListsTests.cpp
- REQ-024 | Room and building pages show "What happened here" (entries about the room or any of its rooms). | app/InspectorChronicle.cpp, tests/ChronicleListsTests.cpp
- REQ-025 | The organization page's History covers its rooms, its workers and emissions naming it as account. | app/InspectorChronicle.cpp, tests/ChronicleListsTests.cpp
- REQ-292 | A click on a robot selects it, also on the open floor of a building: a robot wins over the room it stands in, of robots close together the one aimed at best is taken, and a robot behind another building is not. | app/PickChoice.hpp, app/CityPicking.cpp, tests/PickChoiceTests.cpp

## Open and paused steps

#### REQ-257 (Open): V5 - Venue sites in the view

- Status: Open (planned, dispatchable)
- Module(s): inspector, statistics (this is the view-side half of task V)
- Save change: no
- Depends on: V4 (REQ-256)
- Do: (1) Both `KindOf`: a Venue building reads "a venue" / "venue". (2) `ReasonOf`: `VenuesShort` reads "venues short: the city has fewer cinemas or theaters than one per {city.residentsPerVenue} robots, or its halls are packed" (pass the city settings in beside the construction ones).
- Tests: none (view text).
- Check: build, ctest; quick run byte-identical to V4's.
- Open files: `app/InspectorProject.cpp` (`KindOf`, `ReasonOf`), `app/StatisticsConstruction.cpp` (`KindOf`).
- Audit note (2026-12-22): scope unchanged - both `KindOf`s and `ReasonOf` exist and take the new Venue building and the `VenuesShort` reason once V4 lands; no save impact.

## Pending user checks

- User to check the inspector's pages, links and lists in the game.
- User to check the chronicle pages in the game.
