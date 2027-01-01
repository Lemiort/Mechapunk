# Simulation speed

How fast the city runs, how that is measured, and the data kept to make it fast. None of it may change a city's future: the same seed, settings and days give byte for byte the same log and save. REQ-337 was the one exception, once: it draws the whims of an outing another way, so cities made since go on differently from the same seed.

REQ coverage: REQ-270..REQ-276, REQ-337 (open: none).

What and why: `specs/003-simulation-speed/` holds the specification, the measurements, the design (`research.md`, `data-model.md`) and the task list. Its targets are for the development PC: days 4 to 6 of a 10000 robot city in 8 s (62.8 s before), a week of a town grown to day 1000 in 2 s (3.8 s before).

## Implemented rules

- REQ-270 | `mechapunk-sim --speed` reports on standard error how long the simulated minutes took - ordinary ones, talks, half hours when shifts end, and midnights, each with its mean, worst and share - with the time to make or load the city and the peak memory; standard output stays the same but for the timing line. The guide, section 2 "Measuring speed", names the four cases, and every step of this file records its numbers in the table below. | tools/sim_runner/SpeedReport.hpp, tools/sim_runner/SpeedReport.cpp, tools/sim_runner/main.cpp, tests/SpeedReportTests.cpp
- REQ-271 | `Timetable::Ride` finds the next train by binary search: each stop keeps, per run, the latest arrival of any run up to it, which never falls, so one very late run no longer makes every lookup go through hours of runs. The answers are those of a plain search over every run, to the last bit, on reversing lines and on loops. | sim/src/TimetableQueries.cpp, sim/src/Timetable.cpp, sim/include/mechapunk/sim/Timetable.hpp, tests/TimetableRideTests.cpp
- REQ-272 | Robots that end a shift together ask the metro the same questions thousands of times a minute, so trip planning remembers its answers (`RideMemory`: 65536 places however large the city, emptied when the timetable is another; a booked route still asks the metro itself). `Decide` passes on the rooms it holds and tests whether a venue is open before it plans the way home, and the minutes between floors come from a table made for the world's own settings. Neither is saved, and a world plans as one freshly loaded does. | sim/src/RideMemory.cpp, sim/include/mechapunk/sim/RideMemory.hpp, sim/src/Transit.cpp, sim/src/Outings.cpp, tests/RideMemoryTests.cpp, tests/TransitTests.cpp
- REQ-273 | Planning the metro's night asks for no timetable: how many trains a line has comes from that line's profile alone (`Timetable::TrainsFor`), where every corner a depot might stand at used to build everybody's whole day, and which street blocks each piece of track runs along is worked out once per planning call (`TrackMarks`), never kept. A night that changes no station, line or track leaves the metro its timetable. Answers cannot tell the old way from the new in the depot's case, so only the measurement below guards it. | sim/src/Timetable.cpp, sim/src/DepotTrack.cpp, sim/src/TrackPaths.cpp, sim/src/NetworkPlan.cpp, sim/include/mechapunk/sim/TrackLaying.hpp, tests/TrackMarksTests.cpp, tests/DepotTrackTests.cpp, tests/MetroAuthorityTests.cpp
- REQ-274 | The night's reviews share what every robot used to work out for itself. Homes: `FreeHomes` lists the free ones dearest first, with the city's order among equals, so the dearest a robot can pay for is a binary search away and a move only takes one home off and puts one back; homes in buildings going up are never listed. Jobs: robots that would work the same shifts read one list of open jobs (`Openings`), made again when a job fills. Every random draw and every choice stays as it was. | sim/src/FreeHomes.cpp, sim/src/FreeHomes.hpp, sim/src/CareersHomes.cpp, sim/src/Openings.cpp, sim/src/Openings.hpp, sim/src/Careers.cpp, sim/src/LifeCycle.cpp, tests/FreeHomesTests.cpp, tests/OpeningsTests.cpp, tests/CareersHomesTests.cpp
- REQ-275 | The simulation host makes a `WorldFrame` only of a minute the game asked for by reading the last one (`PublishPolicy`), so fast-forward no longer copies every robot for minutes nobody sees; at speeds pictures can follow every minute is still shown. After a pause or a change of speed the worker is held until the current minute has been published, without the game waiting; the frames of a paused city are always complete, and a reader that was away (a minimised window) is caught up. Bonds, memories, economy and gangs are copied for the ten minutes they belong to, `IsPaused` tells the player's choice only, and the drawn time stays within a minute of the frame. The world has a lock of its own, for a step queued while paused runs under the report "paused". The user's look in the game (quickstart.md, "In the game") is still to come. | app/PublishPolicy.hpp, app/SimulationHost.hpp, app/SimulationHost.cpp, app/GameWindow.cpp, tests/PublishPolicyTests.cpp, tests/SimulationHostTests.cpp
- REQ-276 | Choosing where to go costs less per venue: an outing measures the streets once from where the robot stands and once from its home (`RoutePlanner::DistancesFrom`; streets run both ways), and what trips need to know about each venue - corner, floors, nearest station and the minutes to it - is kept per kind (`World::VenueEnds`), dropped whenever rooms (`IndexRooms`), stations, streets or the navigation settings change. Price, opening hours and places taken are read where they live. The estimates are the old ones to the last bit: one `PlanTrip` answers every question. A trial had to shorten the 30000 robot day by a quarter for this to go in; it halved it. | sim/src/Outings.cpp, sim/src/Transit.cpp, sim/src/CityRouting.cpp, sim/include/mechapunk/sim/Trip.hpp, sim/include/mechapunk/sim/World.hpp, tests/VenueTests.cpp
- REQ-337 | A robot going out passes over every venue that cannot win. `World::ChooseOuting` works out once per kind the most such a venue could score next door and for nothing; less the shortest the way could take (`World::LeastMinutes`: on foot, or by a metro that needs no time) and its price, a venue that cannot beat the best so far is not weighed: no train is asked for, no table read. This never changes where a robot goes, which the test asks both ways. For that a robot's whim for a venue no longer takes a draw of its own but is mixed from one draw an outing and the venue's id. | sim/src/Outings.cpp, sim/src/Transit.cpp, sim/src/Social.cpp, sim/include/mechapunk/sim/World.hpp, tests/OutingTests.cpp

