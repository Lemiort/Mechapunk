# Task U. Sanitizer test build; elevator bookings after a raise

Started 2026-12-11 after a play-test crash: `Simulation failed: std::bad_alloc`
a few seconds into a new town at the top speed (x1000000), not reproducible
after. Static reading found the cause most likely: `ElevatorBookings` sized a
pass's floor masks at its first booking, and `Construction.cpp` raising the
building let later rides read and write past them (heap corruption). Fixed in
dce0773 with a test (`Elevators.APassBookedBeforeARaiseServesTheNewFloors`).
Run this task after S7 and T (the user's order: S first, then T, then this).

### - [ ] U1. A sanitized test build (build, tests)

The toolchain is llvm-mingw, MSVCRT variant: it has **no AddressSanitizer
runtime** (only UCRT llvm-mingw or clang-cl with MSVC has one). What it has,
and what this step uses: libc++ hardened mode (every `vector[i]` checked,
traps on the first out-of-range index) and UBSan.

State on 2026-12-11: `build/sanitize` was configured with the command below
and `sim_tests` built; with the old `Elevators.cpp` the raise test trapped
at `vector.h:414: libc++ Hardening assertion __n < size() failed`, so the
build catches the bug class. **The whole suite has not run sanitized yet**
(stopped when the session ended).

Configure (from the repo root, Git Bash; `LLVM` is the llvm-mingw folder
`CMAKE_CXX_COMPILER` in build/build/Release/CMakeCache.txt points into):

```
cmake -S . -B build/sanitize -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=$PWD/build/build/Release/generators/conan_toolchain.cmake \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=$LLVM/bin/clang++.exe \
  -DCMAKE_C_COMPILER=$LLVM/bin/clang.exe \
  "-DCMAKE_CXX_FLAGS=-m64 -stdlib=libc++ -g -D_LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_DEBUG -fsanitize=undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer" \
  -DCMAKE_EXE_LINKER_FLAGS=-fsanitize=undefined
cmake --build build/sanitize --target sim_tests layout_tests mechapunk-sim
ctest --test-dir build/sanitize -j 8 --output-on-failure
```

To do:
- Run the suite; fix every trap or `runtime error` it finds (each its own
  commit with a test), or record why it is a false alarm.
- Run the crash's case: `build/sanitize/mechapunk-sim.exe --town --days 4000
  --quiet` (a town fast-forwarded for years; the plain build did 60 days
  fine, a 4000-day run was stopped unfinished).
- Make it one command: a CMake preset or `scripts/sanitize.sh`, and a line
  in IMPLEMENTATION_GUIDE.md section 2 (when to run it: sim containers,
  bookings, anything indexed by floor, line or station).

**Check:** the sanitized ctest passes; the 4000-day town finishes.

State 2026-12-12: the sanitized ctest ran (438 tests, about 85 s; build
about 2 min). One trap, in test code: World.RobotsGoOutAgain... read the
null robot of an event about no robot - fixed in c886247. Now all pass.
The 4000-day town reached day 1694 in about 25 min (it slows as the town
grows to 4000 robots), no trap, memory flat near 40 MB from day 1340 on;
then the machine crashed (BSOD, not the game). Still open: the full
4000-day run (expect well over an hour; send the output to a file, --quiet
prints only the daily reports) and the one-command script.

### - [x] U2. A ride booked before a raise gives its place back (elevators) [REQ-160] [REQ-161] [REQ-162]

`ElevatorBookings::Release` finds a step's pass from the building's floors
*now* (cycle, car offset, arrival). After a raise those differ from the ones
it was booked with, so it can miss the pass: the place stays taken and the
pass is never erased (`passes_` holds no expiry). Effects: lift places lost
after raises, and `passes_` growing - a candidate for the steady ~3 MB/s the
game grew at top speed in a town (measured 2026-12-11; flat at x1).

Fix in a general way: keep the booked pass on the step (the cycle number, or
the floors it was booked at) so Release needs no recomputation - that is
saved state (bump the save version, replace the fixture) - or drop passes
older than the current minute each step. Test: book, raise, release,
`PassesHeld() == 0`; a long town run with `PassesHeld` printed stays flat.

**Check:** build, ctest, the quick run (record may move if U2 changes who
gets a lift place - state the new record), the sanitized ctest.

Done 2026-12-12: `Pass{masks, lastArrival}` and `ElevatorBookings::Forget`,
called nightly in `SettleEconomy`; two tests in ElevatorTests.cpp. No saved
state (Rebuild on load). Found while checking: Release runs only when a
booked ride is cancelled (`ReleaseRoute`, or stairs win), so **every pass a
ride completed normally was held for ever** - not only after raises. A
400-day town probe printed the passes before/after the nightly Forget:
76/0 on day 1, 2044/8 on day 400 (it grows with the town). Without Forget
that is a map node and a vector per pass, piling up for years at x1000000:
the most likely cause of the bad_alloc. The quick run's save is
byte-identical with and without Forget (Book reads only passes to come), so
the record does not move. The sanitized ctest is still open (U1).
