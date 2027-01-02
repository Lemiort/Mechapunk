# Feature Specification: Crowds in Their Place

**Feature Branch**: `021-crowds-in-place` (work goes straight to `master`, as the constitution says)

**Created**: 2027-01-02

**Status**: Ready

**Input**: User description: "being sick in hospital counts as a job?", "robots intersect while waiting for elevator", "sometimes fps goes down" (12 fps at 06:28 in a city of 23,000 robots, 7,576 of them walking), and robots walking through each other.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Hospital staff on their feet (Priority: P1)

Robots at work in a hospital stand beside the beds. They no longer lie in them as if they were the patients.

**Why this priority**: it is plainly wrong on sight, and small.

**Independent Test**: open a hospital in working hours and look at a ward.

**Acceptance Scenarios**:

1. **Given** a ward in working hours, **When** its floor is open, **Then** every worker stands, and those at a bed face it.
2. **Given** a repair clinic with guests, **When** its floor is open, **Then** guests still lie in its beds and its staff stand behind the counter.
3. **Given** any other workplace with a bed or a bunk in it, **When** robots work there, **Then** none of them lies in it.

---

### User Story 2 - A place for each robot that waits for a lift (Priority: P1)

Robots waiting before the lift doors stand side by side, each at a place of its own, and walk in from there when the doors open. Riders inside the lift already have their own places; that does not change.

**Why this priority**: it is seen every morning in every tall building, and small.

**Independent Test**: open a tall dormitory in the morning on a floor where several robots wait.

**Acceptance Scenarios**:

1. **Given** several robots waiting at the same doors, **When** they stand, **Then** no two share a place.
2. **Given** robots waiting, **When** the doors open, **Then** those getting out have a free way between them, and those getting in walk from their places into the lift.
3. **Given** a robot that has taken a place, **When** others come or leave, **Then** it keeps that place until it gets in or goes to another lift's doors.
4. **Given** a building whose second lift answers the call, **When** the robot goes over to it, **Then** it walks to a free place at those doors without a jump.

---

### User Story 3 - A smooth picture in the rush hour (Priority: P2)

The picture stays smooth when thousands of robots walk to work at once.

**Why this priority**: it spoils the game in a grown city every morning. It comes before Story 4, which adds work to each picture.

**Independent Test**: time the picture of a city of 23,000 robots at 06:30.

**Acceptance Scenarios**:

1. **Given** a city of 23,000 robots at 06:30, **When** it is seen from any of the four places the speed check uses, **Then** each picture is ready within the limit for a grown city.
2. **Given** the same city and moment, **When** it is drawn before and after this change, **Then** the two pictures show the same robots in the same places.
3. **Given** a robot far away or out of sight, **When** the camera turns to it or comes near, **Then** it is where it should be, with no jump.
4. **Given** a robot with the camera locked on it, **When** it goes anywhere, **Then** it is followed as smoothly as today.

---

### User Story 4 - Robots step aside for each other (Priority: P3)

Robots that meet on a pavement or in a corridor step a little aside and go back to their way.

**Why this priority**: it is the largest change to how walking looks, and the least certain.

**Independent Test**: watch a busy pavement and a dormitory corridor in the morning.

**Acceptance Scenarios**:

1. **Given** two robots walking towards each other, **When** they meet on open ground, **Then** each passes on its right without touching.
2. **Given** a robot overtaking a slower one, **When** it passes, **Then** it goes round it.
3. **Given** a robot that stepped aside, **When** nobody is near, **Then** it is back on its way, with no jump on the way there or back.
4. **Given** any robot, **When** it steps aside, **Then** it arrives in the same minute as before.

### Edge Cases

- More robots work in a ward than can stand beside beds: the rest stand on the free floor.
- More robots wait for a lift than there are places before its doors: the rest stand further along the hall, and only when that is full do they share.
- The hall is a narrow passage, or a building has no drawn shaft.
- The game runs at high speed, so a whole queue comes and goes between two pictures.
- Two robots meet in a doorway, on a stair or between furniture, where there is no room to step aside: they may touch.
- A robot is selected, outlined or clicked while it steps aside: the outline and the click follow it.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: A robot at work MUST NOT lie in a bed or a bunk of its workplace.
- **FR-002**: Guests of a clinic and residents at home MUST lie in beds as before.
- **FR-003**: Robots waiting at the same lift doors MUST each have a place of their own while there is room, at least as far apart as robots in a full room.
- **FR-004**: The way straight out of the doors MUST stay free of waiting robots.
- **FR-005**: A waiting robot MUST keep its place, and walk, never jump, to it and from it.
- **FR-006**: The picture MUST keep to its limits in the rush hour, not only at the hour checked today.
- **FR-007**: Saving time MUST NOT change which robots are seen, where they stand or how those near the camera move.
- **FR-008**: The speed check MUST time a rush hour in a big city.
- **FR-009**: Robots near the camera MUST step aside for each other where there is room, and MUST NOT walk into walls, furniture, water or the road by it.
- **FR-010**: Nothing here may change the simulation: arrival times, money, jobs and saves stay as they are.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: In two cities of 6,000 robots no worker lies down at work, at any hour of a day.
- **SC-002**: In the same cities, over a morning, no two robots waiting for a lift stand closer than 0.38 m while the hall has room.
- **SC-003**: A city of 23,000 robots at 06:30 takes at most 33.3 ms a picture (30 fps) in every view of the speed check at 1600x900. The user saw about 83 ms (12 fps) in a larger window.
- **SC-004**: Every limit that holds today still holds with Story 4 in, SC-003 included.
- **SC-005**: On open pavement, at most a tenth as many pairs of walking robots overlap near the camera as today.
- **SC-006**: A city runs to the same save, byte for byte, before and after the whole feature.

## Assumptions

- The cause of the low fps is not measured yet. Reading the code points at the walking robots; the first task of Story 3 measures it, and the story is planned again if that is wrong.
- Real collisions, where robots block each other, are not wanted: the simulation decides when a robot arrives.
- Out of scope: real patients in hospitals. That changes the simulation, its balance and perhaps the saves, and gets a specification of its own.
- Out of scope: robots sharing places on metro platforms.
