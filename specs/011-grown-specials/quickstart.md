# Quickstart: Special Buildings in Growing Towns

1. Build, then `ctest --test-dir build/build/Release -j 8 -LE "functional|gl"`.
2. `mechapunk-sim --seed 1 --robots 2000 --days 6 --quiet`: exit code 0.
3. `mechapunk-sim --seed 1 --town --days 300 --quiet --save town.json`: count the styles of the buildings (SC-001).
4. 20 towns of 120 days (seeds 1 to 20): SC-002 and SC-003.
5. `mechapunk-sim --seed 1 --robots 10000 --days 40 --quiet`.
6. The functional claims (`-L functional`).
7. In the game: grow a town past 2,500 robots and look at the mall, cinema and theater on the east side.
