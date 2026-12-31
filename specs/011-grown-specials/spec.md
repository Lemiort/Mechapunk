# Feature Specification: Special Buildings in Growing Towns

**Feature Branch**: `011-grown-specials` (work goes straight to `master`, as the constitution says)

**Created**: 2026-12-29

**Status**: Implemented

**Input**: User description: "I have seen no theater, cinema or mall in the real game, even in my last city with 10k habitat. Update specs etc so a growing city can get venues too"

## User Scenarios & Testing *(mandatory)*

### User Story 1 - The town gets its malls, cinemas and theaters (Priority: P1)

The player's town grows. As it passes 1,500 robots a mall goes up, and past 2,500 a cinema and a theater, with robots visiting and working in them.

**Why this priority**: It is what the player missed: a town that grew to 10,000 robots had none of them.

**Independent Test**: Run a town whose settings ask for a venue per few robots and see each building rise, open and be visited.

**Acceptance Scenarios**:

1. **Given** a growing town with no mall and at least 1,500 robots, **When** midnight passes, **Then** a site that will be a mall stands, and its page says why.
2. **Given** a town with at least 2,500 robots and no cinema, **When** no other such site is going up, **Then** a cinema site starts, and a theater after it.
3. **Given** a finished cinema, **When** its last floor is done, **Then** its halls open under firms that can pay for them, and those nobody can pay for stay empty until somebody can and guests pay the usual price again.
4. **Given** as many cinemas as the town's size asks for, all packed, **When** midnight passes, **Then** one more is started.

---

### User Story 2 - New workplaces are of every kind (Priority: P2)

When the town needs jobs it raises not only work yards but also mini-markets, precincts, hospitals, warehouses and factories.

**Why this priority**: Without it a grown town's east side is all office blocks.

**Independent Test**: Run a town short of jobs and count the kinds of its new workplaces.

**Acceptance Scenarios**:

1. **Given** a town short of jobs, **When** workplaces are started one after another, **Then** about five in eleven are of the five special kinds, the scarcest kind first.
2. **Given** a finished hospital, **When** its site ends, **Then** all its rooms are wards with hospital hours and wages, and robots are hired.
3. **Given** a special building lower than its neighbors, **When** jobs are short, **Then** it is not torn down for a plain block.

---

### User Story 3 - Halls stay halls (Priority: P2)

Cinemas and theaters stand only in their own buildings, and an empty hall reopens only as what it was.

**Why this priority**: Today an empty shop under a home may open as a "cinema", and an empty hall as a bar.

**Independent Test**: Empty every hall of a city and watch what opens where.

**Acceptance Scenarios**:

1. **Given** a town without a cinema, **When** a shop unit opens, **Then** it is never a cinema or a theater.
2. **Given** an empty hall of a cinema, **When** it reopens, **Then** it is a cinema hall with the seats it had.
3. **Given** an empty unit of a mall, on any floor, **When** it reopens, **Then** it is a shop or another venue, never a workshop or police station.

---

### Edge Cases

- A mall that finds no land does not keep a cinema or a theater waiting.
- No land fits the big lot: the town lays a new ring of streets and tries again; a special workplace that still fits nowhere becomes an ordinary work yard.
- No corporation of industry: nothing is started.
- A town that is already big: it catches up, one mall, cinema or theater at a time.
- A cinema or mall whose site is up when the game is saved goes on after loading.
- The plan of a mini-market may hold no workspace: its ground floor then stands as an empty unit, which may open as a shop.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: The city MUST raise a mall while it has fewer than one per 1,500 robots, and a cinema and a theater each while it has fewer than one per 2,500; both numbers MUST be settings.
- **FR-002**: A kind of hall whose open halls are in demand MUST count as one building short.
- **FR-003**: At most one mall, cinema or theater MUST be going up at a time.
- **FR-004**: The sites MUST cost, take builders and rise like the others, belong to a corporation of industry and say on their page why they were started.
- **FR-005**: Until it is done such a building MUST hold only its site office; then the office MUST close and the rooms of its plan open.
- **FR-006**: The halls and shops of a finished building MUST go to founders or firms with the money, by the rules of every venue; one nobody can pay for MUST stay empty and may open later, a hall when its kind is worth its usual price, a shop when its kind is in demand. A firm's money MUST count once a night, however many units it opens.
- **FR-007**: When jobs are short, the new workplaces MUST be special ones (mini-market, precinct, hospital, warehouse, factory) in the share generation draws them, the scarcest kind first.
- **FR-008**: A finished special workplace MUST have the rooms, hours and wages generation gives its kind.
- **FR-009**: The rule that rebuilds low workplaces MUST leave special buildings standing.
- **FR-010**: Cinema and theater rooms MUST open only in their own buildings; a hall MUST reopen as its building's kind with its seats, a mall's unit only as a venue.
- **FR-012**: A town that takes newcomers, has free dorm beds and has grown by less than a hundredth in a week MUST raise a workplace, one at a time.
- **FR-011**: The same city with the same settings MUST have the same future, and money MUST add up.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: A town grown to 4,000 robots has at least 2 malls, 1 cinema and 1 theater, and each of the five special workplace kinds.
- **SC-002**: Over 20 towns of 120 days the average population is not below today's 1,038, and at most 5% are out of work at day 120.
- **SC-003**: In none of the 20 towns does City Hall owe money at day 120.
- **SC-005**: None of 20 towns stops growing: at day 300 each has at least 3,000 robots.
- **SC-004**: Robots visit and work in the grown malls, cinemas and theaters.

## Assumptions

- The player does not need the saves from before (said on 2026-12-29).
- Generated cities follow the same rules from their first night on; how they are generated stays as it is.
- Hospitals and precincts are workplaces only, as in generated cities: they heal and police nobody.
