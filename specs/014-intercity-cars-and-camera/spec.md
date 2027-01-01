# Feature Specification: Intercity Cars, One Camera Row and Speed

**Feature Branch**: `014-intercity-cars-and-camera` (work goes straight to `master`, as the constitution says)

**Created**: 2027-01-01

**Status**: Ready

**Input**: User description: "make the intercity train's cars selectable too, with the same outline and a page of their own; also a bit unify inspector with robots inspector. Look at and lock camera should be different things. Also add for both pedestrian and trains inspector current speed"

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Look once, or lock the camera (Priority: P1)

The pages of a robot and of a train's car begin alike: the name, what it belongs to, "Look at", "Lock camera", the speed, what it does now. "Look at" moves the camera there once and leaves it there. "Lock camera" keeps the camera on it until it is switched off or the player moves the camera.

**Why this priority**: the two pages disagree today: a train's "Look at" also holds the camera, a robot's does not.

**Independent Test**: on both pages press "Look at" and see the robot or car leave the picture; switch the lock on and see it stay in the middle.

**Acceptance Scenarios**:

1. **Given** a running car's page, **When** the player presses "Look at", **Then** the camera goes to the car once and the car drives on out of the middle.
2. **Given** the same page, **When** the player ticks "Lock camera" or presses F, **Then** the car stays in the middle until the lock is off or the camera is moved.
3. **Given** a robot's page, **When** the player does either, **Then** the same happens with the robot.
4. **Given** the camera locked on a robot, **When** the player presses "Look at" on its page, **Then** the camera comes near and stays locked.
5. **Given** a car in the street or the station, **When** the player double-clicks it, **Then** the camera goes to it once, as it does for a robot.

---

### User Story 2 - Select an intercity car (Priority: P1)

A click on a car of the intercity train selects and outlines it. Its page tells when the train comes and goes, what it does now, and which newcomers sit in the car or get off.

**Independent Test**: click each of the four cars on the line and, with the station open, at the platform.

**Acceptance Scenarios**:

1. **Given** the train on its viaduct, **When** the player clicks a car, **Then** that car alone is outlined and its page opens.
2. **Given** the station open with a train at the platform, **When** the player clicks a car, **Then** the station stays open.
3. **Given** a selected car, **When** the train leaves again, **Then** the same car stays selected, though the train now runs the other way.
4. **Given** the station's page, **When** the player clicks one of the day's trains, **Then** its page opens; for a train that is not in the city it says when it comes or that it has gone.
5. **Given** the camera locked on a car, **When** the train comes into the hall, **Then** the station opens, and it closes again when the car has left.

---

### User Story 3 - Read the speed (Priority: P2)

Both pages show the present speed in km/h of game time: of a robot on foot, in a lift or on a train, and of a car.

**Independent Test**: compare the speed with the way the robot or car is seen to move in a known time.

**Acceptance Scenarios**:

1. **Given** a train at a platform, **Then** its cars' speed is 0; between stations it is the speed it is drawn at.
2. **Given** a robot riding a train, **Then** its speed is the train's.
3. **Given** a robot that stands, sits or sleeps, **Then** its speed is 0.

### Edge Cases

- The intercity train beyond the tunnel mouth: the page stays, the camera waits at the mouth.
- A car selected below the street: the station below opens, whether the camera is locked or not, as for a robot.
- Another robot or car selected while the camera is locked: the lock goes over to it. Anything else selected ends the lock.
- A paused game: the speed is the one at that moment of game time.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: "Look at" MUST move the camera once; it MUST NOT hold it.
- **FR-002**: "Lock camera", also on F, MUST keep the camera on the selected robot or car until it is switched off, the player moves the camera, or something that does not move is selected.
- **FR-003**: The pages of robots and of cars MUST begin with the same rows in the same order.
- **FR-004**: A click on a drawn intercity car MUST select and outline that car alone; buildings and robots in front of it win.
- **FR-005**: The selection MUST stay on the same intercity car when the train leaves the way it came.
- **FR-006**: The intercity car's page MUST show the train's state, its platform, the minutes it comes and goes, the train's other cars as links, and the newcomers in the car.
- **FR-007**: The station's page MUST list the day's trains as links.
- **FR-008**: Selecting or locking on a car inside the station's hall MUST open the station; a locked camera's station closes when the car has left it.
- **FR-009**: Both kinds of page MUST show the speed at the drawn moment, in km/h of game time.
- **FR-010**: Nothing in the simulation or the saves MAY change.

### Key Entities

- **Selected car**: as in feature 013; an intercity car names the day's train and one of four cars, the first nearest the buffers.
- **Camera lock**: on or off; belongs to what is selected.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: A straight-down click on any intercity car in open view selects it, over every minute a train is in the city.
- **SC-002**: The shown speed differs from the drawn movement by less than 1 km/h in 95% of samples, for robots and cars.
- **SC-003**: A selected intercity car never jumps along its train over a whole day.
- **SC-004**: Existing saves load unchanged and the speed limits are no worse than before.

## Assumptions

- km/h of game time: a game minute counts as a minute, whatever the game's speed.
- The intercity train has no driver in the simulation, so its page names none.
- Newcomers still aboard have names but no page yet, so they are not links.
