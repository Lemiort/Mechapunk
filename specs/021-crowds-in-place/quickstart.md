# Quickstart: Crowds in Their Place

1. Build, then run `ctest --test-dir build/build/Release -R "FloorRooms|PlaceRules|BusinessRooms|LiftQueue|Lift|StepWays|StepAside"`.
2. Same city: `build/build/Release/mechapunk-sim.exe --seed 7 --robots 2000 --days 6 --all --save X.json` before and after the feature gives the same file.
3. Rush hour, with the PC free: `python scripts/speed_check.py`. Its line for 23,000 robots at 06:30 must be at most 33.3 ms in every view.
4. In the game:
   - Open a hospital in working hours: staff stand beside the beds.
   - Open a tall dormitory at about 06:30 on an upper floor: robots wait side by side before the lift.
   - Look at a busy street at the same hour: the picture is smooth, and robots step aside for each other.
