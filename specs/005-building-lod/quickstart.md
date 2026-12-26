# Quickstart: validating building levels of detail

## Prerequisites

- A build in `build/build/Release`.
- The reference city: a copy of the user's save with 1,057 buildings and 3,754 robots, kept outside the repository. Always work on a copy.
- For timing: nothing else uses the graphics card.

## Every step (agent)

```powershell
cmake --build build/build/Release
ctest --test-dir build/build/Release -j 8 -LE functional
python scripts/context_budget.py
```

## The trial (agent, REQ-285)

```powershell
build/build/Release/mechapunk-building-trial.exe --save <copy of the save> --out <folder>
```

No window appears. It writes pictures and prints numbers:

| Part | Shows | Expected |
| --- | --- | --- |
| Times | four reference views, noon and night, before and with levels | SC-001, SC-002 |
| Medium | the same with the medium level alone | what it saves, and what trim is (R2) |
| Windows | for a building of each style, the lit panes at each level | no difference (SC-005) |
| Night | the whole city, real and simple, at true size | points of light; brightness within 5% (SC-004) |
| Flight | one picture every few metres across both switches, noon and night, and as a film strip | no jump that catches the eye |
| Districts | time to put one together, for 200, 400 and 800 m | under 2 ms |
| Costs | the same views with one thing left out at a time | what a picture's time goes to |
| Viaduct | the metro alone with spans and with beams | the lines look alike (FR-016) |

**Stop here and show the user the pictures and numbers.** The rest starts only after their go-ahead.

## Tiles (agent, REQ-287)

```powershell
build/build/Release/mechapunk-facade-bake.exe --check
build/build/Release/mechapunk-facade-bake.exe --out assets/textures/facades   # makes them again, 45 s
ctest --test-dir build/build/Release -R FacadeTiles
```

Then change one colour in `app/KitLook.cpp`, run the test, see it fail with the names of the tiles, and undo the change.

## Side-by-side pictures (agent makes them, user approves; SC-003)

All 18 styles, real and simple, at both distances, noon and night. `--samples <seed>` compares buildings generated with that seed for all 18 styles instead of those of the city.

## In the game (user; agents do not drive the window)

1. Fly from a street up to the whole city and back, by day and at night. No building jumps, no glowing walls.
2. Hold the camera about 400 m from a building and move it a little. Nothing switches back and forth.
3. Open a building nearby and one far away, and close them again.
4. Run at high speed until buildings are finished and demolished. They appear and vanish at once, without a stutter.
5. Follow the metro lines in the view of the whole city.
6. Watch the shadows at x1, x1000 and the highest speed.

## Faults (agent)

Rename `textures/facades/facades.json` in the build folder and run the trial: it logs the file, draws the medium level instead and does not stop. Put the file back.
