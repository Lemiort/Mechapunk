# AA. The metro planner grows the metro again

Status: done 2026-12-15; user to check the metro in the game: the play save's
planner proposes steps again - the save that stood still at 3 stations and 2
lines grew to 11 stations and 3 lines over 4 nights, 40 to 89 track segments -
and the functional claim that failed 0 of 20 passes on all 20 seeds. Save
version unchanged: 83.

The planner (NetworkPlan.hpp) proposes nothing in a generated city: the metro
stands still at its opening lines while the city grows around it. Diagnosed
2026-12-15 on the play save (day 1608, seed 1, 603 buildings): four nights on
a copy of the save built no station and no track, with City Hall holding
~127k credits against a station's 2k and ~3800 rides a day; the planner
returns no candidate even with its cost bar at 0. It is geometry, not demand.

## The stall

Streets are a lattice of rows and columns with blocks of 90-230 m (task X,
decision 2), but the planner still assumes even ones in three places, each
enough on its own to freeze the network:

1. **New lines need a lattice axis.** Stations stand on a lattice at
   `stationSpacingMeters` rounded up to whole blocks (`spacing`,
   NetworkPlan.cpp:311) - 286 m at the save's settings - and a new line may
   run only along a lattice row or column (`OnLattice`, NetworkPlan.cpp:359).
   On uneven streets the only lattice coordinate is 0; the x=0 and z=0 axes
   already carry lines and every node on them fails `TooCloseToParallel`
   (240 m), so every piece flushes to nothing. Far pieces also fail
   `TailFits` and drop to 1 stop.
2. **Extensions step exactly one block.** The walk from a line's end looks
   for the node at exactly `block` metres - the shortest street, 143 m at the
   save - on from it (NetworkPlan.cpp:437). The next node on the axis is
   rarely exactly one block on (line 0's end at x=348: the next node is
   196 m on), so the walk stops at once and no line extends.
3. **ArrivesFrom reads the midpoint.** To know which way an extension runs,
   the planner asks which node a line's end station is arrived from: the
   arriving track segment's midpoint must project onto the street edge at the
   station with `0 < along < length` (TransitGrowth.cpp:183-188). Arriving
   segments run several blocks (line 1's at (0,502) runs 502 m past 196-217 m
   street edges), so no edge ever matches, no direction is found, and the
   walk never starts.

The functional claim `MetroGrowth.APlannedCityGrowsAGridOfLines` fails with
all three: 0 of 20 seeds reach 3 lines in 15 days (the grid checks pass only
because nothing grows). Task X read the same stall as "a compact town's
commuters save little by a third line" (X-streets-and-land.md, after
X8b-X8d); the demand is there, the geometry is not.

