# AE. Noir weather: the city rains often

Status: done 2026-12-19; user to check in the game.

The user checked the wet look in the game (task AD) and found drizzle did
not read as rain; the ask: make the city weather rainier, because it's
noir. The weather was dry 8-48 hours and rained 1-8 at 10-100, so rain
came rarely (about a seventh of the time) and weakly: with the heaviness
squared, about two spells in five were drizzle, below the wet look's
reflection gate.

### - [x] AE1. Rainier spells (basics) [REQ-207] [REQ-208] [REQ-209]
**Depends on:** nothing. **Save change:** no - the weather's saved fields
(rain, changesAt, spells) keep their format; old saves carry on under the
new rules.
**Open:** `sim/src/Weather.cpp`, `sim/include/mechapunk/sim/Weather.hpp`,
`tests/WeatherTests.cpp`.
**Do:**
1. Dry spells 4-24 hours (was 8-48) and rain spells 1-10 (was 1-8): rain
   about a quarter of the time instead of a seventh, and at x1 speed the
   first rain comes within 8-48 real minutes. kMinRain 25 (was 10): every
   spell brings real rain or heavier - drizzle, where the wet look stays
   matte, is only reachable through the City panel's Force-rain aid. The
   heaviness square stays, so light rain is still more common than heavy
   (about two thirds to one third).
**Tests:** the WeatherTests bounds follow the new rules; the rest of the
suite is unchanged.
**Check:** build, ctest, and the quick sim run (a sim rule changed); the
user looks in the game.

## Later

- If the city now feels wetter than noir wants, the knobs are the dry
  spell bounds and kMinRain in `sim/src/Weather.cpp`.