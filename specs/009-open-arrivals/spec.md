# Feature Specification: Open Arrivals

**Feature Branch**: `009-open-arrivals` (work goes straight to `master`, as the constitution says)

**Created**: 2026-12-29

**Status**: Implemented

**Input**: User description: "Newcomers without a nightly limit: a growing town takes as many newcomers as it has free dorm beds, free jobs and seats on the day's intercity trains"

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Newcomers fill the room there is (Priority: P1)

The player's town finishes a dormitory and has work to give. The next day's trains bring as many newcomers as can live and work there, not three.

**Why this priority**: It is the whole request; the fixed number was what held every town back.

**Independent Test**: Give a town a known number of free beds, jobs and seats, let a midnight pass and count who is expected.

**Acceptance Scenarios**:

1. **Given** a growing town with 40 free dorm beds, more free jobs and empty trains, **When** midnight passes, **Then** 40 newcomers are expected on the day's trains.
2. **Given** a town with more beds and jobs than the day's trains have seats, **When** midnight passes, **Then** as many come as there are seats.
3. **Given** a town with free jobs on some shifts only, **When** midnight passes, **Then** newcomers for those shifts still come.

---

### User Story 2 - The town's own jobless come first (Priority: P1)

Nobody is brought to a town for a job its own residents out of work are waiting for.

**Why this priority**: Without it, no limit means crowds of jobless on City Hall's support. In a trial of 20 towns, two of them drove City Hall 7,000 to 8,000 credits into debt.

**Independent Test**: Give a town free jobs and as many jobless residents, and see that nobody new is expected.

**Acceptance Scenarios**:

1. **Given** 10 free jobs and 10 residents out of work, **When** midnight passes, **Then** no newcomer is chosen beyond the replacements.
2. **Given** 10 free jobs and 4 residents out of work, with beds and seats to spare, **When** midnight passes, **Then** 6 newcomers are chosen.

---

### Edge Cases

- No trains run: nobody is chosen beyond the replacements.
- Replacements for scrapped robots come as before, whatever the beds and jobs; the seats and homes they take are gone for the others.
- Newcomers still waiting for a seat from the day before count against the seats, beds and jobs.
- A home or a job in a building still going up is not free, except the builders' places at its site office, as before.
- A full-size city, which takes no newcomers beyond replacements, is unchanged.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: A growing town MUST have no fixed number of newcomers a night, and no setting for one.
- **FR-002**: Each midnight the newcomers beyond the replacements MUST be as many as the least of: free dorm beds, free jobs left over, and seats of the coming day's trains nobody has yet.
- **FR-003**: Free jobs left over MUST be all open places on all shifts, less the residents and expected newcomers without a job.
- **FR-004**: Each of these newcomers MUST have a dorm bed and a job kept for it when chosen; a shift without an opening MUST NOT stop newcomers for another shift.
- **FR-005**: Replacements for scrapped robots MUST come as before.
- **FR-006**: The same city with the same settings MUST have the same future, and a loaded save MUST go on as the original.
- **FR-007**: Cities that take no newcomers beyond replacements MUST develop as before.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: Over 20 towns of 120 days the average population is at least twice today's 358, and no town is smaller than today's smallest (356).
- **SC-002**: At day 120 at most 5% of the robots of these towns are out of work on average.
- **SC-003**: In none of the 20 towns does City Hall owe money on more than 5 days, nor at day 120.
- **SC-004**: Choosing newcomers for a whole day's trains in a town takes under 0.1 s on the development PC, so midnight does not halt the game.
- **SC-005**: A full-size city's six-day run gives the same figures as before.

## Assumptions

- Bursts are wanted: a new dormitory may fill in a day, as the user was told when choosing this.
- The train's seats and timetable stay as they are (6 trains of 114 seats).
- When and what a town builds stays as it is; only the arrivals change.
- Saves from before the change stop loading, as with every change of the saved settings.
