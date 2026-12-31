# Feature Specification: Simulation Speed

**Feature Branch**: `003-simulation-speed`

**Created**: 2026-12-24

**Status**: Implemented

**Input**: User description: "Increase simulation speed: faster metro ride lookups, no repeated trip planning, midnight stall, frame publishing during fast-forward, venue scoring data layout; output-preserving (byte-identical saves)"

## Background: what was measured

Measured on 2026-12-23 and 2026-12-24 on the development PC, seed 1, without the game window unless noted. A "city" is created whole at its size; a "town" is what New Game starts by default, grown from one dormitory and 30 robots. "Prototype" is a throwaway copy with only the trip planning changes of User Story 1; its saves were byte for byte identical to today's after 6 days at 10,000 robots, and for a town after days 507 and 1007.

| What | Robots | Today | Prototype |
| --- | --- | --- | --- |
| Days 4 to 6 | 10,000 | 62.8 s (69 game minutes a second) | 7.7 s (558) |
| Days 1 to 3 | 10,000 | 16.5 s (262) | 7.0 s (613) |
| Longest single minute at a shift's end, days 4 to 6 | 10,000 | 1.75 s | 0.28 s |
| Midnight, mean | 10,000 | 0.56 s | 0.65 s (not addressed) |
| Midnight | 30,000 | 5.5 s | 6.2 s (not addressed) |
| Town, the week after day 1000, for each game day | 2,977 | 0.54 s | 0.47 s |
| Town, midnight in that week, mean and worst | 2,977 | 0.34 s and 1.40 s | 0.34 s and 1.40 s (not addressed) |
| Handing the city to the screen, per game minute, in the game | 10,000 | not measured apart | 0.9 ms, beside 1.5 ms of simulation |

- In a created city, about nine tenths of today's time goes to robots choosing an outing: each weighs every venue in the city and plans a trip there and back, asking the metro the same questions again and again.
- A city slows down as it ages. When City Hall adds trains to a crowded line, a few runs can end up very late, and every ride lookup then searches far more of the timetable.
- A grown town is slowed by something else: midnight is 63% of its time, and the largest part of that is the nightly work on the metro and its timetable. For its robots a town has far more buildings and stations than a created city: 824 buildings and 56 stations for 2,977 robots, against 218 and 9 for 10,000.
- Rearranging how robots themselves are stored would save at most about 0.07 ms a game minute at 10,000 robots, so it is not part of this feature.

## Clarifications

### Session 2026-12-24

- Q: Should this feature stay a pure speed-up that leaves every city's future unchanged, with 10 million robots handled as a separate later feature? → A: Yes. 10 million robots is the final target of the simulation, at least at real-time speed (x1: one game minute in at most 60 seconds); this feature is a step towards it, not the whole way.
- Q: Which way of reaching a big city should this feature speed up: growing a town from one dormitory, creating a ready-made city, or both? → A: Growing a town from one dormitory. Faster creation of ready-made cities waits for a later feature.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Fast-forward keeps its speed in a big, grown city (Priority: P1)

A player with a city of 10,000 robots chooses x10000 to watch days go by. Today the city cannot keep up, and gets slower once the metro has grown. With this feature the chosen speed is the speed they get, in the first week and later.

**Why this priority**: It removes about nine tenths of the simulation's cost and is useful alone.

**Independent Test**: Run the same seed for the same days before and after; compare the time taken and check that the saves are identical.

**Acceptance Scenarios**:

1. **Given** a city of 10,000 robots, **When** days 4 to 6 are simulated without the game window, **Then** they take at most an eighth of the time they take today.
2. **Given** a city whose lines have been given extra trains, **When** its speed is compared with the same city's first three days, **Then** it is at most 20% slower.
3. **Given** a minute in which thousands of robots end their shift, **When** it is simulated, **Then** it takes no longer than 0.3 seconds at 10,000 robots.
4. **Given** the same seed, settings and number of days, **When** the city is simulated before and after the change, **Then** the event logs and the saves are byte for byte identical.

