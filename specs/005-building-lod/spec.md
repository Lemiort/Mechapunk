# Feature Specification: Building Levels of Detail

**Feature Branch**: `005-building-lod`

**Created**: 2026-12-26

**Status**: Implemented

**Input**: User description: "Building levels of detail: large cities must draw smoothly without looking different"

## Context

Every building is drawn with all its pieces, however far away it is, so a large city runs at a few pictures per second by day. This feature draws distant buildings more simply, while the city keeps its look by day and by night.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A large city draws smoothly (Priority: P1)

A player with a large city looks at it whole, from above a district, from low between the buildings and from a street, at noon with sun shadows, and the picture moves smoothly.

**Why this priority**: The low frame rate is the reason for the feature.

**Independent Test**: In the reference city, measure the time per picture in the four reference views at noon and at night, before and after.

**Acceptance Scenarios**:

1. **Given** the reference city at noon, **When** it is seen in any of the four reference views, **Then** the time per picture is within the limit of SC-001.
2. **Given** any of these views by day or night, **When** it is compared with the build before this feature, **Then** it is not slower.
3. **Given** any game speed, **When** the sun moves, **Then** all shadows move with it in every picture, and no picture takes noticeably longer than its neighbours because of them.

---

### User Story 2 - The city looks the same by day (Priority: P1)

A player looks over the city by day and sees the same buildings as before: the same shapes, colours, rows of windows, roofs, neon and signs.

**Why this priority**: A fast city that looks poorer is not acceptable.

**Independent Test**: For every building style, compare pictures of the building before and after a level change, taken at the distance of that change at noon.

**Acceptance Scenarios**:

1. **Given** a building of any style at the distance where its level changes, **When** pictures of both levels are laid side by side at their true size, **Then** the user accepts them as the same building.
2. **Given** a building with setbacks, several towers or open walkways, **When** it is drawn at the simple level, **Then** these are still seen.
3. **Given** the whole city in view, **When** the metro viaduct is drawn in its simple form, **Then** its lines are still seen as clearly as before.

---

### User Story 3 - The city looks the same at night (Priority: P1)

A player looks over the city at night and sees single lit windows, down to points of light in the distance. A window that is lit from afar is still lit when they come closer.

**Why this priority**: The night view is the character of the game, and it is where simple buildings differ most easily from real ones.

**Independent Test**: Compare which windows are lit on the same building at each level, and compare night pictures of the reference views before and after.

**Acceptance Scenarios**:

1. **Given** a building at night, **When** it changes level, **Then** the same windows are lit, in the same colour of light.
2. **Given** the whole city at night, **When** its windows are too small to have a shape, **Then** it looks like separate points of light and not like glowing walls.
3. **Given** the reference views at night, **When** they are compared with the build before this feature, **Then** the city is neither brighter nor darker beyond the limit of SC-004.

---

### User Story 4 - Level changes do not catch the eye (Priority: P2)

A player flies over the city, zooms in and out and circles a building, and does not notice buildings changing.

**Why this priority**: It decides how the feature feels in play, but only matters once the levels exist and look right.

**Independent Test**: Move the camera along a fixed path across both level changes, by day and by night, and watch; then hold it at the distance of a change and move it slightly.

**Acceptance Scenarios**:

1. **Given** a camera moving towards or away from buildings, **When** they change level, **Then** the change does not distract.
2. **Given** a camera that moves slightly around the distance of a change, **When** the player watches a building there, **Then** it does not switch back and forth.

---

### User Story 5 - Changes to buildings show at once (Priority: P2)

A player opens a building, or watches one being built, changed or demolished, and it looks right at once from any distance.

**Why this priority**: A wrong or late building breaks trust in the picture, but it concerns few buildings at a time.

**Independent Test**: In the reference city, open, close, construct, change and demolish a building near, at middle distance and far away, while measuring the time per picture.

**Acceptance Scenarios**:

1. **Given** a building the player opens, **When** it is drawn at any distance, **Then** its open floors are seen as today, with no simple building in their place.
2. **Given** a building that is finished, changed or demolished, **When** the next picture is drawn, **Then** it shows the new state at whatever level the building has, and its neighbours are unchanged.
3. **Given** any of these changes, **When** it happens, **Then** there is no visible stutter.

---

### Edge Cases

- A building larger than the distance between two levels: the whole building has one level, chosen by its part nearest to the camera.
- The camera jumps to another place, or the player follows a fast train: buildings are at the right level at once, with none missing.
- Several buildings are finished or demolished in the same game minute, or at the highest game speed.
- A selected or highlighted building stands out at every level as it does today.
- A building near the camera and its distant neighbour cast shadows on each other: both shadows are complete.
- A building behind the camera or outside the picture still casts its shadow into it.
- Dusk and dawn: windows light up at the same moment at every level.
- Buildings that are not made from the building kit look as they do today.
- Data for the simple look that is missing or damaged: the game logs it, runs, and draws the buildings concerned in more detail instead.

