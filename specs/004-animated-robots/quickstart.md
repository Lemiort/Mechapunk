# Quickstart: validating animated robots

## Prerequisites

- A build in `build/build/Release`.
- To make the assets again: Blender, the model and the exported parts (outside the repository), and the two CC0 animation packs. Building and playing needs none of these.

## Every step (agent)

```powershell
cmake --build build/build/Release
ctest --test-dir build/build/Release -j 8 -LE functional
python scripts/context_budget.py
```

Steps that touch the simulation (REQ-278, REQ-279) add:

```powershell
build/build/Release/mechapunk-sim.exe --seed 1 --robots 2000 --days 6 --quiet
```

and, for REQ-279, the comparison in [contracts/same-city.md](./contracts/same-city.md).

## The trial (agent, REQ-277)

```powershell
build/build/Release/mechapunk-robot-trial.exe --robots 10000 --figure boxes
build/build/Release/mechapunk-robot-trial.exe --robots 10000 --figure parts
```

No window appears. Each prints the time per picture on processor and graphics card for three views (city, district, street), the graphics memory, and writes a picture. Expected: parts take no longer than boxes in any view, and in the pictures no part is on another level than its robot. Run it only when nothing else uses the graphics card.

## Assets (agent, REQ-280)

- `ctest -R RobotAssets` passes.
- A release bundle is at most 270 MB.
- `git log --all --stat -- assets/robots` shows no Mixamo file.

## In the game (user; agents do not drive the window)

1. **Everywhere**: look at a street, a platform, a train, a workplace, a venue, and a home at night. No box figure; feet on the ground, sitters on seats, sleepers in bed.
2. **Up close**: follow a robot at the closest zoom. Sharp, no gaps, no body through the clothes.
3. **Speeds**: follow a walking robot at x1, x10, x1000 and x10000, and pause. Feet do not slide at x1; nothing flickers; a pause holds still.
4. **Zoom**: move slowly from a street to the whole city. No visible jump of level, no torso without head and legs, no flicker of the dots.
5. **Selection**: pick a robot in a busy street. It stands out at once; clicking robots works as before.
6. **Saving**: note three robots' looks, save, load, compare.
7. **Smoothness**: in a city of 10,000 at rush hour, compare the picture rate with the build before, from the same three views.
8. **A broken file**: rename one `.mpart` file and start the game. It runs, logs the file, and shows robots without that garment.