---

### User Story 2 - A town grown from one dormitory stays fast (Priority: P1)

A player starts a new game with one dormitory and lets the town grow for years at fast-forward. Today every game day takes longer than the last as buildings, stations and lines are added, and most of that time is spent at midnight. With this feature the town keeps its pace as it grows.

**Why this priority**: This is how New Game starts, and User Story 1 alone hardly helps it.

**Independent Test**: Grow a town from one dormitory to day 1000, time the week that follows before and after, and compare the logs and saves.

**Acceptance Scenarios**:

1. **Given** a town grown to day 1000 (about 3,000 robots), **When** the next week is simulated, **Then** it takes at most 2 seconds (3.8 today).
2. **Given** that week, **When** its midnights are timed, **Then** they take at most 0.15 seconds on average and 0.4 seconds at worst.
3. **Given** a night on which no station, line, train or track changed, **When** midnight is simulated, **Then** no time goes to working out the timetable again.
4. **Given** a night on which the metro grows, **When** the first robot plans a trip afterwards, **Then** it uses the new network.
5. **Given** the same seed, **When** a town is grown from one dormitory before and after the change, **Then** every building, station and robot is the same, and the saves are byte for byte identical.

---

### User Story 3 - Midnight passes without a stall (Priority: P2)

A player watching at fast-forward sees the city freeze at each midnight, for about half a second at 10,000 robots and several seconds at 30,000. With this feature the night's bookkeeping passes unnoticed.

**Why this priority**: After User Story 1 midnight is the largest single cost of a created city, about a quarter of all time, and the most visible hitch.

**Independent Test**: Time the midnight minute over several days at 10,000 and 30,000 robots, before and after, and compare the saves.

**Acceptance Scenarios**:

1. **Given** a city of 10,000 robots, **When** midnight is simulated, **Then** that minute takes at most 0.15 seconds.
2. **Given** a city of 30,000 robots, **When** midnight is simulated, **Then** that minute takes at most 1 second.
3. **Given** a night in which robots are evicted, move up, move in together and buy homes, **When** it is simulated before and after the change, **Then** every robot ends in the same home, and the logs and saves are identical.

---

### User Story 4 - Fast-forward spends its time on the city, not on unseen pictures (Priority: P2)

At fast-forward far more game minutes pass than the screen can show, yet each one is prepared for display. With this feature only what can be shown is prepared, and the player still sees a current, complete city.

**Why this priority**: After User Story 1 this is over a third of the time per game minute in the running game. It does not affect runs without the window.

**Independent Test**: Run the game at x10000 and compare the game minutes that pass per second; then pause and check every panel against the city.

**Acceptance Scenarios**:

1. **Given** fast-forward that passes several game minutes per picture, **When** the city runs, **Then** minutes no picture could show are not prepared for display.
2. **Given** a speed at which every game minute can be shown, **When** the city runs, **Then** every minute is shown as today.
3. **Given** fast-forward, **When** the player pauses, **Then** the view and every panel show the exact minute the city stopped at.
4. **Given** a paused city, **When** the player steps one minute, **Then** that minute is shown.
5. **Given** any speed, **When** the player opens a robot's history, the chronicle or the statistics, **Then** no event or day is missing.

---

### User Story 5 - Cities with many venues stay fast (Priority: P3)

A player grows a city towards 30,000 robots and over a thousand venues. Each robot going out weighs every venue, so the cost climbs with both. With this feature weighing one venue costs less, so big cities stay playable.

**Why this priority**: Its gain is smaller and is only worth measuring once the first four stories have landed.

**Independent Test**: Run 30,000 robots for a day before and after this story alone, and compare the time and the saves.

**Acceptance Scenarios**:

1. **Given** a city of 30,000 robots, **When** its first day is simulated with all stories done, **Then** it takes at most a quarter of today's time.
2. **Given** a venue that fills up, changes its price, opens or closes, **When** the next robot chooses an outing in the same minute, **Then** it weighs the venue as it is now.