Evidence: a throwaway tool in `%TEMP%\opencode\metro-diag\` includes
NetworkPlan.cpp and walks the save's lattice, the axis scan, the extension
scan and the planner's decisions (report.txt beside it). The save itself was
never touched.

## Decisions

1. **ArrivesFrom reads the arriving segment's span, not its midpoint.** A
   straight segment arrives from `other` when it stands along the street at
   the station (as today, within `kTrackOffsetMm + 100` across) and its
   along-span reaches the station and runs toward `other`. A segment may span
   several street edges and still arrive; the midpoint was only a proxy that
   fails whenever a segment is longer than the street edge at the station.
2. **The extension walk steps to the next node on the axis**, however far on
   it stands (street edges run 90-230 m), keeping the per-node checks (an
   edge exists and is free, the node is built, no turn, not too close to a
   parallel line). The walk no longer assumes the next node is exactly one
   block on.
3. **New lines leave the lattice.** Every row and column is an axis again;
   `PlaceStops` sets a stop at every node `stationSpacingMeters` or more from
   the one before - as it already does at lattice points and existing
   stations - not only at lattice points. The end rules stay: a line's end
   is a stop when it stands half a spacing on from the last.
4. **A crossing is a station of both lines, or the step does not cross.**
   The ride graph transfers only where two lines share a station node
   (NetworkPlan.cpp `Model::Rides`), and the functional claim holds every
   crossing of a row and a column line within both spans to be a station of
   both. So a step may not bring an unserved crossing into either line's
   station span: a new piece is dropped when it spans a crossing of an
   other-direction line at a node where that line has no station, and an
   extension's new stations stop short of such a crossing. The grid invariant
   ("a grid of lines: ... a trip changes at most once", NetworkPlan.hpp)
   then holds by induction: every line is planned or extended under the same
   rule. Stations mid-line are not opened: `ExtendLine` and `OpenLine`
   (TrackExtension.cpp) add stations at a line's ends only, there is no
   machinery for one mid-line, and building it would be a feature of its
   own - a follow-up task if the user wants denser lines than the gate
   allows. The gate is conservative by design: a line may not cross another
   where the other has no station, however much the commute would save.
5. **No save change.** The planner reads the city and the night's commutes
   (NetworkPlan.hpp: nothing is saved); `ArrivesFrom` and the walk change
   which steps are proposed and built, not the shape of saved bytes. The v83
   fixture loads as before; no fixture is regenerated.

## Steps

Each step: build, ctest, the step's check, then commit and push to master
with the step ticked. Steps run one at a time, in order.

### - [x] AA1. ArrivesFrom reads the arriving segment's span (transit-growth) [REQ-190]
**Depends on:** nothing. **Save change:** no.
**Open:** `sim/src/TransitGrowth.cpp` (`ArrivesFrom`, lines 162-193),
`tests/TransitGrowthTests.cpp`, and the hand-built city of
`tests/TrackExtensionTests.cpp` (`GridCity`, line 28) as the test's model.
**Do:**
1. In `ArrivesFrom`, keep the street-edge loop and the `across` test, and
   replace the midpoint projection (lines 183-188) with the segment's span:
   project both endpoints onto the street axis (in mm, from the station
   toward `other`) and let the segment arrive when the span overlaps
   `(0, length]` - the nearer end reaches the station and the farther end
   stands toward `other`. At a line's end a straight non-tail segment lies
   on one side of the station only, so at most one edge matches, as today's
   loop assumes.
2. Note in the comment above the function what it answers: which node the
   line's track comes from at an end station, so an extension runs straight
   on away from it.
**Tests:** a new test in `tests/TransitGrowthTests.cpp` on a hand-built city
(`GridCity`-style): a line whose arriving segment spans several street
blocks (uneven nodes, so one segment runs past two edges) - `ArrivesFrom`
returns the node on the line's side, where today it returns
`NodeId{UINT32_MAX}`.
**Check:** build, ctest, the quick run
(`build/build/Release/mechapunk-sim.exe --seed 1 --robots 2000 --days 6
--quiet`).

### - [x] AA2. The extension walk steps to the next node on the axis (network-plan) [REQ-191]
**Depends on:** AA1 (a walk needs a direction from `ArrivesFrom`).
**Save change:** no.
**Open:** `sim/src/NetworkPlan.cpp` (the walk, lines 435-448; the `Grid`
struct, line 155), `tests/TransitGrowthTests.cpp`.
**Do:**
1. Replace the lookup of the node at exactly `here + (dx, dz) * block`
   (lines 437-438) with the nearest node on the same row or column strictly
   ahead in the walk's direction (same `z` for an east-west walk, ahead in
   `x`; the mirror for north-south), however far on it stands. Keep the
   per-step checks: a street edge joins the two (the `Grid::Edge` test -
   streets can lack an edge), it is free of track, the node is built, no
   turn stands at it, and no parallel line runs too near.
2. `block` stays what it is (the shortest street, for the lattice spacing
   and `lineSpacing`); only the walk's step changes.
**Tests:** a new test in `tests/TransitGrowthTests.cpp`: a hand-built city
with a row whose blocks are 143 m and 300 m, a line ending at the second
node, and commutes along the row; `PlanNetwork` proposes the extension on
past the 300 m block, where today the walk stops at the missing node exactly
one block on.
**Check:** build, ctest, the quick run; the night's planning time is
unchanged in it.

### - [x] AA3. New lines leave the lattice (network-plan) [REQ-192]
**Depends on:** AA2. **Save change:** no.
**Open:** `sim/src/NetworkPlan.cpp` (the axis gate, lines 353-361;
`PlaceStops`, lines 235-264; `OnLattice`, lines 221-223),
`sim/include/mechapunk/sim/NetworkPlan.hpp` (the contract, lines 9-16),
`tests/TransitGrowthTests.cpp`.
**Do:**
1. Drop the `OnLattice` axis gate (lines 359-361): every row and column of
   nodes is an axis for a new line. The rest of the scan stays: `usable`
   (built, no turn, not too close to a parallel line), pieces flush at what
   breaks them, `TailFits` trims the ends.
2. In `PlaceStops`, set a stop at every node at least `spacing` metres from
   the one before (`Manhattan >= spacing`), not only at lattice points and
   existing stations; an existing station is always a stop, as today, and
   the end rules stay (a line's end is a stop when it stands half a spacing
   on from the last). Extensions share the rule (`first` false keeps the end
   station out of the new stops).
3. Rewrite the comments: `OnLattice`'s (lines 217-220) no longer describes
   where stations stand - remove the function if nothing uses it after this
   step - and `PlaceStops`' (lines 230-234) says stops stand every
   `spacing` metres or so at nodes, and at every station. In
   NetworkPlan.hpp, the contract keeps "crossing the lines of the other
   direction at a station wherever they have one"; AA4 adds what it means
   for which steps are proposed.
4. Watch the quick run's time: with every axis a candidate, the night weighs
   more pieces through `Model::Saved`. Pieces shorter than two stops are
   already dropped before the model runs; if the night still slows, trim
   candidates before the model, not inside it.
**Tests:** a new test in `tests/TransitGrowthTests.cpp`: a hand-built city
with uneven nodes (no lattice coordinate but 0) - `PlanNetwork` proposes a
new line along a non-lattice axis, with stops every `spacing` metres or so
and not only at its ends.
**Check:** build, ctest, the quick run.

### - [x] AA4. A crossing is a station of both lines, or the step does not cross (network-plan) [REQ-193]
**Depends on:** AA3. **Save change:** no.
**Open:** `sim/src/NetworkPlan.cpp` (the piece flush, lines 371-396; the
extension loop, lines 415-459), `sim/include/mechapunk/sim/NetworkPlan.hpp`
(the contract, lines 9-13), `tests/TransitGrowthTests.cpp`.
**Do:**
1. New lines: in the piece flush, before a piece is weighed, find every
   crossing of an other-direction line within the piece's station span: for
   each line running the other way, each of its stations' coordinates along
   this axis where the piece stands across it. A crossing at a node where
   that line has no station drops the piece (its track would cross without
   a transfer there, and the claim holds every crossing within both spans
   to be a station of both). A crossing at an existing station stands:
   `PlaceStops` already sets a stop at every station, so the new line stops
   there too.
2. Extensions: the walk's new stations may not span such a crossing either -
   stop the new stops short of the first crossing of an other-direction
   line at a node where that line has no station (the walk may pass it; no
   station may stand past it). The track itself may cross: `AddCrossings`
   (TrackExtension.cpp) already joins the guideways where they meet.
3. Sharpen the contract in NetworkPlan.hpp (lines 9-13): a new line crosses
   the lines of the other direction only where they have a station, and
   stops there, so every crossing is a transfer and a trip changes at most
   once.
**Tests:** two new tests in `tests/TransitGrowthTests.cpp` on a hand-built
city: a candidate axis crossing an existing line at a node without a
station - `PlanNetwork` proposes nothing across it; the same axis crossing
at an existing station - it proposes the line and stops there.
**Check:** build, ctest, the quick run.

### - [x] AA5. The functional claim grows again (tests, docs) [REQ-194] [REQ-195]
**Depends on:** AA4. **Save change:** no.
**Open:** `tests/functional/MetroGrowthClaims.cpp`, this file,
`docs/IMPLEMENTATION_GUIDE.md` (section 8's table row for this task, set to
done when the last step lands).
**Do:**
1. Run the functional suite: `ctest --test-dir build/build/Release -j 8 -L
   functional`. Both claims must hold on all 20 seeds: a planned city grows
   three lines in 15 days, and its lines form a grid (straight lines, both
   ways, every crossing within both spans a station of both, rides, money,
   saves and loads). Extended lines run `ExtendLine` on uneven streets for
   the first time since X; a validation error there is this task's to fix,
   in AA4's module if it is the planner's, or the step is split.
2. If a seed still falls short, record which claim and where, and put the
   record before the user: the gate of decision 4 is the conservative side
   of a fork - opening stations mid-line (a feature task) would allow denser
   lines, and X-streets-and-land.md left the claim itself open to the user.
   Do not weaken the claim inside this task.
3. Tick the steps here, set the status line to done, and note in it that the
   user checks the metro in the game: the play save's planner now proposes
   steps again, and the functional claim that failed 0 of 20 passes.
**Check:** the functional suite green on 20 seeds; the quick run; commit.