## Speed measured

Best of three runs on the development PC (Ryzen 5 7600), seed 1, by `mechapunk-sim --speed`; the guide, section 2 "Measuring speed", says how. Times are seconds; "midnight" is the mean, then the worst. The PC's own speed varies by up to a third between sessions, so a step is judged against the build before it, measured in the same session: the time in brackets. Steps from REQ-271 on are the best of two or three runs.

| Build | Case | Time | Minutes/s | Worst minute | Midnight | Peak memory |
| --- | --- | ---: | ---: | ---: | --- | ---: |
| before (2026-12-24) | city of 10000, days 1 to 3 | 19.15 | 226 | 0.75 | 0.68 / 0.75 | 36 MB |
| before (2026-12-24) | city of 10000, days 4 to 6 | 73.34 | 59 | 2.09 | 0.70 / 0.72 | 299 MB, from a save |
| before (2026-12-24) | city of 30000, day 1 | 60.20 | 24 | 6.38 | 6.38 | 83 MB |
| before (2026-12-24) | town, the week after day 1000 | 3.87 | 2608 | 1.42 | 0.36 / 1.42 | 171 MB, from a save |
| REQ-271 | city of 10000, days 1 to 3 | 21.01 (21.38 before) | 206 | 0.91 | 0.87 / 0.91 | 37 MB |
| REQ-271 | city of 10000, days 4 to 6 | 21.01 (71.03 before) | 206 | 0.82 | 0.74 / 0.82 | 299 MB, from a save |
| REQ-271 | city of 30000, day 1 | 55.07 (60.46 before) | 26 | 6.27 | 6.27 | 83 MB |
| REQ-271 | town, the week after day 1000 | 4.30 (4.61 before) | 2346 | 1.51 | 0.38 / 1.51 | 171 MB, from a save |
| REQ-272 | city of 10000, days 1 to 3 | 6.33 (16.09 before) | 683 | 0.66 | 0.64 / 0.66 | 39 MB |
| REQ-272 | city of 10000, days 4 to 6 | 6.37 (17.02 before) | 678 | 0.59 | 0.56 / 0.59 | 299 MB, from a save |
| REQ-272 | city of 30000, day 1 | 18.44 (54.41 before) | 78 | 6.28 | 6.28 | 85 MB |
| REQ-272 | town, the week after day 1000 | 3.03 (3.31 before) | 3328 | 1.31 | 0.31 / 1.31 | 171 MB, from a save |
| REQ-273 | town, the week after day 1000 | 1.82 (2.96 before) | 5527 | 0.37 | 0.14 / 0.37 | 171 MB, from a save |
| REQ-273 | city of 10000, days 1 to 3 | 6.12 (6.29 before) | 706 | 0.65 | 0.63 / 0.65 | 38 MB |
| REQ-274 | city of 10000, days 1 to 3 | 4.29 (6.08 before) | 1006 | 0.09 | 0.04 / 0.04 | 39 MB |
| REQ-274 | city of 10000, days 4 to 6 | 4.52 (6.03 before) | 955 | 0.09 | 0.04 / 0.04 | 299 MB, from a save |
| REQ-274 | city of 30000, day 1 | 10.96 (16.38 before) | 131 | 0.74 | 0.22 | 85 MB |
| REQ-274 | town, the week after day 1000 | 1.58 (1.82 before) | 6360 | 0.33 | 0.11 / 0.33 | 171 MB, from a save |
| REQ-276 | city of 10000, days 1 to 3 | 2.51 (4.54 before) | 1722 | 0.05 | 0.04 / 0.04 | 40 MB |
| REQ-276 | city of 10000, days 4 to 6 | 2.55 (4.73 before) | 1696 | 0.06 | 0.04 / 0.04 | 299 MB, from a save |
| REQ-276 | city of 30000, day 1 | 6.30 (12.27 before) | 229 | 0.47 | 0.22 | 86 MB |
| REQ-276 | town, the week after day 1000 | 1.54 (1.58 before) | 6548 | 0.33 | 0.11 / 0.33 | 171 MB, from a save |
| REQ-337 | city of 30000, day 1 | 3.27 (10.33 before) | 440 | 0.26 | 0.26 | 138 MB |

