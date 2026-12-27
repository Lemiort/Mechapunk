# Quickstart: validating the object viewer

## Every step (agent)

```powershell
cmake --build build/build/Release
ctest --test-dir build/build/Release -j 8 -LE functional
python scripts/context_budget.py
```

## Every object, without a window (agent, from W3 on)

```powershell
build/build/Release/mechapunk-buildings.exe --pictures <folder>
```

Expected: exit code 0, one picture for each object listed so far, none empty (SC-002). See [the contract](./contracts/viewer-program.md).

## The game's picture is unchanged (agent, W2 and W4; SC-008)

Make pictures of a copy of a saved city with parks, sites, stations and depots before the step and after it:

```powershell
build/build/Release/mechapunk-building-trial.exe --save <copy of the save> --out <folder>
```

With `--draws <file>` it also writes what the view draws for sites, parks, platforms and depots.

Expected: the same pictures and the same file.

## In the viewer (user; agents do not drive the window)

1. Type "hospital", pick the bed, turn it, come close, make it night (story 1).
2. Building: 5 floors of a site, then open a floor of a finished one. The camera stays (story 2).
3. Train: open the doors, roll. Depot: at the edge, then on a roof (story 2).
4. Robot: start from an outfit, change the face, one hand and the legs, take off a garment, set a hand to "none", let it walk. The panel says why the game has no such robot (story 3).
5. Open the arms as an object and go back. The robot is as it was (story 4).
6. Press L on a building at night: the same windows stay lit. Do the same with a robot (story 5).
7. Find "unused" and "no model yet" in the list, then hide the unused ones (story 6).
8. Compare one object of each group with the game (SC-003).

## Times (agent measures, SC-001)

Start to first picture at most 15 s, picking at most 2 s, first robot at most 5 s. The program logs these.

## The download (agent, then user; SC-010)

1. Build the bundle, copy its folder outside the repository, and run `--pictures` there from another current folder, with no development tools on the PATH. Expected: exit code 0.
2. Compare the size of the compressed download with the one before: at most 10 MB more.
3. The user starts it once on a PC without the development tools.
