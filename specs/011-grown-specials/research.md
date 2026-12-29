# Research: Special Buildings in Growing Towns

## R1. What stands today

`GenerateCity` alone calls `MakeWorkplace` and `MakeVenueBuilding`. `ReviewConstruction` starts only habitats and "Work Yard" sites whose style `StyleOf` picks, and that never picks a special style. Counted 2026-12-29: generated cities of 10,000 robots (seeds 1 to 3) hold 6 to 11 malls, 4 cinemas, 4 theaters, 7 to 10 hospitals, 9 to 13 precincts, 8 to 13 warehouses, 6 to 11 factories, 5 to 12 mini-markets; a town of 400 days with 233 buildings held none.

## R2. Who builds and who runs a venue

- **Decision**: a corporation of industry builds (`EmployerForNewWorkplace`); on the last night each hall or shop goes through `OpenUnit`: a founder, else a firm with money to spare, else it stays empty.
- **Rationale**: since REQ-183 to REQ-189 venues belong to many small firms; decision 4 of 2026-12-12 (the corporation owning most halls builds and owns) would bring the monopoly back, and a town without a cinema firm would never start.
- **Alternatives**: City Hall as the owner (it would pay the staff from taxes).

## R3. Rooms at the end, not floor by floor

- **Decision**: special buildings get all their rooms when the site ends; the site office's room becomes the first of them.
- **Rationale**: their ground floors hold rooms too, which a work yard's do not; the generation code that lays the rooms works on a whole building.

## R4. How many

- **Decision**: malls one per 1,500 robots (generated: one per 900 to 1,700), halls one per 2,500 as generated, plus one while the kind's average price is at `venues.inDemandPercent`.
- Special workplaces: generation draws evenly from 11 kinds besides the mall, 5 of them special, so a new workplace is special while fewer than 5 in 11 are; the scarcest kind, a draw among equals.

## R5. Height

- **Decision**: a special workplace stands at `construction.workplaceFloors` + 1 floors held within its kind's range; cinemas (3 to 4) and theaters (4 to 6) step through their range with their count.
- **Rationale**: no search over plans for a site; a work yard's height is a setting too.

## R6. Measured after the change

20 towns of 120 days: 1226.3 robots on average (894 to 1731; 1,038 before), 3.6% out of work, City Hall never owed anything. Towns of 300 days (seeds 1 to 3) had some 3,300 to 4,600 robots in homes, 2 to 3 malls, 2 cinemas, 1 theater, and 2 or 3 of each special workplace; every hall was open and staffed, cinemas asked 129 to 195% of their usual price. A city of 10,000 robots over 40 days: 72 out of work, City Hall 334,939 credits.

## R7. Findings of the review, mended

A mall without land kept cinemas waiting; a firm could open every unit of a new mall on the money for one; metro depots counted as plain workplaces; an empty hall waited for higher prices than a new one asks. A second review, of the mended code, found that `GrowthStalled` could read a stale room index on a night a home site started, and that a founder's capital could pay for a second unit; both are mended, with the same figures in all 20 towns.

## R8. Towns that stopped growing

At 120 days nothing was amiss, but over 300 days some 9 of 20 towns stood still, one at 1,210 robots, where the version before grew them all (4,094 on average). Their jobless were just under the 5% that raise a workplace and still as many as the open places, so nobody was brought in, no bed filled up and nothing was built. With FR-012 all 20 grow: 3,995 robots on average (3,506 to 4,460), 3.4% out of work (7.3% before), City Hall never in debt.