---

### User Story 6 - Speed is measured and does not slip back (Priority: P3)

A developer changing the simulation can see what the change does to its speed, and is warned when a known cause of slowness returns.

**Why this priority**: The slowdown in grown cities went unnoticed because nothing measured it.

**Independent Test**: Run the measurement twice on one build and compare; bring back the old ride lookup and check that the automated check fails.

**Acceptance Scenarios**:

1. **Given** a build, **When** the developer runs the documented measurement, **Then** it reports overall speed and the time of ordinary minutes, shift ends and midnights.
2. **Given** a timetable with very late runs, **When** the automated checks run, **Then** they fail if a ride lookup searches more of the timetable because of them.
3. **Given** a slower or busier machine, **When** the automated checks run, **Then** their result is the same.

---

### Edge Cases

- A station opens, a line grows or gains a train, or streets are added: trips planned from the next moment on use the new network, never remembered answers from the old one.
- A room changes kind, a building rises or comes down: no choice uses what was known of the old room.
- Settings that affect walking, elevators or the metro differ between two cities in one run of the game: neither city uses the other's answers.
- A city without a metro, with a single station, or with nobody left: it runs as today.
- Trips planned around midnight and around the start and end of train service give the same answers as today, including rides on yesterday's and tomorrow's trains.
- A save made during fast-forward holds the city's current minute, not the last one shown.
- The player changes speed, pauses or opens the pause menu in the middle of fast-forward: the view catches up with the city at once.
- A robot being followed or inspected at fast-forward is removed from the city: the view and the inspector handle it as today.
- The city still cannot keep up with the chosen speed (x100000 and above, or very large cities): it runs as fast as it can and the game stays responsive, as today.

## Requirements *(mandatory)*

### Functional Requirements

**The same city**

- **FR-001**: The same seed, settings and starting state MUST give the same future as before this feature: identical events in the same order, identical random draws and byte for byte identical saves.
- **FR-002**: The save format, its version and the simulation's settings MUST NOT change. Anything kept to save time MUST be rebuilt from the city and never saved.
- **FR-003**: Each step of this feature MUST meet FR-001 on its own, so that it can be landed and checked separately.

**Planning trips**

- **FR-004**: The work of finding a ride MUST NOT grow with how late the timetable's latest run is.
- **FR-005**: The same ride question asked again MUST be answered without searching the timetable again, for as long as the metro is unchanged.
- **FR-006**: Remembered answers MUST be dropped as soon as anything they depend on changes: the network, trains, streets, rooms or settings.
- **FR-007**: A venue a robot cannot visit MUST be ruled out before more trip planning is spent on it, wherever that leaves FR-001 intact.

**Midnight and big cities**

- **FR-008**: The nightly review of homes MUST NOT examine every home in the city afresh for every robot that looks for one.
- **FR-020**: The nightly work on the metro MUST NOT work out again what no change of that night or the day before has touched, wherever that leaves FR-001 intact.
- **FR-009**: The facts used to weigh a venue (price, places taken, guests, opening, where it is) MUST be current at the moment each robot chooses, including changes made by robots that chose earlier in the same minute.

**Showing the city**

- **FR-010**: When more game minutes pass than pictures are drawn, the game MUST prepare for display only as many as can be shown.
- **FR-011**: When every game minute can be shown, every minute MUST be shown.
- **FR-012**: On pause, single step and a change of speed the view and panels MUST show the city's current minute.
- **FR-013**: Robots' histories, the chronicle and the statistics MUST be complete at every speed.
- **FR-014**: Robots MUST NOT jump in any case where they do not jump today.

**Measuring**

- **FR-015**: There MUST be a documented, repeatable measurement without the game window that reports overall speed and, separately, ordinary minutes, shift ends and midnights, for a created city and for a town grown from one dormitory.
- **FR-016**: Automated checks MUST guard FR-004, FR-005 and FR-006 by the work done and the answers given, not by elapsed time.
- **FR-017**: The measurement's results before and after each step MUST be recorded with that step.
- **FR-018**: The measurement MUST also report the memory used, and its results at 10,000 and 30,000 robots MUST be recorded side by side, so that the distance to the final target of 10 million robots at real-time speed is known.

