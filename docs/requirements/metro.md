# Metro and transit

Guideway and track laying, timetables, trains, the metro authority and growth planner, stations and platform roofs, transit demand.

REQ coverage: REQ-051, REQ-068..REQ-078, REQ-155..REQ-159, REQ-190..REQ-195, REQ-210..REQ-212, REQ-342, REQ-343.

## Implemented rules

- REQ-051 | Metro opens stations as the town spreads (metro.stationReachMeters/minBuildings/stationCost, City Hall pays); the Metro Authority is founded with the first line and a crew room; the view follows. | sim/src/MetroAuthority.cpp, tests/MetroAuthorityTests.cpp, tests/TransitGrowthTests.cpp
- REQ-068 | A guideway is saved: track nodes with two sides, cubic Bezier segments with lengths laid in mm once, crossings and platforms; moves are segment plus direction. | sim/include/mechapunk/sim/Guideway.hpp, tests/GuidewayTests.cpp, tests/SaveTests.cpp
- REQ-069 | Lines are saved paths over the guideway - stations, level, cycle of moves, stops including reversal stops - laid at generation and checked on load. | sim/src/TrackLaying.cpp, tests/TrackLayingTests.cpp
- REQ-070 | A timetable built from guideway and lines keeps trains of different lines apart on shared track, crossings and switches; a grid city's timetable matches the old formula. | sim/include/mechapunk/sim/Timetable.hpp, tests/TimetableTests.cpp
- REQ-071 | The metro runs on the timetable: Ride/TrainAt/NextStopAt/PlanDriverRun query it; Route goes over lines, not axes. | sim/include/mechapunk/sim/Metro.hpp, tests/MetroTests.cpp
- REQ-072 | Growth lays track round corners (quarter arcs, 15 m radius, 200 m/min), climbing or dropping 6 m on the curve; level follows street direction. | sim/src/TrackExtension.cpp, tests/TrackExtensionTests.cpp
- REQ-073 | Lines can branch and share track: shared blocks split segments into junctions; the timetable holds both lines' trains apart on them. | sim/src/TrackExtension.cpp, tests/TrackExtensionTests.cpp
- REQ-074 | City Hall opens a station at any reachable node and pays metro.trackCostPerBlock for its connecting track; an unconnected station waits and is retried nightly. | sim/src/TransitGrowth.cpp
- REQ-075 | Each line saves its own depot; depot track (spur, throat, sidings) is laid in the sim and trains leave by it; depots are only raised where track fits. | sim/src/DepotTrack.cpp, tests/DepotTrackTests.cpp, tests/MetroAuthorityTests.cpp
- REQ-076 | The view draws the guideway - deck beams, rails, columns, bumpers, curves - with stations and stairs per platform; riders use the platform end their route names. | app/CityTracks.cpp, tests/MetroTests.cpp
- REQ-077 | [visual] Lines and stations are inspectable: a line page, a station page, and links from the robot page's riding line. | app/InspectorLine.cpp
- REQ-078 | Save formats v52-v56: the guideway, lines, per-line depot and validation of the whole graph; validation refuses broken geometry, cycles and depots. | sim/src/ValidationGuideway.cpp, tests/MetroAuthorityTests.cpp, tests/ValidationTests.cpp
- REQ-155 | Detailed models draw the metro train - yellow body in glossy car paint that shows reflections of the city, black front mask, black doors, glass windows, an interior with poles, seats, bogies and lights - replacing the old single-door car prop. A car's seats and its closed door leaves are joined into one model each, and cars that neither the picture nor a shadow in it shows are not drawn. | app/TrainLook.hpp, app/TrainModels.cpp, app/JoinedCopies.cpp, app/ShadowReach.cpp, scripts/export_forma.py
- REQ-156 | Each car has two doors a side; the door leaves slide apart on the platform side as the doors open, standing round the sim's booked DoorAt points. | app/CityTrains.cpp, tests/MetroModelTests.cpp
- REQ-157 | Seats and standing places fit the car: a seat sits at least 0.9 m from a door's middle and ends before the cab; 16 seats and 24 standing places fit. | sim/include/mechapunk/sim/Boarding.hpp
- REQ-158 | The car behind is the same model turned half round so each end is a cab; head lamps light at the driving end, tail lamps at the other. | app/CityTrains.cpp
- REQ-159 | A rider on a seated place is drawn sitting facing across the car toward the aisle; the driver sits in the cab's seat facing ahead. | app/CityDrivers.cpp, app/RouteWalks.hpp
- REQ-190 | ArrivesFrom reads the arriving segment's span (both endpoints projected on the street axis), not its midpoint: segments spanning several street edges still register the arrival direction. | sim/src/TransitGrowth.cpp, tests/TransitGrowthTests.cpp
- REQ-191 | The extension walk steps to the nearest node on the axis however far on it stands (street edges run 90-230 m), keeping per-node checks; lines extend on uneven blocks. | sim/src/NetworkPlan.cpp, tests/TransitGrowthTests.cpp
- REQ-192 | New lines leave the lattice: every row and column is an axis; PlaceStops sets a stop at every node stationSpacingMeters or more from the one before. | sim/src/NetworkPlan.cpp, tests/TransitGrowthTests.cpp
- REQ-193 | Crossings are stations of both lines or the step does not cross: unserved ones drop pieces and stop extensions; every crossing is a transfer, and trips change at most once. | sim/include/mechapunk/sim/NetworkPlan.hpp, sim/src/NetworkPlan.cpp, tests/TransitGrowthTests.cpp
- REQ-194 | The functional claim MetroGrowth.APlannedCityGrowsAGridOfLines passes on all 20 seeds (three lines in 15 days; grid invariant). | tests/functional/MetroGrowthClaims.cpp
- REQ-195 | [historical-proof] The planner proposes steps again on a stalled play save: 3 stations and 2 lines grew to 11 stations and 3 lines over 4 nights, 40 to 89 track segments. | sim/src/TransitGrowth.cpp, tests/TransitGrowthTests.cpp
- REQ-210 | Each metro stop's canopy carries a semi-transparent glass panel over its whole width and length (box y 3.55-3.60, a pale blue-grey glass, brighter and denser than the trains' windows, opacity 0.5), keeping riders dry. | app/CityStationRoofs.cpp
- REQ-211 | The panel is see-through from above: riders under the roof still show. | app/CityStationRoofs.cpp
- REQ-212 | The panel is drawn every frame from PlatformFrameOf as a transparent mesh (no static transparent batch), stays upright to the axes, and follows the platform when a line grows a station. | app/CityStationRoofs.cpp
- REQ-342 | A click on a car of a metro train selects that car and a white outline goes round it (user, 2027-01-01). The car is met by a box on its own axes; a robot or a building in front of it wins, and robots inside are meant only once their car is selected. A car keeps its number when the train turns round or leaves its depot backward. | app/TrainPick.hpp, app/PickChoice.hpp, app/CityPicking.cpp, app/CityTrains.cpp, app/TrainModels.cpp, app/SelectionOutline.cpp, tests/TrainPickTests.cpp, tests/PickChoiceTests.cpp, tests/SelectionTests.cpp
- REQ-343 | The inspector's page of a metro car: its line, what the train does, the station it stands at, the next stop and its minute, front or rear car, the driver and the riders of the car by seat and standing place or at the doors, each a link; its first rows are those of REQ-345. The line's page and a rider's page link to it. | app/TrainLists.cpp, app/InspectorTrain.cpp, app/Links.cpp, tests/TrainListsTests.cpp

## Pending user checks

- User to click metro cars in the game, read a car's page and ride along with "Lock camera" (specs/013-metro-train-cars, T015).

- User to check the guideway in the game: decks, rails, crossovers, columns, platform stairs and depot track.
- User to check the detailed trains in the game, inside and out (painted body and tinted glass included).
- User to check the metro in the game: the planner proposes steps again and the metro grows.
- User to check the glass roofs in the game: each stop's canopy carries a panel, riders show through from above, rain runs off the glass, and the panel follows the platform when a line grows a station.
