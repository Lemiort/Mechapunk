# Feature Specification: Visible Shopping and Opened Boxes

**Feature Branch**: `015-visible-shopping` (work goes straight to `master`, as the constitution says)

**Created**: 2027-01-01

**Status**: Ready

**Input**: User description: "do robots actually buy something? I was observing a mini shop and goods were standing on shelves", and "yes" to showing the purchase (the robot goes to the shelf and carries a visible bag home) and opened boxes (a partly sold box stands open, so each sale changes the shelf)

## User Scenarios & Testing *(mandatory)*

### User Story 1 - See a robot shop (Priority: P1)

A customer stands before a shelf of the shop, facing it, and has a shopping bag in its hand from then until it is home.

**Why this priority**: today nothing tells a customer from a passer-by.

**Independent Test**: open a shop in the evening, pick a customer and follow it home.

**Acceptance Scenarios**:

1. **Given** an open shop with free places at its shelves, **When** customers are in it, **Then** each stands at a shelf and no two in one place.
2. **Given** a robot that has bought something, **When** it walks, stands or rides, **Then** a bag hangs from its right hand, or stands on the floor beside it while it sits.
3. **Given** the same robot, **When** it has come home and put its shopping away, **Then** the bag is gone.
4. **Given** a shop that had nothing for it, **When** the robot leaves, **Then** it has no bag.

---

### User Story 2 - See the shelf change (Priority: P1)

A box some things were taken from stands open and shows what is left in it, a thing for each. A sale is seen in the minute it is made.

**Independent Test**: watch one shop's shelf while robots buy and compare with the numbers on its page.

**Acceptance Scenarios**:

1. **Given** 25 snacks in a shop, **When** the player looks at its shelf, **Then** two closed boxes and an open one with five things stand there.
2. **Given** the same shelf, **When** a robot buys two, **Then** within a minute of the city the open box holds three.
3. **Given** a stack of boxes, **When** one of them is begun, **Then** the open one is on top, never under another.

### Edge Cases

- More goods than places: the boxes of a kind that do not all stand there are closed, and the begun one is seen where the rest stands.
- Every box of a kind is under another: all stay closed.
- A paused city: an opened building shows the numbers of the minute it stands at.
- More customers than places at the shelves: the rest stand on the free floor.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: Customers MUST take places at the shelves before any other place in a shop.
- **FR-002**: A robot MUST be drawn with a shopping bag exactly while it carries shopping, except lying down.
- **FR-003**: The bag MUST follow the hand's swing.
- **FR-004**: The box of each kind that is not full MUST stand open and hold as many things as are in it, where every box of the kind has a place.
- **FR-005**: The goods of the opened building MUST be those of the minute shown.
- **FR-006**: Nothing in the simulation or in saves may change.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: Every shop of three cities has places at its shelves, each within 0.9 m of a box's place.
- **SC-002**: One thing sold is one thing less on the shelf within a minute of the city.
- **SC-003**: Every view stays within its limit of 16.7 ms.

## Assumptions

- The goods leave the shelf when the robot arrives, as the simulation has it; it stands there with the bag already in hand.
- All bags look alike, whatever is in them.
- What shops stock, and how much, is not part of this.
