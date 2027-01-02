# Feature Specification: Lively Robots

**Feature Branch**: `022-lively-robots` (work goes straight to `master`, as the constitution says)

**Created**: 2027-01-02

**Status**: Ready

**Input**: User description: "make robots that are in view not just stay statically when they work or talk. I mean to add details, some animations." The user agreed to this order on 2027-01-02: talking, working, guests, idle variety.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Robots that talk look like it (Priority: P1)

Two robots that talk in the simulation turn to each other. One speaks with gestures while the other listens, nods or shakes its head, and they take turns.

**Independent Test**: open a busy bar or an office at working hours and watch for a minute.

**Acceptance Scenarios**:

1. **Given** two standing robots that talk and are near each other, **When** their floor is open, **Then** they turn to face each other and one of them gestures.
2. **Given** a seated robot that talks, **When** its floor is open, **Then** it gestures in its seat and does not turn with it.
3. **Given** a talk that goes badly, **When** the listener answers, **Then** it shakes its head; in a good one it nods.
4. **Given** a talk that ends, or a robot that leaves, **When** the next picture is drawn, **Then** both go back to what they did.

---

### User Story 2 - Robots at work do their work (Priority: P2)

Robots on shift do what their trade asks at the place they stand or sit: work a machine or a counter, kneel to a repair, pick things up, carry a carton, type at a desk.

**Independent Test**: open a factory, a repair shop, a shop, a warehouse and an office at working hours.

**Acceptance Scenarios**:

1. **Given** a robot at a machine, a counter or a workbench, **When** it works, **Then** its hands are at it, with pauses.
2. **Given** a robot at a desk, **When** it works, **Then** it types.
3. **Given** two robots of one trade side by side, **When** they work, **Then** they do not move in step.

---

### User Story 3 - Guests enjoy themselves (Priority: P3)

Guests eat and drink, dance, play arcade machines and look over shelves.

**Independent Test**: open a bar, a diner, an arcade and a shop in the evening.

**Acceptance Scenarios**:

1. **Given** a guest at a table or a bar, **When** it is there, **Then** it drinks or eats now and then.
2. **Given** guests on a bar's free floor, **When** it is evening, **Then** some dance.
3. **Given** a guest at an arcade machine or a shelf, **When** it is there, **Then** it plays or reaches for goods.

---

### User Story 4 - No crowd stands alike (Priority: P4)

Robots with nothing to do fold their arms, talk on the phone, look around or lean on a rail.

**Independent Test**: look at a platform, the square and a lift hall.

**Acceptance Scenarios**:

1. **Given** ten or more idle robots in view, **When** they stand, **Then** at least three different ways of standing are seen.

### Edge Cases

- The two that talk are far apart in a large room: they do not turn or gesture at each other across it.
- One of them is selected, lies in a bed, walks, or carries a bag.
- The game is paused, or runs so fast that a talk lasts less than a second.
- A movement reaches into a table, a counter or a neighbour.
- A garment without bones for a movement: skirts and coats.

## Requirements *(mandatory)*

- **FR-001**: Only robots that really talk in the simulation MUST be shown talking, and with the one they talk to.
- **FR-002**: A change of movement or direction MUST NOT be seen as a jump at speed 1.
- **FR-003**: What a robot does MUST follow from its activity, its trade and its place, and stay the same when the floor is closed and opened again.
- **FR-004**: Movements MUST come from sources that may be published (the two CC0 libraries, or made here). No Mixamo clip may enter the repository.
- **FR-005**: Hands at work MUST NOT be seen inside the body or far from the thing they work at.
- **FR-006**: A paused city MUST hold still, and at high speed robots stand as today.
- **FR-007**: Nothing here may change the simulation or saves.

## Success Criteria *(mandatory)*

- **SC-001**: In a busy bar at speed 1, every pair that talks within 3 m of each other, seated ones face to face, is seen to do so.
- **SC-002**: Every limit of the speed check that holds today still holds.
- **SC-003**: The same city saves byte for byte the same before and after.
- **SC-004**: The user finds each story good in the game.

## Assumptions

- The simulation pairs robots of one room, however far apart the view has placed them. In the user's city (2027-01-02, 20:20) 22% of the pairs in bars stand within 3 m and 45% within 5 m; in cinemas 3% and 16%. Those further apart than 3 m, and seated ones without the other before them, are not shown to talk: of 103 seated pairs within 5 m only 6 face each other.
- Only robots of open floors, the square and platforms are close enough for this; walkers are not touched.
- Most workers of a full workplace have no furniture of their own and stand on the free floor; Story 4 is for them. Carrying cartons is left out: workers do not walk about in their room.
- Table groups in the simulation, so that neighbours at a table talk to each other, were put off by the user (2027-01-02).
- The libraries have no typing movement: Story 2 makes one from the seated one.
- Sounds, speech bubbles and faces are out of scope.
