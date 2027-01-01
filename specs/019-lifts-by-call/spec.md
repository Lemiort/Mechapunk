# Feature Specification: Lifts Come When Called

**Feature Branch**: `019-lifts-by-call` (work goes straight to `master`, as the constitution says)

**Created**: 2027-01-01

**Status**: Ready

**Input**: User description: "robots walks to the entry point of stairs and then goes to elevator. Can u simulate elevator more precisely? On planning consider worst case of elevator, but in simulation it will arrive by call. Will it decrease speed of simulation?"

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Straight to the lift (Priority: P1)

A robot that takes the lift walks from its room to the hall and straight to the lift doors.

**Independent Test**: follow a robot from an upper floor of a tall building.

**Acceptance Scenarios**:

1. **Given** a robot leaving for the lift, **When** it reaches the hall, **Then** it turns to the lift doors and does not go to the stairs first.
2. **Given** a robot getting out of the lift, **When** it goes to its room, **Then** it does not pass the stairs either.

### User Story 2 - The lift comes when called (Priority: P1)

A lift stands where it was left. A robot calls it, waits, and goes with it; others who go the same way get in on the way.

**Independent Test**: open a tall dormitory in the morning and watch its lift.

**Acceptance Scenarios**:

1. **Given** nobody needs a lift, **When** time passes, **Then** it stands still with its doors shut.
2. **Given** two lifts, **When** a robot calls, **Then** the one that can be there first comes.
3. **Given** a full lift, **When** it leaves, **Then** those left behind wait for the next time.
4. **Given** a robot planning a trip, **When** it chooses when to leave, **Then** it reckons with the longest usual wait, and arrives early if the lift came sooner.
5. **Given** a robot whose lift came sooner or later than planned, **When** it goes on to the metro, **Then** it takes the train it can really catch.

### Edge Cases

- More robots wait than the plan allowed for: they arrive later than planned.
- A venue is still shut when a robot would be early: it arrives when it had planned to.
- A building is raised, or a robot changes its plans, while a lift is on its way.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: A way to or from a lift MUST leave the way to the stairs in the hall.
- **FR-002**: A lift MUST move only when somebody on board or waiting needs it, and stay where it was left.
- **FR-003**: Trips MUST be planned with a whole round of the lift as the wait.
- **FR-004**: A robot MUST arrive by when it really got out, and never before it has ridden.
- **FR-005**: The lift drawn MUST be the lift simulated, with its riders in it.
- **FR-006**: A saved city MUST go on exactly as one that was not saved.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: The simulation is at most 5% slower than before with 10,000 and with 30,000 robots.
- **SC-002**: Robots wait less than a minute for a lift on average.
- **SC-003**: Money, jobs, deliveries and shoppers stay within their limits over 40 days.

## Assumptions

- Robots still choose between stairs and lift by the usual wait, not the worst; otherwise nobody would take a lift over a few floors.
- Older saves no longer load, as the guide allows.