The host of the game, without its window: `SimulationHost` on the save of a city of 10000 at day 3, read 60 times a second; the second row before and after is the best of two runs.

| Build | Speed | Real time a game day | Minutes/s |
| --- | --- | ---: | ---: |
| REQ-275 | x10000 (8.64 s a day at best) | 8.69 s (8.65 s before) | 166 |
| REQ-275 | x1000000, as fast as it goes | 2.08 s (3.27 s before) | 693 |

Reading a save takes several times the memory of the city it holds, so only the runs that start from a seed show what the city itself needs: 36 MB at 10000 robots, 83 MB at 30000. One game minute takes 4.4 ms at 10000 robots and 41.8 ms at 30000 on the first days: three times the robots, nine times the work. With REQ-272 a save of 30000 robots still loads in 1.8 s with a peak of 740 MB, as before.

After all steps, the first day of a new city, side by side (REQ-270, seed 1, the better of two runs; one run of 30000 before):

| | 10000 robots | 30000 robots | Growth |
| --- | ---: | ---: | ---: |
| One game minute before | 3.68 ms | 39.1 ms | 10.6 times |
| One game minute now | 0.52 ms | 4.53 ms | 8.7 times |
| Midnight before | 0.72 s | 6.11 s | 8.5 times |
| Midnight now | 0.04 s | 0.22 s | 5.7 times |
| Peak memory before | 32 MB | 82 MB | 2.6 times |
| Peak memory now | 34 MB | 85 MB | 2.5 times |
| Making the city (untouched) | 1.6 s | 15.8 s | 9.8 times |

What is kept to save time takes 2 MB and 3 MB of that. The measurement repeats within 5% on a quiet PC (the REQ-276 rows were run twice: 1%, 1%, 5% and 4% apart); loading varies more, with single runs far above the rest. The tests give the same result with twelve cities running beside them.

The final target is 10 million robots at x1, which leaves 60 s for a game minute. The work still grows with nearly the square of the robots, for each weighs every venue in the city: carried on from these two sizes, a minute would take about 7 minutes, some seven times too long. If the work grew with the robots alone, it would take 1.5 s. REQ-337 has since made the weighing much cheaper, but each robot still looks at every venue once. So the next step towards the target is that robots weigh only venues near them, which changes how cities play out and needs a specification of its own; making a city that large is the other obstacle. These are extrapolations over a factor of 300, not measurements.

## Pending user checks

- User to check fast-forward in the game (REQ-275): `specs/003-simulation-speed/quickstart.md`, "In the game", steps 1 to 7.
