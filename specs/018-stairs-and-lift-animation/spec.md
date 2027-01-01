# Feature Specification: Robots Climb Stairs and Stand in Lifts

**Feature Branch**: `018-stairs-and-lift-animation` (work goes straight to `master`, as the constitution says)

**Created**: 2027-01-01

**Status**: Ready

**Input**: User description: "I see now that taking stairs works incorrrectly - incorrect animation. Also can u disable walking animation when robot move in elevator up or down?"

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Climb the stairs (Priority: P1)

The player follows a robot up or down a stair and sees it climb: its knees lift, and each foot stands on a step.

**Independent Test**: open a dormitory, follow a robot that takes the stairs.

**Acceptance Scenarios**:

1. **Given** a robot on a building's stair, **When** it goes up or down, **Then** it follows both flights and the half landing, and its feet stand on the steps.
2. **Given** a robot on the half landing or a floor, **When** it goes on, **Then** it walks as on any floor.
3. **Given** an open floor, **When** a robot is on the upper flight, **Then** that flight is drawn under it.
4. **Given** the stairs of a metro platform, **When** a robot takes them, **Then** it climbs them step by step too.

### User Story 2 - Stand in the lift (Priority: P1)

A robot in a lift, or waiting at its doors, stands still.

**Independent Test**: follow a robot that takes a lift.

**Acceptance Scenarios**:

1. **Given** a robot in a lift, **When** the lift moves, **Then** the robot's legs do not.
2. **Given** a robot getting in or out, **When** it moves, **Then** it walks.

### Edge Cases

- The city is paused on the stairs: the robot holds its pose.
- Steps nobody counted, as in the central station: climbed as if 18 cm high.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: A robot going up or down steps MUST be drawn with a climbing movement of its own for each way.
- **FR-002**: Its feet MUST stand on the steps drawn, and its way MUST be as high as the step it is over.
- **FR-003**: The open floor MUST show its stair whole.
- **FR-004**: A robot that is carried or waits MUST stand.
- **FR-005**: Robots indoors MUST stand on the floor, not in it.
- **FR-006**: The movements MUST NOT come from the Mixamo files.
- **FR-007**: Nothing in the simulation or in saves may change.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: On every step of every stair tested, the way is within 1 cm of the step's top.
- **SC-002**: A foot that stands on a step moves less than 1.5 cm while it does.

## Assumptions

- A robot covers a flight in the time the simulation gives it; at high speeds the legs go as fast as it does.
