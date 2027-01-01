# Feature Specification: Storerooms That Belong to Somebody, Boxes to Select

**Feature Branch**: `020-stores-and-boxes` (work goes straight to `master`, as the constitution says)

**Created**: 2027-01-01

**Status**: Ready

**Input**: User description: "What are these full shelves in back of the mall that belongs to no room, I guess? because they are not selectable + part of them in closed rooms with no door. City hall also has this large wall of shelves with goods that are standing on the way and don't belong to any room. Also make items selectable, add inspector + outline for them"

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Every storeroom is somebody's (Priority: P1)

Shelves with goods stand in a room that belongs to a shop or to customs, and that room can be entered and selected.

**Independent Test**: open a mall and City Hall and click the shelves at the back.

**Acceptance Scenarios**:

1. **Given** a mall, **When** the player clicks the floor of a stock room, **Then** the shop it belongs to is selected and both its rooms are marked.
2. **Given** a stock room, **When** the player looks at its walls, **Then** there is a door to its shop.
3. **Given** City Hall, **When** the player opens the ground floor, **Then** customs' goods stand in a walled storeroom behind its counters and nowhere in the way.
4. **Given** a back room that is nobody's, **When** the player opens the floor, **Then** it has no shelves and no goods.

### User Story 2 - A box can be selected (Priority: P1)

A click on a box of goods, or on a bottle behind a bar, selects it: it has an outline and a page that says what is in it.

**Independent Test**: open a shop and click a box.

**Acceptance Scenarios**:

1. **Given** an open building, **When** the player clicks a box, **Then** it is outlined and its page shows the kind, how much is in it, in what condition, who made it and when, what it is worth, and whose it is.
2. **Given** a selected box, **When** its goods are sold, **Then** the page says that it is gone.
3. **Given** a robot in front of a shelf, **When** the player clicks it, **Then** the robot is selected, not the box.

### Edge Cases

- More goods than there are places for boxes: a box stands for several, and its page says so.
- Goods from abroad at customs have no maker.
- Racks and makers' halls are shared by several rooms: a box there is the building's.
- Empty cartons of a courier depot hold nothing and cannot be selected.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: Each stock room with shelves MUST belong to one room, have a door to it and be selected with it.
- **FR-002**: A stock room that is nobody's MUST have no shelves and no goods.
- **FR-003**: Customs' storeroom MUST be walled and no way to the street or the lifts may lead through it.
- **FR-004**: A click on a box or a bottle in store MUST select it, unless something stands before it.
- **FR-005**: The selected box MUST have an outline like a selected robot's.
- **FR-006**: The page of a box MUST list what is in it; every thing in store is in exactly one box.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: In a mall and in City Hall no shelf stands outside a room that can be selected.
- **SC-002**: The things of all boxes of a place add up to what it has in store.
- **SC-003**: Money, jobs, deliveries and shoppers stay within their limits over 40 days.

## Assumptions

- Things in use, in homes or carried by robots are not boxes; they stay on the pages of robots and rooms.
- Saves still load: places of rooms in their buildings do not change.
