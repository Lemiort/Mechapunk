# Feature Specification: Skip to a Robot's Next Event

**Feature Branch**: `017-skip-to-event` (work goes straight to `master`, as the constitution says)

**Created**: 2027-01-01

**Status**: Ready

**Input**: User description: "can u add skip to next event on robot's inspector?"

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Skip the waiting (Priority: P1)

The player watches a robot that sleeps, works or walks, presses "Skip to next event" on its page, and sees the city in the minute the next thing happens to it.

**Independent Test**: pause, select a resting robot, press the button: the clock stands at the minute it sets off.

**Acceptance Scenarios**:

1. **Given** a paused city and a resting robot, **When** the player skips, **Then** the city stops in the minute the robot sets off and is paused.
2. **Given** a city running at some speed, **When** the skip ends, **Then** it runs on at that speed.
3. **Given** a skip under way, **When** the player presses the button or key again, pauses, resumes or saves, **Then** the skip stops.

### Edge Cases

- Several things happen in one minute: one skip.
- The robot is scrapped, or nothing happens for three days: the skip ends there.
- The player selects something else meanwhile: the skip goes on, and the City window says so.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: A robot's page MUST offer the skip, also by key J.
- **FR-002**: An event is: the robot sets off, arrives, begins or ends work, or has news in its history other than small talk and the nightly rent.
- **FR-003**: The city MUST stop in the minute of the event, whatever the speed before.
- **FR-004**: After it the player's pause or speed MUST hold again.
- **FR-005**: Nothing in the simulation or in saves may change.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: Twelve skips in a row end in exactly the minutes a city run minute by minute has the events in.
- **SC-002**: In a city of 10,000 robots a skip over eight hours takes about a second.

## Assumptions

- Boarding a train is not an event of its own: a walk's next event is its arrival.
- Trains' pages have no skip.
