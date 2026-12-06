# Task E: simulation level of detail

Status: optional; E2 done, E4 open. Steps E1 (profiling) and E3 (caching
trip times) moved to task J (`docs/tasks/J-performance.md`), which measured
on 2026-11-27 (before tasks N, O and E2) that 10000 robots take about 4 s
per simulated day, 97% of it in `Decide`.

## Steps (world module)

- [x] E1. (Done in task J: see its measurements.) Profile first: time `World::Step` parts in the headless runner
  (`--robots 20000 --days 5`). Fix only what shows up.
- [x] E2. Needs update every 30 minutes instead of 10 (2026-12-06), for every
  robot, not only those at home or work. Every effect stays written per ten
  minutes and `kPeriodScale` (3) multiplies it in `Apply`, the clinic wear
  repair and `MendParts`, so day totals are equal; `Decide` scores outings in
  `kScoringPeriod` (10) units; talks keep their ten-minute rhythm
  (`kSocialPeriod`). 40-day check, seed 1, 10000 robots: talks 76264 (was
  76794), friends 8249 (8217), 12070 charging visits (11567), money adds up.
  Also fixed: a fight could push wear past `kMaxWear`. The gang-outings test
  runs seed 5 now (seed 1's fights shifted with the random stream).
- [ ] E3. (Moved to task J, steps J2 to J4.) Cache `TravelMinutes` per building pair (an unsaved cache).
- [ ] E4 (saves). Saves were about 40 MB at 10000 robots (2026-11-19, before
  routes and bodies were saved). First measure: `mechapunk-sim --seed 1
  --robots 10000 --minutes 60 --save X.json`, and the size of each top-level
  key (a throwaway Python script, `python -I`). Then store the biggest
  (likely `world.history`, the `DailyStats` of every day, and
  `world.economy.emissions`) more compactly. Save change without a
  migration (guide rule 3). Check: build, ctest, the size before and after
  in this note.
- [ ] E5 (robot-pages). Needs now jump every 30 minutes (E2): if the robot
  page's needs bars jump, interpolate them between updates in the view.

No details step: level of detail adds nothing new to inspect.
