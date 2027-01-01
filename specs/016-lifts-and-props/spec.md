# Feature Specification: Lifts That Are Seen and Modelled Props

**Feature Branch**: `016-lifts-and-props` (work goes straight to `master`, as the constitution says)

**Created**: 2027-01-01

**Status**: Ready

**Input**: User description: "seems dormitory has some invisible elevator, because one robot I was following just was standing in the passage for couple secs, then just lifted itself. Also new meshes - they look too primitive. Use blender, and draw not just plain boxes, something more realistic"

## User Scenarios & Testing *(mandatory)*

### User Story 1 - See the lift a robot takes (Priority: P1)

A robot that goes up or down waits before a lift's doors, steps in when they open and rides with the car.

**Why this priority**: a robot that rises through the ceiling by itself looks like a fault.

**Independent Test**: follow a robot in a dormitory of five floors or more from its room to the street.

**Acceptance Scenarios**:

1. **Given** a dormitory with a lift, **When** any of its floors is open, **Then** a shaft with doors stands on it.
2. **Given** a robot waiting for the lift, **When** the car stops at its floor, **Then** the doors slide open, the robot steps in and they close.
3. **Given** a robot in the car, **When** the car moves or stops, **Then** the robot is exactly as high as the car's floor.
4. **Given** the car at the robot's floor, **When** the ride ends, **Then** the robot walks out round the walls, not through them.

---

### User Story 2 - Things that look like what they are (Priority: P2)

Arcade machines, charging posts, cartons, what is in them, shopping bags and lifts are modelled things, not boxes.

**Independent Test**: look at each in the object viewer, then in a shop, an arcade and a charging bay.

**Acceptance Scenarios**:

1. **Given** an arcade, **When** the player looks at its machines, **Then** they have a screen, sticks, buttons, a coin door and printed sides of several colours.
2. **Given** an open carton, **When** the player looks in it, **Then** there are cans, food pouches, cups, bottles or small cases in it, one a unit left.
3. **Given** a robot that carries shopping, **When** the player looks at the bag, **Then** it is a paper bag with handles and things in it.

### Edge Cases

- A core too small for a shaft of the usual width gets a narrower one.
- A tall dormitory has two cars and room for one shaft at the wall: the second stands across the hall; where the core is too shallow for it the two share one.
- A floor without a core has no shaft: cinemas, and the halls of theaters and City Hall.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: Every floor with a core in a building with lifts MUST have a shaft, clear of the stair and of other shafts.
- **FR-002**: Walls, ways and cars MUST agree on where the shafts are.
- **FR-003**: A rider MUST be as high as its car from stepping in until it steps out.
- **FR-004**: A lift's doors MUST be open only while a car stands at the floor.
- **FR-005**: The ways to and from every shaft MUST cross no wall.
- **FR-006**: The things of story 2 MUST be drawn from models whose source is in the repository.
- **FR-007**: Nothing in the simulation or in saves may change.

## Success Criteria *(mandatory)*

- **SC-001**: No dormitory with a lift is without a shaft in three cities of 8,000 robots (117 had none).
- **SC-002**: A rider's height is never more than 1 mm from its car's.
- **SC-003**: The frame rate limits hold.

## Assumptions

- Older furniture keeps its models.
- The simulation books lifts as before; only what is drawn changes.