## Requirements *(mandatory)*

### Functional Requirements

**Levels**

- **FR-001**: Each building MUST have one of three levels at a time, chosen by its distance from the camera: full nearby, medium from about 100 m, simple from about 400 m.
- **FR-002**: The full level MUST look exactly as buildings do today.
- **FR-003**: The medium level MUST leave out only window frames, trim and small clutter.
- **FR-004**: The levels MUST work for all 18 building styles and for every building the game can generate in them, with no work by hand for a single building. A style whose simple look the user does not accept MAY stay at the medium level, with the user's approval for that style.
- **FR-005**: A building MUST NOT switch back and forth between levels while the camera stays near the distance of a change.
- **FR-006**: An opened building MUST always be drawn as it is today, whatever its distance.

**Look of the simple level**

- **FR-007**: A simple building MUST keep the shape of the real one, with its setbacks, towers, open walkways and roof outline.
- **FR-008**: It MUST keep the colours of the walls and the size and spacing of the windows.
- **FR-009**: It MUST keep neon and signs, in the same place and colour.

**Night**

- **FR-010**: The same windows MUST be lit at every level, and they MUST be the ones that are lit today.
- **FR-011**: Lit windows too small to have a shape MUST still look like separate points of light, and MUST NOT flicker while the camera moves more than they do today.

**Shadows**

- **FR-012**: Buildings at every level MUST cast sun shadows wherever they do today, in the shape of the building.
- **FR-013**: Every shadow MUST follow the sun in every picture, at every game speed. Shadow updates MUST NOT be skipped, delayed or spread over several pictures.

**Changes to the city**

- **FR-014**: A building that is constructed, changed, demolished, opened or closed MUST be shown in its new state in the next picture, at every level.
- **FR-015**: Such a change MUST NOT cause a visible stutter, also when several buildings change at once.

**Metro**

- **FR-016**: The metro viaduct MUST have a simpler form for far views, and its lines MUST stay visible in the view of the whole city.

**Loading**

- **FR-017**: Whatever can be prepared before play starts MUST be prepared then, so that it causes no stutter in play. Long preparation MUST show its progress, MUST NOT freeze the loading screen, and MUST NOT be repeated at every start.

**What stays the same**

- **FR-018**: The simulation, saved cities and the generation of buildings MUST NOT change.
- **FR-019**: Everything needed to build and run the game MUST be in the public repositories.
- **FR-020**: If the building styles change later, an outdated simple look MUST be noticed before a release.

### Key Entities

- **Level**: how much of a building is drawn: full, medium or simple.
- **Reference city**: the saved city of 1,057 buildings and 3,754 robots.
- **Reference views**: four fixed views of it: whole city, district, low and street.

## Success Criteria *(mandatory)*

### Measurable Outcomes

Measured in the reference city, on the development PC, in a 1600x900 window with the same graphics settings, against the build before this feature.

- **SC-001**: At noon, a picture takes at most 33 ms on average in each of the four reference views.
- **SC-002**: No reference view is slower than before, by day or by night.
- **SC-003**: The user approves side-by-side pictures of all 18 styles at both distances where levels change, at noon and at night.
- **SC-004**: At night, the average brightness of each reference view differs from before by at most 5%.
- **SC-005**: On a building of each style, every window that is lit at the full level is lit at the other two, and no other.
- **SC-006**: When a building changes, no picture takes more than 10 ms longer than the average of that view.
- **SC-007**: The user confirms in the game that level changes do not distract while the camera moves.
- **SC-008**: Preparation takes at most 2 minutes the first time after an install or update, and opening a city takes at most 10 seconds longer than before at other times.

## Assumptions

- The distances of 100 m and 400 m are starting values. Planning may move them, as long as SC-001 to SC-003 hold.
- Smooth play matters more than short loading or a small download: work that would cause a stutter in play is done before play starts.
- The limits in SC-004, SC-006 and SC-008 are estimates, checked in planning.
- Times per picture are measured as in the analysis before this feature: without panels, with the simulation paused.
- Small roof objects such as antennas may be missing at the simple level.
- Buildings under construction are drawn as today until they are finished.

**Out of scope**

- Changes to the simulation, the save format, the generation of buildings or robots.
- New building styles.
- Choosing single pieces to draw on the graphics card.
- A frame rate of 60 pictures per second.
