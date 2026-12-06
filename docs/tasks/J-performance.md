# Task J: performance

Status: planned on 2026-11-27; J0 done. Reviewed against the code on
2026-12-06 (save version 64): anchors, modules and line numbers below are
from that review. The measurements are from 2026-11-27, before tasks N, O,
R and E2 (needs every 30 minutes) changed the simulation: **before J2, run
the timing command again and write the new baseline under the table.**
It takes over steps E1 (profiling, done below) and E3 (caching trip times)
of `docs/tasks/E-level-of-detail.md`; E2 and E4 stay there.

Every step below has the same parts: **Module** (the one module it changes),
**Depends on**, **Save change**, **Open** (the only files to read in full),
**Do**, **Tests**, and **Check** (what to run before committing). Read the
guide first. Do one step, commit, push, tick it, and stop.

## Measurements behind this task (2026-11-27)

The numbers below are for a 12-thread machine, a release build, seed 1 and
10000 robots.

| Part of `World::Step` | Share of the time |
| --- | --- |
| `Act` (robots deciding what to do) | 97% |
| `UpdateNeeds` + `Socialize` (every 10 minutes then; needs every 30 since E2) | about 2.5% |
| The midnight passes | under 1% |

Almost all of `Act` is `World::Decide` (`sim/src/Behaviour.cpp`). It scores
every venue (about 480) and calls `TravelMinutes` twice per venue. Two
simulated days made 112 000 decisions, 66 million `PlanTrip` calls and 57
million `Metro::Route` calls.

The game runs the world on a worker thread (`SimulationHost`, NEE
`SimulationThread`), but it builds a full snapshot (`SimulationHost::Publish`)
after every simulated minute. That costs about 18% of a busy morning:
throughput falls from 277 to 226 minutes a second.

Timing commands used in every step's note:
- headless: `build/build/Release/mechapunk-sim.exe --seed 1 --robots 10000 --days 2 --quiet`
  (the last line prints the seconds; 8.4 s on 2026-11-27);
- determinism: `mechapunk-sim --seed 7 --robots 2000 --days 6 --all --save X.json`,
  run before and after the change and compared byte for byte, ignoring the
  last two lines of the log (guide section 2).

## Rule for this whole task

Every step except J1 must leave the seed 7 log and save **byte for byte
identical**. If they differ, the step is wrong: undo it and find out why.
Do not accept "a small difference".

## Steps

### - [x] J0. Make room in the world module (world)

