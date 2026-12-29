# Quickstart: validating the civic centre

## Every step (agent)

```powershell
cmake --build build/build/Release
ctest --test-dir build/build/Release -j 8 -LE "functional|gl"
python scripts/context_budget.py
```

Steps that change the start of a game add `-L gl`; steps that change generation or growth add `-L functional`. Simulation steps add:

```powershell
build/build/Release/mechapunk-sim.exe --seed 1 --robots 2000 --days 6 --quiet
```

Expected: on every `economy:` line `money` is `in all` minus `destroyed`.

## Towns before and after (agent; SC-004)

```powershell
1..20 | % { build/build/Release/mechapunk-sim.exe --seed $_ --town --days 120 --quiet }
```

Before (2026-12-28, save version 84): 361 robots on all 20 seeds. Every town grows by the 3 newcomers a night allowed, so also compare `out of work` and the treasury on the `city hall:` line, which are not held by a limit.

## Balance (agent, in the background; SC-005)

```powershell
build/build/Release/mechapunk-sim.exe --seed 1 --robots 10000 --days 40 --quiet
```

Expected: `0 owed` on most `city hall:` lines and at the end, for this city and for the first 20 days of a town. Needed for REQ-305 and REQ-312 only.

## Claims about whole cities (agent; `tests/functional/CentreClaims.cpp`)

On seeds 1 to 20, for towns and full-size cities:

- the square is the middle block, with City Hall north and the station south (SC-001);
- after 1000 days it is empty, both buildings stand, and the strip is free (SC-002);
- every robot that joined came off a train (SC-003);
- the tower is higher than every home (SC-006);
- lines pass the square below ground and no ramp is at a crossing (SC-008).

## Limits (agent, nothing else running; SC-009)

```powershell
python scripts/speed_check.py
python scripts/coverage.py
```

## In the game (user)

1. Start a town: square, City Hall, station, dormitory and workshop (story 1).
2. Zoom out to the edge: find the tower, read the time by day and by night (story 2).
3. Follow a newcomer from the train home. Watch the train leave the way it came (story 3).
4. The square on a dry evening and in rain (story 4).
   Seen by the user on 2026-12-29: robots gather on foot, no jumps. Asked for: light on the statue (floodlights
   added); the square stayed full in light rain (fixed: any rain counts in full). The game has no sound, so
   the music is not heard; the way they gather could be more natural.
5. Select the metro station at the square: the ground opens. Follow a train through a ramp (story 5).
   Shown to the user on 2026-12-29 with the questions about steepness, jumps and seeing inside; they said to go on
   and asked for no change.

In the object viewer: City Hall, the station, the intercity train, the monument.
