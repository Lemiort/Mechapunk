# Simulation speed

How fast the city runs, how that is measured, and the data kept to make it fast. None of it may change a city's future: the same seed, settings and days give byte for byte the same log and save.

REQ coverage: REQ-270..REQ-276 (open: REQ-272, REQ-273, REQ-274, REQ-275, REQ-276).

What and why: `specs/003-simulation-speed/` holds the specification, the measurements, the design (`research.md`, `data-model.md`) and the task list. Its targets are for the development PC: days 4 to 6 of a 10000 robot city in 8 s (62.8 s before), a week of a town grown to day 1000 in 2 s (3.8 s before).

## Implemented rules

- REQ-270 | `mechapunk-sim --speed` reports on standard error how long the simulated minutes took - ordinary ones, talks, half hours when shifts end, and midnights, each with its mean, worst and share - with the time to make or load the city and the peak memory; standard output stays the same but for the timing line. The guide, section 2 "Measuring speed", names the four cases, and every step of this file records its numbers in the table below. | tools/sim_runner/SpeedReport.hpp, tools/sim_runner/SpeedReport.cpp, tools/sim_runner/main.cpp, tests/SpeedReportTests.cpp
- REQ-271 | `Timetable::Ride` finds the next train by binary search: each stop keeps, per run, the latest arrival of any run up to it, which never falls, so one very late run no longer makes every lookup go through hours of runs. The answers are those of a plain search over every run, to the last bit, on reversing lines and on loops. | sim/src/TimetableQueries.cpp, sim/src/Timetable.cpp, sim/include/mechapunk/sim/Timetable.hpp, tests/TimetableRideTests.cpp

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

Reading a save takes several times the memory of the city it holds, so only the runs that start from a seed show what the city itself needs: 36 MB at 10000 robots, 83 MB at 30000. One game minute takes 4.4 ms at 10000 robots and 41.8 ms at 30000 on the first days: three times the robots, nine times the work.

## Open and paused steps

#### REQ-272 (Open): SP3 - Remembered rides and a cheaper outing

- Status: Open (planned, dispatchable)
- Module(s): ride-memory (new), metro, outings, walks
- Save change: no
- Depends on: REQ-271
- Context: robots that end a shift together ask the metro the same questions thousands of times a minute, each weighing every venue there and back.
- Do: remember ride answers in a table of fixed size that empties itself when the timetable is another; `Decide` passes the rooms it holds and tests opening on arrival before planning the way home; the minutes between floors come from a table made for the world's own settings.
- Tests: `tests/RideMemoryTests.cpp`; `tests/TransitTests.cpp` - a world that ran for days plans as one freshly loaded, and after the metro grows by the new network.
- Check: build, ctest, the quick run, `specs/003-simulation-speed/contracts/same-city.md`; loading and memory (SC-007).
- Open files: `sim/src/Transit.cpp`, `sim/src/Outings.cpp`, `sim/include/mechapunk/sim/Metro.hpp`

#### REQ-273 (Open): SP4 - The metro's night without timetables

- Status: Open (planned, dispatchable)
- Module(s): depot-track, metro-authority, track-laying, transit-growth
- Save change: no
- Depends on: REQ-270
- Context: 40% of a grown town's midnight is `DepotTrackFits`, which builds the whole day's timetable of every line for every candidate corner only to read how many trains one line has.
- Do: `Timetable::TrainsFor` works out one line's profile; `PlanNetwork` marks once which blocks each track segment runs along.
- Tests: `tests/DepotTrackTests.cpp`, `tests/MetroAuthorityTests.cpp`, `tests/TrackMarksTests.cpp` - the same numbers and blocks as before, and no new timetable after a night that changed nothing.
- Check: build, ctest, `ctest -L functional`, the quick run, `specs/003-simulation-speed/contracts/same-city.md` with the town at day 1000 too.
- Open files: `sim/src/DepotTrack.cpp`, `sim/src/TrackPaths.cpp`, `sim/src/NetworkPlan.cpp`

#### REQ-274 (Open): SP5 - Homes and jobs at midnight

- Status: Open (planned, dispatchable)
- Module(s): careers, careers-homes, free-homes (new), openings (new)
- Save change: no
- Depends on: REQ-270
- Context: `ReviewHomes` goes through every apartment for each robot looking for one (96% of midnight at 30000 robots); `ReviewJobs` lists every opening for each robot out of work.
- Do: a list of free homes, dearest first, equal rents in the city's order, searched by binary search and kept up as robots move; one list of openings for all robots of a shift slot, made again when a job fills.
- Tests: `tests/FreeHomesTests.cpp`, `tests/OpeningsTests.cpp` - the same homes and openings as a plain scan.
- Check: build, ctest, the quick run, `specs/003-simulation-speed/contracts/same-city.md` with the town at day 1000 too.
- Open files: `sim/src/CareersHomes.cpp`, `sim/src/Careers.cpp`

#### REQ-275 (Open): SP6 - Frames published on demand

- Status: Open (planned, dispatchable)
- Module(s): ui, simulation-host (new)
- Save change: no
- Depends on: nothing
- Context: `SimulationHost` copies every robot into a frame each game minute, far more often than the screen draws one.
- Do: publish a minute only when the game has asked for a frame since the last one; after a pause, a step or a change of speed show the exact minute; bonds, memories, economy and gangs are refreshed by the ten minutes they belong to.
- Tests: `tests/PublishPolicyTests.cpp`, `tests/SimulationHostTests.cpp`.
- Check: build, ctest; the user looks in the game (`specs/003-simulation-speed/quickstart.md`).
- Open files: `app/SimulationHost.hpp`, `app/SimulationHost.cpp`, `app/GamePanels.cpp`

#### REQ-276 (Open): SP7 - Weighing a venue costs less

- Status: Open (planned, dispatchable)
- Module(s): outings, walks
- Save change: no
- Depends on: REQ-272, REQ-274
- Context: after the steps above nearly all of a 30000 robot day is `Decide` planning trips to over a thousand venues; the target for that size is already met without this step.
- Do: try two distance trees per outing and a row of fixed facts per venue in a throwaway copy; carry it out only if the 30000 robot day gets shorter by at least a quarter, else pause the step with the numbers.
- Tests: `tests/VenueTests.cpp` - a robot choosing later in the same minute sees the place taken, the price and the opening as they are then.
- Check: build, ctest, the quick run, `specs/003-simulation-speed/contracts/same-city.md`.
- Open files: `sim/src/Outings.cpp`, `sim/src/Transit.cpp`
