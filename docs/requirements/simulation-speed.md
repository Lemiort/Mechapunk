# Simulation speed

How fast the city runs, how that is measured, and the data kept to make it fast. None of it may change a city's future: the same seed, settings and days give byte for byte the same log and save.

REQ coverage: REQ-270..REQ-276 (open).

What and why: `specs/003-simulation-speed/` holds the specification, the measurements, the design (`research.md`, `data-model.md`) and the task list. Its targets are for the development PC: days 4 to 6 of a 10000 robot city in 8 s (62.8 s before), a week of a town grown to day 1000 in 2 s (3.8 s before).

## Implemented rules

None yet.

## Open and paused steps

#### REQ-270 (Open): SP1 - The speed report of the headless runner

- Status: Open (planned, dispatchable)
- Module(s): runner, speed-report (new)
- Save change: no
- Depends on: nothing
- Context: the runner prints one time for the whole run, so a slow midnight or shift end does not show, and nothing noticed that grown cities had become slower.
- Do: `--speed` times every `World::Step` and reports overall speed, ordinary minutes, talks, half hours, midnights, loading and peak memory on standard error (`specs/003-simulation-speed/contracts/speed-report.md`); the baselines of a created city and a grown town are recorded here; the guide documents the measurement.
- Tests: `tests/SpeedReportTests.cpp` - which line a minute counts in, and lines without minutes left out.
- Check: build, ctest; standard output is the same with and without `--speed` but for the timing line.
- Open files: `tools/sim_runner/main.cpp`

#### REQ-271 (Open): SP2 - The next train by binary search

- Status: Open (planned, dispatchable)
- Module(s): timetable, timetable-queries (new)
- Save change: no
- Depends on: REQ-270
- Context: `Timetable::Ride` starts looking as far back as the latest run of the day was ever late; with a fifth train two runs of a line are about 590 minutes late and a lookup examines 185 runs instead of 2.
- Do: keep the running maximum of the arrivals per stop in run order and find the first run that can still be boarded by binary search.
- Tests: `tests/TimetableRideTests.cpp` - every answer equals a plain search over all runs, and the runs examined do not grow with the latest run.
- Check: build, ctest, the quick run, `specs/003-simulation-speed/contracts/same-city.md`.
- Open files: `sim/src/TimetableQueries.cpp`, `sim/src/Timetable.cpp`, `sim/include/mechapunk/sim/Timetable.hpp`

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