**Towards the final target**

- **FR-019**: Anything kept to save time MUST NOT take memory that grows much faster than the city: at 30,000 robots at most four times what it takes at 10,000.

### Key Entities

- **Ride answer**: the earliest arrival from one station to another for a given minute; valid only for the network it was found on, never saved.
- **Venue facts**: what a robot weighs about a venue when choosing an outing; derived from the city, never saved.
- **Displayed city**: the picture of the city handed to the screen and panels; always one whole, consistent game minute.
- **Speed report**: the outcome of one measurement: seed, created city or grown town, robots, days, overall speed, the time per kind of minute and the memory used.

## Success Criteria *(mandatory)*

### Measurable Outcomes

Times are on the development PC, against today's numbers in Background.

- **SC-001**: Days 4 to 6 of a 10,000 robot city take at most 8 seconds without the game window (62.8 today).
- **SC-002**: In the game at x10000, a 10,000 robot city passes a game day in at most 10 seconds, averaged over a week (8.6 is the ideal).
- **SC-003**: At 10,000 robots, days 4 to 6 run at most 20% slower than days 1 to 3 (74% slower today).
- **SC-004**: At 10,000 robots no single game minute takes longer than 0.3 seconds (1.75 today), and midnight at most 0.15 seconds.
- **SC-005**: At 30,000 robots midnight takes at most 1 second (5.5 today), and the first day at most a quarter of today's time.
- **SC-006**: 100% of the compared logs and saves are byte for byte identical before and after each step, on at least three seeds and including one city old enough to have gained trains and one town grown from one dormitory to at least day 500.
- **SC-007**: Loading a city takes at most 10% longer than today, and a 30,000 robot city uses at most 50 MB more memory.
- **SC-008**: In a town grown to day 1000 (about 3,000 robots), a week takes at most 2 seconds without the game window (3.8 today), with midnights of at most 0.15 seconds on average (0.34 today) and 0.4 at worst (1.40 today).

## Assumptions

- The final target, 10 million robots at real-time speed, belongs to later features. Today's time per game minute grows about eightfold when robots triple, chiefly because every robot weighs every venue; if it grew only in step with the robots, 10 million would take about 1.4 seconds of the 60 available at x1. Memory (about 28 GB) and save size (about 56 GB) would then be the tighter limits. These are estimates from 10,000 and 30,000 robots.
- A town takes in at most 3 newcomers a night, so it reaches 100,000 robots only after about 33,300 game days however fast it is simulated. Changing that pace changes the city's future and is out of scope.
- 10,000 robots is the reference size of this feature and 30,000 the large one. Smaller cities already keep up with x10000 and must only not get slower.
- x100000 and x1000000 stay "as fast as it can"; this feature sets no target for them.
- The targets were checked against a prototype during planning on 2026-12-24 (plan.md, "Targets confirmed"). One was corrected: a town's average midnight, from 0.1 to 0.15 seconds. The loading limit (SC-007) was not measured and is checked during the work.
- Handing work to several processor cores is out of scope: robots act in a fixed order and draw from one random sequence, so it would change every city's future.
- Rearranging how robots are stored is out of scope, for the reason given in Background.
- Fewer venues weighed per robot, or a different way of choosing, is out of scope: it would change the city's future. The final target needs it, so it is the first candidate for the next feature.
- The very late runs themselves (about 590 minutes, on lines given a fifth train) look like a separate fault. Correcting them would change the city's future, so they are reported as a bug of their own; this feature only makes speed independent of them.
- Creating a ready-made city is out of scope, as decided in Clarifications: it takes 16.5 seconds at 30,000 robots today and more than 8 minutes at 100,000. It has to be solved before cities of that size can be tested. Drawing the picture is out of scope too.
- The engine is unchanged.
