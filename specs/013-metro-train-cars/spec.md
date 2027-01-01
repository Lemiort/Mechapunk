# Feature Specification: Metro Cars You Can Select

**Feature Branch**: `013-metro-train-cars` (work goes straight to `master`, as the constitution says)

**Created**: 2027-01-01

**Status**: Implemented; the user's look at the game (T015) is open

**Input**: User description: "make metro train cars selectable and add inspector view. Highlight them with outline"

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Click a metro car (Priority: P1)

The player clicks a car of a metro train. That car is selected and a white line is drawn round it, like the line round a selected robot. The line moves with the car.

**Why this priority**: nothing else works without a way to select a car, and the outline shows what is selected.

**Independent Test**: click cars of trains that run, stand at a station and wait in a depot; each click outlines the car under the cursor and nothing else.

**Acceptance Scenarios**:

1. **Given** a train in sight, **When** the player clicks one of its cars, **Then** that car alone is outlined.
2. **Given** a building in front of a train, **When** the player clicks the building, **Then** the building is opened and no car is selected.
3. **Given** a robot on the platform in front of a car, **When** the player clicks the robot, **Then** the robot is selected.
4. **Given** a selected car, **When** the train turns round at the end of its line, **Then** the same car stays selected, now at the other end of the train.
5. **Given** a selected car, **When** the player presses Esc or clicks empty ground, **Then** nothing is selected and the outline is gone.

---

### User Story 2 - Read about the car and its train (Priority: P1)

With a car selected, the inspector shows its page: the line, the train, which car, what the train is doing, where it stops next and when, who drives it and who rides in the car. Names are links.

**Why this priority**: it is the second half of the request.

**Independent Test**: select a car and compare the page with what is seen: the train's place, the driver in the cab and the robots in the car.

**Acceptance Scenarios**:

1. **Given** a train between two stations, **When** its car is selected, **Then** the page names the next station and the minute it arrives.
2. **Given** a train at a platform, **When** its car is selected, **Then** the page names that station and the next one.
3. **Given** a train in its depot, **When** its car is selected, **Then** the page says so, and no one rides in it.
4. **Given** riders in the car, **When** the player reads the page, **Then** each is listed once, seated, standing or getting on or off, and a click on a name shows that robot.
5. **Given** the page of one car, **When** the player follows the link to the other car, **Then** that car is selected and outlined.

---

### User Story 3 - Reach a train from other pages (Priority: P2)

The line's page lists its trains as links to their pages, and a riding robot's page links to the car it rides in. The train's page can move the camera to the train and ride along.

**Why this priority**: trains are quicker to find by page than by chasing them with the mouse; the clicks of story 1 already work without it.

**Independent Test**: open a line's page, follow a train's link and press "Look at".

**Acceptance Scenarios**:

1. **Given** a line's page, **When** the player clicks a train, **Then** the train's first car is selected.
2. **Given** a robot aboard a train, **When** the player follows the train's link on its page, **Then** the car it rides in is selected.
3. **Given** a selected car, **When** the player presses "Look at", **Then** the camera goes to that car and rides along until the player moves it.

### Edge Cases

- A rider seen through a car's window: the first click means the car; once the car is selected, a click on a rider in it means the rider.
- A car in a tunnel under a closed street is not drawn, so it cannot be clicked. Selected by its page, it gets its outline when it comes into sight.
- A line that loses the selected train: the page says that the train is no more.
- The open building: a train behind it or in front of it is chosen by what is nearer, as for other things.
- A selected car and a selected robot exclude each other; only one is outlined.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: A click on a drawn metro car MUST select that car, unless a robot or a building in front of it is meant.
- **FR-002**: The selected car MUST be outlined in white over the finished picture, hidden where something stands in front of it, as the selected robot's outline is.
- **FR-003**: The selection MUST stay on the same car when its train turns round.
- **FR-004**: A robot inside a car MUST be clickable once that car is selected.
- **FR-005**: The inspector MUST show a page for the selected car: line, train, car, whether it is the front or the rear car, what the train is doing, the station it stands at, the next station and the time of arrival.
- **FR-006**: The page MUST name the robot driving the train when there is one, and every robot in the car, with who sits, who stands and who is at the doors.
- **FR-007**: Lines, stations, robots and the train's other car on the page MUST be links.
- **FR-008**: The line's page and a riding robot's page MUST link to the train.
- **FR-009**: "Look at" on the page MUST move the camera to the selected car and ride along.
- **FR-010**: Esc, a click on empty ground and closing the inspector MUST clear the selection.
- **FR-011**: Nothing in the simulation or the saves MAY change.

### Key Entities

- **Selected car**: a line, a train of that line and one of its two cars, numbered so that the number stays with the car.
- **Train's state**: what the train does now, the station it stands at, the next stop and its time.
- **Rider**: a robot in a car and its place, seated or standing.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: Over a whole service day of every line of a test city, a click at the middle of a car in open view selects that car every time.
- **SC-002**: Over the same day the selected car never jumps to the other end of the train.
- **SC-003**: The riders on the page are exactly the robots with a place in the car; those at its doors are listed apart.
- **SC-004**: With a car selected the picture takes no measurable time more than with a robot selected, and the speed limits hold.
- **SC-005**: Existing saves load unchanged.

## Assumptions

- The metro only. The intercity train at the central station is another kind of train and is left out.
- The outline goes round the clicked car, not the whole train: the request says "cars".
- The view and the inspector only read the timetable and the robots' booked rides; no new facts are recorded, so the page has no history.
