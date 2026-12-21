# AF. Glass roofs over the metro stops

Status: done 2026-12-19; user to check in the game.

The user asked for glass roofs over the metro stops and the advertising
stands, with ads from the Ozon671 universe (Brepsi and friends). The roof
comes first: the platform canopies are open steel frames today, "left open
so the riders under it show from above" (metro_canopy.forma). In a city
that rains often (task AE), a stop with a glass roof keeps the riders dry
while the semi-transparent panel still lets them be seen from above.

### - [x] AF1. The glass panel over each canopy (station-roofs) [REQ-210] [REQ-211] [REQ-212]
**Depends on:** nothing. **Save change:** no - the roof is drawn, the
platform's saved state does not change.
**Open:** `app/CityStationRoofs.cpp`, `app/CityView.hpp`,
`app/CityView.cpp`, `app/CityMetro.cpp` (the open-frame comment).
**Do:**
1. One semi-transparent panel per platform, lying over the canopy frame's
   whole width and length (model x 0.17-3.31, z +-12.15, frame top 3.53 m
   over the platform floor): a box from y 3.55 to 3.60, the trains' window
   glass tint at the interior panes' opacity 0.3, so the roof reads as the
   same glass as the trains' windows.
2. Drawn every frame from `PlatformFrameOf`, like the trains and the unit
   signs: the static batches draw opaque only and there is no transparent
   static batch; a panel is `SubmitTransparentMesh` over the cube. No new
   CityView member: view-core and view-metro are near their budgets, and
   deriving the transform per frame is what the trains already do.
3. The panel stays upright to the axes like AddStations' boxes: a platform
   stands on straight track along a street.

**Check:** build, `ctest -LE functional`, the quick sim run, and the game:
each stop's canopy carries a glass panel; riders still show through it from
above; rain runs off the glass; the panel follows the platform when a line
grows a station.