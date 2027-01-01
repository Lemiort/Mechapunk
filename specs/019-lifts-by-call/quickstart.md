# Quickstart: Lifts Come When Called

1. Build and run `ctest --test-dir build/build/Release -R "^Elevators|^Lifts|Navigation"`.
2. In the game open a dormitory with more than three floors in the morning, pick a robot that goes out, press F, then J. It walks to the lift doors, waits for the car and rides with it.
3. Speed: `build/build/Release/mechapunk-sim.exe --seed 1 --robots 30000 --days 2 --quiet`.
