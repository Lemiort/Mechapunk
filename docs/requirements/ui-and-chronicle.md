# Inspector and chronicle

The inspector's organization pages, links and lists, and the saved chronicle of notable events with its pages.

REQ coverage: REQ-001..REQ-006, REQ-019..REQ-025, REQ-257, REQ-292, REQ-331, REQ-345, REQ-346, REQ-351.

## Implemented rules

- REQ-001 | [visual] The inspector shows an organization: kind, sector, facts, books, owners with shares, every owned room grouped by building, every worker with shift and job. | app/InspectorOrganization.cpp
- REQ-002 | [visual] Banks show loans given per borrower and savers count; industry shows pay percent; property and worker lists clip smoothly with thousands of rooms. | app/InspectorOrganization.cpp
- REQ-003 | [visual] Every robot, organization, building and room name in the inspector and statistics is a link that switches the inspector to that object; double-click on a robot still jumps the camera. | app/Links.hpp
- REQ-004 | [visual] BuildingLink, OrganizationLink and AccountLink select their object; a scrapped robot reads as plain text; accounts with none read "nobody". | app/Links.cpp
- REQ-005 | Property, worker and loan lists are plain sorted functions (OrganizationLists) tested without a window; order never jumps between frames. | app/OrganizationLists.cpp, tests/OrganizationListsTests.cpp
- REQ-006 | Selecting an organization keeps the open building; selecting a robot, room or building clears it; statistics names open pages through the same request. | app/GameSelection.cpp
- REQ-019 | Save format v19: a saved chronicle of up to 5000 notable events (scrapped, arrived, friends/rivals, fired, promoted, evicted, bought home, unit opened/closed, gang events, big emissions), oldest first. | sim/include/mechapunk/sim/World.hpp, tests/ChronicleTests.cpp
- REQ-257 | [visual] A site's page and the list of sites call a cinema or a theater a venue, and the page says that venues are short and for how many robots each is wanted. | app/InspectorProject.cpp, app/StatisticsConstruction.cpp
- REQ-020 | Chronicle entries survive saves and migrations; validation rejects out-of-order or overfull chronicles. | sim/src/Validation.cpp, tests/ChronicleTests.cpp, tests/SaveTests.cpp
- REQ-021 | Save format v21: each chronicle entry carries the account its money moved for; older entries carry none, so an organization's money history starts when the game runs the save. | sim/include/mechapunk/sim/Chronicle.hpp, tests/ChronicleTests.cpp
- REQ-022 | The Statistics Chronicle tab: newest first, clipped, every robot, room, building and organization a link; filters by group, day range and name search. | app/StatisticsChronicle.cpp, tests/ChronicleListsTests.cpp
- REQ-023 | The robot page's History section shows that robot's entries. | app/InspectorHistory.cpp, tests/ChronicleListsTests.cpp
- REQ-024 | Room and building pages show "What happened here" (entries about the room or any of its rooms). | app/InspectorChronicle.cpp, tests/ChronicleListsTests.cpp
- REQ-025 | The organization page's History covers its rooms, its workers and emissions naming it as account. | app/InspectorChronicle.cpp, tests/ChronicleListsTests.cpp
- REQ-292 | A click on a robot selects it, also on the open floor of a building: a robot wins over the room it stands in, of robots close together the one aimed at best is taken, and a robot behind another building is not. | app/PickChoice.hpp, app/CityPicking.cpp, tests/PickChoiceTests.cpp
- REQ-331 | The selected room of the open floor - a home, a shop, any room - stands in a white box: the twelve edges of the space it takes, thicker from far away, besides the tint on its floor. | app/RoomBox.hpp, app/CityInteriors.cpp, tests/RoomBoxTests.cpp
- REQ-345 | The pages of a robot and of a train's car begin with the same rows, and "Look at" and "Lock camera" are two things (user, 2027-01-01): the first moves the camera there once, the second, also on F, keeps it there until it is switched off, the camera is moved or something that stands still is selected. | app/InspectorInternal.hpp, app/Selection.hpp, app/GamePanels.cpp, app/GameSelection.cpp, tests/SelectionTests.cpp
- REQ-346 | Both pages show the present speed in km/h of game time: a walk's from its length and minutes, a train's and its riders' from where they are drawn 0.005 minutes before and after (user, 2027-01-01). | app/Speed.hpp, app/CityRobots.cpp, app/CityTrains.cpp, tests/TrainListsTests.cpp, tools/building_trial/Trains.cpp
- REQ-351 | A robot's page has "Skip to next event" (key J; user, 2027-01-01): the city runs as fast as it goes until the robot sets off, arrives, begins or ends work or has news in its history, small talk and the nightly rent left out, and stops in that very minute; then it is paused or runs at the speed it had. Pressing again, any word on the pause, or a save stops the skip; so do three days without an event and the robot's end. The worker is held and takes the minutes as single steps, so no batch of minutes runs past the event, and the simulation itself is not touched. | app/PublishPolicy.hpp, app/SimulationHost.cpp, app/InspectorRobot.cpp, app/GameSelection.cpp, tests/SkipTests.cpp

## Open and paused steps

## Pending user checks

- User to check the inspector's pages, links and lists in the game.
- User to check the chronicle pages in the game.
- User to try "Look at", "Lock camera" and the speed on a robot, a metro car and an intercity car (specs/014-intercity-cars-and-camera, T013).
