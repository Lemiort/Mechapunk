# Quickstart: Open Arrivals

1. `cmake --build build/build/Release`, then `ctest --test-dir build/build/Release -j 8 -LE "functional|gl"`: all pass.
2. `mechapunk-sim.exe --seed 1 --town --days 120 --quiet`: the `arrived` figures jump when a dormitory opens and are 0 while it is full. Seeds 1 to 20 meet SC-001 to SC-003.
3. `mechapunk-sim.exe --seed 1 --robots 2000 --days 6 --quiet`: the same as before the change (SC-005).
4. `ctest --test-dir build/build/Release -L functional`: passes; growth changed.
5. In the game, a new town: the day after a dormitory is done, a crowd gets off the trains and walks home.
