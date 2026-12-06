# Task E: simulation level of detail

Status: optional. Steps E1 (profiling) and E3 (caching trip times) moved to
task J (`docs/tasks/J-performance.md`), which measured on 2026-11-27 that
10000 robots take about 4 s per simulated day, 97% of it in `Decide`.
E2 and E4 stay here.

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
- [ ] E4. Saves are about 40 MB: store `history` and `emissions` more
  compactly (save change, rule 3).

No details step: level of detail adds nothing new to inspect. If E2 changes
how often needs update, the robot page must still show needs that move
smoothly (interpolate between updates in the view if they jump).
