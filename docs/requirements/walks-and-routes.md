# Walks and routes

How robots get around: booked routes, walks, boarding, elevators and the route view.

REQ coverage: REQ-079..REQ-088, REQ-160..REQ-162, REQ-340, REQ-341, REQ-349, REQ-352..REQ-355.

## Implemented rules

- REQ-079 | Every walk is a saved, booked route: an ordered list of steps (Indoors, Stairs, Elevator, Street, StationStairs, Wait, Ride, Transfer) planned once at StartWalk and validated on load. | sim/include/mechapunk/sim/Route.hpp, tests/TransitTests.cpp, tests/ValidationRouteTests.cpp
- REQ-080 | The route, not the old five ride fields, answers trips; readers (view, robot page, statistics) follow its steps; booking is a cache rebuilt on load. | sim/src/Route.cpp, tests/BoardingTests.cpp, tests/ElevatorTests.cpp, tests/NavigationTests.cpp, tests/RouteTests.cpp
- REQ-081 | Elevators: buildings of 4+ floors have one car, those of 11+ two; a car holds 8 riders, and who finds it full waits for the next time. Robots take the elevator or the stairs, whichever is usually quicker; those with broken legs always the elevator. How cars run: REQ-355. | sim/include/mechapunk/sim/Elevators.hpp, tests/ElevatorTests.cpp, tests/NavigationTests.cpp
- REQ-082 | Train cars hold 16 seats and 24 standing places each, booked per place; a full train makes robots wait for the next run (up to 6), then walk. | sim/include/mechapunk/sim/Settings.hpp, tests/BoardingTests.cpp, tests/NavigationTests.cpp
- REQ-083 | Robots board and alight through booked doors, in the car nearest their platform exit; waits stand beside the door's car on the platform. | sim/src/Walks.cpp, tests/BoardingTests.cpp, tests/NavigationTests.cpp, tests/RouteWalksTests.cpp
- REQ-084 | Crowded lines get more trains: a 03:00 review adds one when a line left over 20 robots per train and headway stays above 1.5 minutes; City Hall pays metro.trainCost. | sim/src/MetroAuthority.cpp, tests/MetroAuthorityTests.cpp
- REQ-085 | Commuters learn crowded lines: a robot late for work because its trip beat the estimate leaves a minute earlier from then on, up to its generated punctuality. | sim/src/Arrivals.cpp
- REQ-086 | The view rides the booked route: elevator cars drawn moving in glass shafts, boarding through the booked door to the booked place, with no jumps between steps. | app/CityRoutes.cpp, tests/RouteWalksTests.cpp
- REQ-087 | The robot page shows the route as a table of linked rows (current step highlighted); Transport statistics plot robots left on platforms per day. | app/InspectorRobot.cpp, tests/RouteListsTests.cpp
- REQ-088 | Save formats v59-v63: Robot::route is saved (v59), the five ride fields are removed (v60), the nav settings group (v61), metro capacity settings and the leftOnPlatform counter (v62), and the per-line train count (v63). | sim/src/Save.cpp
- REQ-160 | No ride holds its place after it is over: riders leave their car's list as they get out (superseded by REQ-355, which has no bookings to forget). | sim/src/Elevators.cpp, tests/ElevatorTests.cpp
- REQ-161 | A rider whose building is raised, or who changes its plans, leaves nothing behind in the elevator (`Elevators::Run` drops riders whose step is gone). | sim/src/Elevators.cpp, tests/ElevatorTests.cpp
- REQ-162 | Cars serve the new floors of a building raised while they run; test Elevators.CarsFollowTheBuilding. | sim/src/Elevators.cpp, sim/src/Construction.cpp, tests/ElevatorTests.cpp
- REQ-340 | The camera stays with a followed robot inside buildings (user, 2027-01-01: it stopped at the entrance until the robot had reached its room). `CityView::PlaceOf` tells the building and floor a robot is on, walking or not; `FollowedFloor` opens that floor, goes on to the next with the robot and closes the building when it is outdoors. In a lift a robot is on each floor it passes, not on the lower of the two. A building opened has furniture to walk round, which can put a walker at the door back outside, so one just opened stays open for 0.1 minutes. Tried on 240 trips of two cities, 60 pictures a minute: the robot was drawn in every one, and opening a building took 6 to 7 ms on average, 97 at most. | app/Selection.hpp, app/GameSelection.cpp, app/CityRobots.cpp, app/WalkPoint.hpp, tests/SelectionTests.cpp
- REQ-341 | No leap at steps without time. The simulation gives no time to the way through a shop's street door and to some station stairs, so a robot vanished at the street corner and stood in the shop, up to 105 m on. `SpanOf` walks such steps together with the step on foot before them, else with the next that has time; those left after the last ride have until the robot arrives. Only the drawing: the saved routes and their times are as they were. | app/StepSpan.hpp, app/CityRoutes.cpp, tests/StepSpanTests.cpp
- REQ-349 | Lifts are seen, and riders go with them (user, 2027-01-01: a robot in a dormitory rose by itself). Every floor with a core in a building with lifts has a shaft (`LiftShaftsOf`, used by the walls, the ways and the cars): 2.2 m wide, or as wide as the core leaves beside its stair, at least 1.3 m; a building planned with one lift but run with two cars has the second shaft across the hall where that leaves 2 m, else the cars share one. A rider waits at the doors, steps in while they stand open and is as high as its car (`LiftRideAt`, `LiftMotion::FloorAt`) until it steps out, round the shaft's walls. The cars and sliding doors are drawn on the open floor. Floors without a core have no shaft: cinemas, and the halls of theaters and City Hall.
- REQ-352 | Robots climb stairs (user, 2027-01-01: the walk was played on them, and the way dropped a whole storey on one flight). `StairPoints` gives the half landing its true height and every flight its count of steps, and over the middle of a step a walker is as high as the step; a platform's stairs (`PushStairs`) have steps of 20 cm at most and are walked likewise. Going up or down steps a robot plays `StairsUp` or `StairsDown` (`RobotAct::ClimbingUp`, `ClimbingDown`); the time into the clip is the count of steps, two a round, so its feet stand on them. Steps nobody counted (the central station) are taken as 18 cm high. The open floor shows its stair whole past the cut (`KitPiece::stair`). Robots indoors stand on the floor's covering, 0.32 m over the storey's bottom; they stood 12 cm in it. | Done
- REQ-353 | Who is carried or waits stands (user, 2027-01-01: legs walked in a moving lift). `ActOnTheWay`: a robot without speed of its own - in a lift, at its doors, on a platform - stands; getting in and out it walks. | Done
- REQ-354 | To the lift a robot goes from the hall straight to the doors (user, 2027-01-01: it walked to the head of the stairs first). A way to or from a lift on an upper floor is cut at the point nearest the core's hall (`LiftHallOf`), not at the stair's landing. | app/RouteWalks.hpp, app/CityRoutes.cpp, tests/LiftTests.cpp
- REQ-355 | Elevators come when called (user, 2027-01-01). A robot calls when it has walked to the doors (30 s through the lobby, 6 s across an upper hall; `nav` settings). A car stands where it was left; the one that can be there first answers a call, goes on its way while anyone on board or ahead needs it, takes those going its way and then turns (`Elevators::Run`, saved as `WorldState::lifts`). Each tick runs the minute after it. A trip is planned with a whole round of the car as the wait (`LiftMinutes::worst`); when the robot gets out, the rest of its route moves to that minute (`World::LiftEnded`), and it takes the train it can catch then. Whoever still waits when its plan runs out is put off minute by minute. Nobody arrives at a venue before it opens. The view draws the cars' real movement. | sim/src/Elevators.cpp, sim/src/Walks.cpp, app/LiftRide.hpp, tests/ElevatorTests.cpp, tests/LiftTests.cpp

## Pending user checks

- User to check elevator rides, booked boarding and the route table in the game (most view steps not yet seen).

## Open and paused steps

#### REQ-362 (Open): A place for each robot that waits for a lift

- Status: Open (specs/021-crowds-in-place)
- Module(s): app/LiftQueue.cpp, app/CityRoutes.cpp
- Save change: no
- Robots waiting at the same lift doors each have a place of their own, at least 0.38 m apart while the hall has room, the way out of the doors free; they walk to it and from it.

#### REQ-364 (Open): Robots step aside for each other

- Status: Open (specs/021-crowds-in-place)
- Module(s): app/StepAside.cpp, app/CityView.cpp
- Save change: no
- Walkers near the camera pass beside each other where there is room, without changing when they arrive.