- Done 2026-11-29 in commit 15ece63 ("Move Decide out of Behaviour.cpp
  into Outings.cpp"): `World::Decide` and the `Urgency` and `Relief`
  helpers only it uses are in `sim/src/Outings.cpp`, listed in
  `sim/CMakeLists.txt`, and the module `outings` exists in
  `scripts/context_budget.py` and `docs/MODULES.md`. The split was done
  while task N was prepared and the box was simply never ticked; no
  shared helper needed moving to `WorldInternal.hpp`. (A later split
  also moved patrols to `BehaviourPatrols.cpp`, module `officer-patrols`.)
  Sizes now: world 23.8k, outings 18.1k, so J6 has room.

- Module: world (23979 of 25000, too full for J6). Depends on: none. Save
  change: no.
- Open: `sim/src/Behaviour.cpp`, `scripts/context_budget.py`, `sim/CMakeLists.txt`.
- Do: move `World::Decide` and the file-local helpers only it uses (`Relief`
  and the scoring helpers above it; check each with `rg -n "Name" sim/src`)
  into a new `sim/src/Outings.cpp`. Put it in a new module `outings` in
  `scripts/context_budget.py` (`World.hpp`, `WorldInternal.hpp`, `Outings.cpp`).
  Helpers that `Behaviour.cpp` also uses go into `sim/src/WorldInternal.hpp`
  as `inline`. This is the guide's "making room" recipe.
- Tests: none new.
- Check: build, ctest, seed 7 log and save byte-identical.

### - [ ] J1. Publish a snapshot only when a frame is due (ui)

- Module: ui. Depends on: none. Save change: no.
- Open: `app/SimulationHost.hpp`, `app/SimulationHost.cpp`,
  `external/NEE/include/SnapshotBuffer.hpp` (read only: NEE changes only by
  pull request).
- Do:
  1. Add `std::chrono::steady_clock::time_point lastPublish_` to `SimulationHost`.
  2. Add a free function in `SimulationHost.hpp`:
     `bool ShouldPublish(std::chrono::nanoseconds sinceLast, bool paused)`,
     which returns `paused || sinceLast >= 8ms`.
  3. In `SimulationHost::Step`, after `world_.Step()`, call `Publish()` only
     when `ShouldPublish(now - lastPublish_, thread_ == nullptr ||
     thread_->IsPaused())` is true, and then set `lastPublish_ = now`. The
     constructor's first `Publish()` stays.
  4. A single step taken while paused must still publish, so the "paused"
     argument covers it.
  5. A skipped step right before the thread is paused (by the player, or by
     `Save`) would leave the newest minute unpublished: when `SetPaused(true)`
     takes effect, publish once more.
  6. Take the time once per step: `const auto now = std::chrono::steady_clock::now();`.
- Tests: none possible without a window (`SimulationHost` is not in a test
  library). Add a `static_assert` or a comment with the expected values of
  `ShouldPublish` instead.
- Check: build, ctest. No test binary can host `SimulationHost` (it needs
  NEE's `SimulationThread` and the sim library; `layout_tests` has
  neither), so do not write a benchmark test. The user measures it in the
  game (`--new --seed 1 --robots 10000`, top speed, simulated minutes over
  10 s). Before J1 it gave 226 minutes a second.

### - [ ] J2. Skip a metro route that cannot win (walks)

- Module: walks (`Transit.cpp`, `World.hpp`, `WorldInternal.hpp`; 18.5k on
  2026-12-06. The metro module has `Transit.cpp` too but is nearly full).
  Depends on: none. Save change: no. Still exact after task N (re-read
  2026-12-06): `Metro::Route` is const and the minutes underground are never
  negative.
- Open: `sim/src/Transit.cpp` (`PlanTrip`).
- Do: in `PlanTrip`, after `toStation` is known, compute
  `fromStation` (the walk from the alighting station, computed today a few
  lines after the `Route` call: about `Transit.cpp` line 113, the call is
  near line 105) before calling `metro_.Route`. `StartWalk` (`Walks.cpp`)
  also calls `PlanTrip` and uses the metro fields only when `metro` is true,
  so it is unchanged. If `toStation + fromStation >=
  trip.minutes` (the walking trip), return the walking trip without calling
  `Route`. The metro also takes at least the minutes underground, so it
  cannot win. This is exact.
- Tests: none new; the existing suite and the byte-identical check prove it.
- Check: build, ctest, seed 7 byte-identical, headless time (the 2-day
  command above) in the note.

### - [ ] J3. Remember metro routes within a minute (walks)

- Module: walks (it has all three files below). Depends on: J2. Save change: no.
- Open: `sim/src/Transit.cpp`, `sim/include/mechapunk/sim/World.hpp` (only the
  private members near `routes_`; do not read the whole file),
  `sim/src/WorldInternal.hpp`.
- Do:
  1. Add a small struct `RouteMemo` in `WorldInternal.hpp`: `Tick tick` and a
     `std::uint64_t cityVersion` and a
     `std::unordered_map<std::uint64_t, MemoArrival>`. The key packs
     `(board, alight, onPlatform)` into 64 bits. `struct MemoArrival { Tick off;
     std::uint32_t via; }` holds the minute off the last train and the first
     leg's `toStation` (a new name: there is no `Arrival` type to reuse). Looking up by key
     never decides an order, so rule 1 holds.
  2. `PlanTrip` takes an optional `RouteMemo*`. When given, and the memo's
     tick is not `state_.tick` **or its `cityVersion` is not `cityVersion_`**,
     clear it and set both. The metro is rebuilt in the middle of a day
     (`TransitGrowth.cpp`, `MetroAuthority.cpp`), and that raises
     `cityVersion_`. Then look up the
     key, or call `metro_.Route` and store the result.
  3. `World` owns one `RouteMemo routeMemo_` (unsaved, like `routes_`), and
     `TravelMinutes` passes it. J6 gives each worker thread its own memo
     instead, which is why it is a parameter and not hidden inside `PlanTrip`.
- Tests: none new. Check: build, ctest, seed 7 byte-identical, time in the
  note.

### - [ ] J4. Read-only street distances and room places (city-streets)

- Module: city-streets. Depends on: none. Save change: no.
- Open: `sim/include/mechapunk/sim/City.hpp` (`RoutePlanner`, `RoomIndex`), the
  `RoutePlanner` part of `sim/src/City.cpp` (`rg -n "RoutePlanner::" sim/src/City.cpp`,
  read only those functions), and `sim/src/Transit.cpp`.
- Do:
  1. Give `RoutePlanner` a method `void PrecomputeAll()` that fills the tree of
     every origin node. After it, `DistanceMeters` and `Path` only read.
     Today `DistanceMeters` and `Path` are not const and `TreeFrom` inserts
     into an `unordered_map` cache: keep the trees in a
     `std::vector<Tree>` indexed by node, and add const `DistanceMeters` /
     `Path` that read it (assert the tree is there).
     **First** print the node count at 10000 robots: if nodes × nodes × 8
     bytes is over about 200 MB, stop and write the number here; the step
     then precomputes only the trees of building entrances.
  2. Call it wherever `routes_` is (re)built: the `World` constructor's
     initializer list (`World.cpp`, about line 57) and `Streets.cpp` (about
     line 112, streets grow in a seed town).
  3. Make `World::IndexStations` run where `metro_` is built instead of
     lazily inside `PlanTrip` (`Transit.cpp` about line 92), so `PlanTrip`
     writes nothing. `nearestStation_` is cleared in `Streets.cpp` and
     `TransitGrowth.cpp` (`rg -n "IndexStations|nearestStation_" sim/src`):
     index again in each of those places.
  4. `RoomIndex` needs no change: `Find` and `RoomsOfKind` are already const.
- Tests: in `tests/CityStreetTests.cpp`, after `PrecomputeAll` the distances
  equal the lazily computed ones for 50 node pairs.
- Check: build, ctest, seed 7 byte-identical. Write the memory the trees take
  at 10000 robots in the note (nodes × nodes × 8 bytes).

### - [ ] J5a. A thread pool (new module `threads`)

- Module: threads (new). Depends on: none. Save change: no.
- Open: `sim/CMakeLists.txt`, `tests/CMakeLists.txt`, `scripts/context_budget.py`,
  `tools/sim_runner/main.cpp` (the options part only, `rg -n "struct Options" -A 20`).
- Do:
  1. Create `sim/include/mechapunk/sim/ThreadPool.hpp` and `sim/src/ThreadPool.cpp`
     with `class ThreadPool { public: explicit ThreadPool(std::size_t workers);
     void ForEach(std::size_t count, const std::function<void(std::size_t
     index, std::size_t worker)>& work); std::size_t Workers() const; };`.
  2. `ForEach` splits `[0, count)` into one fixed chunk per worker, by index
     only, runs the chunks on `std::jthread` workers that live as long as the
     pool, and returns when all are done. It rethrows the first exception.
  3. `workers == 0` or `1` runs everything inline on the caller.
  4. Add `std::size_t DefaultThreads()`: `max(1, hardware_concurrency() - 2)`.
  5. Add both files to `sim/CMakeLists.txt`, `ThreadPoolTests.cpp` to
     `sim_tests` in `tests/CMakeLists.txt`, a module `threads` to
     `scripts/context_budget.py`, and regenerate the table in
     `docs/MODULES.md` (`python scripts/context_budget.py --markdown`).
- Tests (`tests/ThreadPoolTests.cpp`): every index runs exactly once at 1, 2
  and 8 workers; `worker` is below `Workers()`; an exception thrown in one
  index reaches the caller.
- Check: build, ctest, `ContextBudget`.

### - [ ] J5b. `--threads` in the runner and the game (runner, then startup)

- Depends on: J5a. Save change: no.
- Open: `tools/sim_runner/main.cpp` (`rg -n "struct Options" -A 20`), the
  option parsing in `app/Startup.cpp` (about line 61; not `main.cpp`).
- Do: `mechapunk-sim --threads N` and `mechapunk --threads N` (default
  `DefaultThreads()`) create a `ThreadPool` and keep it for J6, which calls
  `World::SetThreadPool` with it. The thread count is never saved and never
  a setting.
- Check: build, ctest.

### - [ ] J6. Plan the trips of a minute's decisions in parallel (outings)

- Module: outings (from J0). Depends on: J0, J3, J4, J5b. Save change: no.
  `World::Act`, which calls `Decide`, is in `Behaviour.cpp`, or in
  `Arrivals.cpp` once task P's step P0 has moved it.
  Too big for one commit as it stands: do it as **J6a** (the rows made one
  robot after another on the calling thread, byte-identical) and **J6b**
  (the rows filled on the pool, the test below, `SetThreadPool` called by
  the runner and the game). `Transit.cpp` is outside the outings module:
  read only `PlanTrip`.
- Open: `sim/src/Outings.cpp`, `sim/src/World.cpp` (`Step` only),
  `sim/src/Transit.cpp`, `sim/include/mechapunk/sim/ThreadPool.hpp`.
- Do:
  1. `World` gets a `ThreadPool* pool_` (null means one thread) and a setter
     `SetThreadPool`. The runner and the game create the pool with
     `--threads` and set it. It is not saved.
  2. In `World::Step`, just before the "robots act in id order" loop, collect
     the robots that will reach `Decide` this minute. `Act` calls `Decide` in
     exactly three cases:
     - `activity == Resting` and `tick < commuteAt`;
     - `activity == Working` and `tick >= shiftStartsAt + ShiftOf(robot).lengthMinutes`;
     - `activity == Visiting`;

     each with `nextActionAt <= tick`.
  3. For each such robot, on the pool: a row of `std::uint32_t` trip minutes
     from `robot.location` to every venue, in the order `Decide` walks them
     (`VenueKinds()`, then `RoomsOfKind`), and a second row from every venue to
     `robot.apartment`. Also store `location → apartment` (`walkHome`) and the
     location the row was made for. The rows hold what `Decide` uses today:
     `TravelMinutesFor(robot, ...)` (scaled by the robot's legs, can be
     `kCannotTravel`), with the same `strict` flags (`true` going there,
     `false` back and for `walkHome`), not raw `PlanTrip` minutes. Store
     `cityVersion_` too, and ignore the rows if it changed before `Decide`. Each worker uses its own `RouteMemo` (J3).
  4. `Decide` takes the rows when their stored location equals
     `robot.location`, and computes on the spot as today otherwise. Everything
     else (filters, `state_.random`, reservations) stays exactly as it is, in
     id order.
- Tests: `World.SameFutureOnAnyThreadCount` (in a new
  `tests/ParallelTests.cpp`): generate seed 3 with 500 robots and run 3 days
  with no pool, with 2 workers and with 8. The three serialized saves are
  identical.
- Check: build, ctest, seed 7 byte-identical at `--threads 1` and at the
  default; headless time at both in the note.

### - [ ] J7. Record the gain (runner)

- Module: none changed (docs only). Depends on: J6. Save change: no.
- Do: run the timing command (`--seed 1 --robots 10000 --days 2 --quiet`)
  at `--threads 1` and at the default, and the quick run
  (`--seed 1 --robots 2000 --days 6 --quiet`) once. Write the times in this
  file, and update the speed note at the top of task E.

## Not in this task

- Running `Act` itself in parallel: id order, the shared random stream and
  venue reservations make that a rule-1 break.
- Threading `UpdateNeeds`, `Socialize` or the midnight passes (about 3%).
- Fewer need updates (task E, step E2): that changes results on purpose.

## Done when

- [ ] J0-J7 are ticked, and the 2-day timing run is several times faster with
      the default threads than the baseline written before J2.
