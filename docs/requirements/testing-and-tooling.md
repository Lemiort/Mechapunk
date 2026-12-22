# Testing and tooling

Staged test worlds, population and functional test methodology, and the sanitized test build.

REQ coverage: REQ-173..REQ-182, REQ-242 (open).

## Implemented rules

- REQ-173 | A tower of homes always gets homes: if the core fits nowhere in shared tiles it is placed above the podium; it never falls back to offices. | sim/src/architect/LabInteriorWork.cpp
- REQ-174 | HomesOfFloor's frame cap is gone (rooms draw in their own plan unit, FloorRooms UnitRectOf). | sim/src/architect/PlanRooms.cpp, tests/HousingTests.cpp
- REQ-175 | A tower whose two-lift core fits nowhere takes a one-lift core. | sim/src/architect/LabInteriorWork.cpp
- REQ-176 | Malls open every shop and kiosk unit as a store (PlaceMallStores); a mall's jobs are its venues' staff, not guest capacity. | sim/src/CityBuildings.cpp
- REQ-177 | Staged tests build a tiny 3x3 world by hand (tests/Staged.hpp) and run rules at 100% settings on seeds 1-10, seed-independent. | tests/Staged.hpp
- REQ-178 | Staged crime scenes: rival members in one room fight, friendly ones do not, and an officer on patrol arrests a robber. | tests/StagedCrimeTests.cpp
- REQ-179 | Population tests run several seeds and check totals, so one unlucky town cannot fail them and one lucky town cannot hide a broken rule. | tests/GangOfficerTests.cpp
- REQ-180 | PlanTrip rounds the walk up once with the doors' seconds in (nav.indoorSeconds): a commute whose walk ended late in a minute no longer arrives a minute late. | sim/src/Transit.cpp
- REQ-181 | The room index is rebuilt within a demolition pass, and validation refuses an indoor step naming another building. | sim/src/Construction.cpp, sim/src/ValidationRoutes.cpp
- REQ-182 | The functional suite (tests/functional, ctest -L functional) holds generation and growth claims on seeds 1-20, each needing 20 of 20. | tests/functional/Functional.hpp

## Open and paused steps

#### REQ-242 (Open): U1 - A sanitized test build (build, tests)

- Status: Open (planned, dispatchable)
- Module(s): build, tests - process, not sim code
- Save change: no
- Depends on: nothing
- Toolchain facts: the toolchain is llvm-mingw, MSVCRT variant: it has no AddressSanitizer runtime (only UCRT llvm-mingw or clang-cl with MSVC has one). What it has, and what this step uses: libc++ hardened mode (every `vector[i]` checked, traps on the first out-of-range index) and UBSan.
- Configure, build and ctest (from the repo root, Git Bash; `LLVM` is the llvm-mingw folder `CMAKE_CXX_COMPILER` in build/build/Release/CMakeCache.txt points into):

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

- To do: (1) Run the suite; fix every trap or `runtime error` it finds (each its own commit with a test), or record why it is a false alarm. (2) Run the crash's case: `build/sanitize/mechapunk-sim.exe --town --days 4000 --quiet` (a town fast-forwarded for years; the plain build did 60 days fine, a 4000-day run was stopped unfinished) - expect well over an hour, so send the output to a file (--quiet prints only the daily reports). (3) Make it one command: a `scripts/sanitize.ps1` in the pattern of `scripts/release.ps1` (there is no `CMakePresets.json` and no `scripts/sanitize.sh` today), and a line in IMPLEMENTATION_GUIDE.md section 2 (when to run it: sim containers, bookings, anything indexed by floor, line or station).
- Check: the sanitized ctest passes; the 4000-day town finishes.
- State: `build/sanitize` is configured with the commands above and `sim_tests` builds; with the old `Elevators.cpp` the raise test trapped at `vector.h:414: libc++ Hardening assertion __n < size() failed`, so the build catches the bug class. The sanitized ctest has run once (438 tests, about 85 s; build about 2 min) and all passed after one test-code trap was fixed; the 4000-day town reached day 1694 in about 25 min with no trap and memory flat near 40 MB, then the machine crashed (BSOD, not the game). Still open: the full 4000-day run to a file and the one-command script.
- Open files: a new `scripts/sanitize.ps1` (the pattern is `scripts/release.ps1`), `docs/IMPLEMENTATION_GUIDE.md` section 2 (the when-to-run line); the suite itself: `sim_tests`, `layout_tests`, `mechapunk-sim`.
- Audit note (2026-12-22): scope unchanged and re-verified - no sanitize script or CMake preset exists yet; the toolchain facts above stand.

## Balance observations

- Functional gap that stands: the "every class of home" claim passes only 13 of 20 seeds - no penthouse on seeds 6, 7, 9, 13, 14, 18, 19.
