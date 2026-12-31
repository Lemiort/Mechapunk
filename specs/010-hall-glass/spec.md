# Feature Specification: Hall Glass

**Feature Branch**: `010-hall-glass` (work goes straight to `master`, as the constitution says)

**Created**: 2026-12-29

**Status**: Implemented

**Input**: User description: "Special glass for panoramic windows that have no rooms behind them: painted halls for City Hall, malls, cinemas and theaters"

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A tall hall looks like one hall (Priority: P1)

The player looks at City Hall's entrance, a mall's atrium or a cinema's foyer from the street and sees one tall space behind all of the glass, not a stack of small rooms with curtains.

**Why this priority**: It is the whole request.

**Independent Test**: Look at each of the buildings in the object viewer from the street, by day and at night.

**Acceptance Scenarios**:

1. **Given** City Hall seen from the square, **When** the player looks through its front, **Then** a grand stair with a red carpet, a gold emblem and galleries stand behind it, with one floor and one ceiling.
2. **Given** a mall, **When** the player looks at its atrium, **Then** balconies with shops, escalators and hanging lights run up its whole height.
3. **Given** a cinema, **When** the player looks at its foyer, **Then** a ticket counter, film posters and neon show behind it.
4. **Given** the camera moves along the front, **When** the view crosses from one pane to the next, **Then** the hall goes on without a jump.

---

### User Story 2 - The theater gets a grand lobby (Priority: P2)

The theater's ordinary windows become tall glass between its columns, with a lit lobby behind: chandeliers, red curtains and a double staircase.

**Why this priority**: The user agreed to it; it changes the building's front, not only what shows behind it.

**Independent Test**: Look at the theater from the street in the object viewer.

**Acceptance Scenarios**:

1. **Given** a theater, **When** the player looks between its columns, **Then** glass reaches from the floor to the top of the lobby on both floors.

---

### Edge Cases

- A street door stands in the glass: the same hall shows beside it, over it and through its leaves.
- A floor is open: the glass that is left shows the same part of the hall as before, and is clear from inside.
- The building is far away and drawn simply: the same hall shows, in the same place.
- The sides of an atrium or a foyer: the middle of the same hall, no stretched picture.
- The halls' picture does not load: a wide ordinary room a storey; all other windows are as before.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: All glass before one tall hall MUST show one space: one floor, one ceiling, one back wall and one light.
- **FR-002**: City Hall's entrance, a mall's atrium, a cinema's foyer and a theater's lobby MUST each have a picture of their own.
- **FR-003**: No curtains, blinds or shades MUST hang in this glass.
- **FR-004**: The hall MUST stay in place when panes are cut by doors or by an open floor, and at every level of detail.
- **FR-005**: The theater's lobby MUST have glass from floor to ceiling on both of its floors.
- **FR-006**: All other windows MUST look as before.
- **FR-007**: The simulation and the saves MUST NOT change.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: The user finds the four buildings' pictures good before the change is pushed.
- **SC-002**: The limits of picture speed and memory (`docs/requirements/quality.md`) still hold.
- **SC-003**: Today's saves still load.

## Assumptions

- Painted pictures only: no view of the real inside and no mirror glass (user 2026-12-29).
- Robots do not show in the painted halls.
- The halls are lit day and night.
