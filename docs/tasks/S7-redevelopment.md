# Task S7: demolition and redevelopment

Part of task S (`docs/tasks/S-kit-in-game.md`). The user (2026-12-07): an
owner demolishes an old building and builds a newer, higher one when it
pays. Demolition and construction cost money; the extra rent of the new
building, while demand holds, must cover demolition, construction and the
rent lost while the plot is empty and the floors go up.

Every step has: **Module**, **Depends on**, **Save change**, **Open** (the
only files to read in full; `rg` for parts of big files), **Do**, **Tests**,
**Check**. Read `docs/IMPLEMENTATION_GUIDE.md` first (build, checks, rules,
how to make room in a module). One step, one commit; tick it in this file.

## Steps

### - [ ] S7a. Demolition is a project (construction, saves)
**Depends on:** S5c. **Save change:** yes.
**Open:** `sim/include/mechapunk/sim/Construction.hpp` (`Project`,
`ProjectReason`), `sim/src/Construction.cpp` (`ReviewConstruction`, the
nightly advance: `rg -n "daysLeft|PaySupplies" sim/src/Construction.cpp`).
**Do:**
1. `Project` gets `ProjectKind kind{Build}` (`Build`, `Demolish`);
   `ProjectReason` gets `Redevelopment`. Saved.
2. A demolition takes ceil(floors / `construction.demolishFloorsPerNight`)
   nights (new setting, default 4, range 1-20) and each night costs
   `construction.demolitionCostNight` (default as `siteSuppliesNight`),
   paid like supplies. Each night the building loses floors; when it has
   none, it is removed, its lot goes back to `city.lots`, and the
   project ends.
3. The view draws a building under demolition as the scaffold with its
   current floors.
**Tests:** a demolition of a 12-floor building takes 3 nights, costs 3
nights' price, and frees the lot; the city stays valid and savable.
**Check:** build, ctest, quick run; replace the fixture.

### - [ ] S7b. Moving out (careers, property)
**Depends on:** S7a. **Save change:** yes, if a notice is saved.
**Open:** `rg -n -i "evict" sim/src/CareersHomes.cpp sim/src/Property.cpp` and
the functions it finds.
**Do:** a building marked for redevelopment takes no new tenants; its
residents get `construction.noticeNights` (default 3) nights in which they
look for a home first (the eviction path that exists); its workspaces and
venues close (workers seek work, units empty). Demolition starts when
nobody lives or works there, or the notice ends (those left move as
evicted robots do).
**Tests:** after the notice nobody lives in the building; nobody was
teleported (their routes are valid).
**Check:** build, ctest, quick run.

### - [ ] S7c. The owner's rule (construction)
**Depends on:** S7b. **Save change:** no (settings only; follow the guide's
"adding a setting" recipe).
**Open:** `sim/src/Construction.cpp` (`ReviewConstruction`), `sim/src/HousingDemand.cpp`.
**Do:** each night, for one habitat at most (the oldest first) whose owner
is an organization, compare:
- now = its rent a night (occupied homes' rents);
- new = the rent a night of the building the plot would take now: floors
  as generation gives for its centrality, rooms from `RoomsOfPlan` with
  `HomeDemand`, each class's rent times the share of that class let;
- cost = demolition nights x `demolitionCostNight` + new floors x
  `siteSuppliesNight` + now x (demolition nights + new floors + notice).
Redevelop when (new - now) x `construction.paybackNights` (default 120,
range 30-720) > cost, homes are short (the HomesShort rule's vacancy test)
and the owner holds at least half the cost. Then notice, demolition, and a
Build project of the new floors (reason `Redevelopment`); a chronicle line.
**Tests:** a hand-made city with a full old 4-floor habitat on a central
plot and short homes redevelops; with homes not short it does not.
**Check:** build, ctest, the 40 day run at 10000 robots: how many
redevelopments, vacancy and rents before and after.
