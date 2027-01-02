# Feature Specification: Hospitals and Malls on Demand

**Feature Branch**: `023-care-and-malls` (work goes straight to `master`, as the constitution says)

**Created**: 2027-01-02

**Status**: Planned ([plan.md](plan.md)), not built

**Input**: User description: "I want to reconsider hospitals and malls placement so they built on demand." Decided by the user on 2027-01-02:

- Hospitals do **repairs**, with real patients. They fit parts too, but **only new ones**.
- Small clinics are **only for the replacement of parts**. A clinic installs **whatever the patient brings**, so it is the only way to have a part from the black market fitted. It also keeps a **small reserve of parts, at an extra cost**.
- Hospitals **replace the repair shops** as well: all repairs are theirs.
- A mall is built **when it would pay**, its size following the demand.
- Both are built **near the robots who need them**.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Hospitals repair robots (Priority: P1)

A worn or damaged robot goes to a hospital, lies in a ward bed while it is repaired, and pays for it. A hospital also replaces a lost part with a new one.

**Acceptance Scenarios**:

1. **Given** a worn robot that can pay, **When** a hospital has a free bed, **Then** it goes there and leaves with less wear and a better condition.
2. **Given** a robot that lost a hand, **When** it can pay for a new part, **Then** a hospital fits one.
3. **Given** a robot that brings a second-hand part, **When** it asks a hospital, **Then** the hospital does not fit it.
4. **Given** a ward with patients and staff, **When** its floor is open, **Then** patients lie in the beds and staff stand beside them (REQ-361).

---

### User Story 2 - Clinics fit what is brought (Priority: P1)

A robot buys a part, at the black market for instance, carries it to a clinic and has it fitted for a fee. Without one it can take a part from the clinic's small reserve, which costs more.

**Acceptance Scenarios**:

1. **Given** a robot with a lost hand, **When** it buys a part on the black market, **Then** it leaves with the part in its keeping and the hand still lost.
2. **Given** a robot that carries a part it needs, **When** it visits a clinic, **Then** the part is fitted, with the quality it has.
3. **Given** a robot without a part, **When** the clinic has one in reserve, **Then** it is fitted for more than a hospital asks for a new one.
4. **Given** a worn robot that lacks no part, **When** it looks for a repair, **Then** it does not go to a clinic.

---

### User Story 3 - A hospital where it is needed (Priority: P2)

A hospital is built when more robots need repairs than the city's beds can take, on land near those robots.

**Acceptance Scenarios**:

1. **Given** hospitals whose beds were full for some nights running while robots in need were turned away, **When** the city reviews its building, **Then** a hospital is raised.
2. **Given** enough free beds, **When** jobs run short, **Then** no hospital is raised for the jobs' sake.
3. **Given** several free lots, **When** one is chosen, **Then** it is the one with the shortest ways, metro included, for robots whom the other hospitals serve worst.

---

### User Story 4 - A mall that pays (Priority: P2)

A company builds a mall when crowded and dear shops, diners and the like in reach would let it earn its cost back in time, of the size that earns most.

**Acceptance Scenarios**:

1. **Given** venues at their usual prices, **When** the city grows, **Then** no mall is raised, however many robots live there.
2. **Given** a part of the city whose venues are crowded and dear for some nights, **When** a mall there would pay, **Then** the company with the most money to spare raises one there.
3. **Given** a small lack, **When** a mall is raised, **Then** it is smaller than one for a large lack.

### Edge Cases

- A town too small for a hospital: where are its robots repaired?
- A robot without legs, which can only crawl: it must reach what it needs.
- A robot too poor for any repair.
- A part carried by a robot that is robbed, scrapped or moves away.
- A new city: which hospitals and malls stand on the first day?
- A hospital or a mall that stays empty after the demand has gone.

## Requirements *(mandatory)*

- **FR-001**: Hospitals MUST repair wear and condition and MUST fit only new parts.
- **FR-009**: No repair shop MUST be founded, opened or left in a city.
- **FR-002**: Clinics MUST NOT repair; they MUST fit any fitting part the patient brings, and sell from a small reserve at an extra cost.
- **FR-003**: The black market MUST sell parts and MUST NOT fit them.
- **FR-004**: A hospital MUST be raised by unmet need for repairs, and not by a lack of jobs or a number of robots.
- **FR-005**: A mall MUST be raised only when its expected earnings repay it in time, and its size MUST follow them.
- **FR-006**: The place of both MUST be chosen by the ways of the robots who need them. The side of the city does not limit it.
- **FR-007**: The same demand MUST NOT raise two buildings at once.
- **FR-008**: Money adds up, and the same seed gives the same city.

## Success Criteria *(mandatory)*

- **SC-001**: In cities of 6,000 robots or more, at most 1 in 50 robots that seek a repair and can pay for it find no bed within a day.
- **SC-002**: No hospital stands with more than two thirds of its beds empty for 30 days in a row in a growing city.
- **SC-003**: Most malls repay their cost within the time expected of them.
- **SC-004**: Robots live about as long as before over 40 days at 10,000 robots, and unemployment stays within its limits.

## Assumptions

- Repair shops are gone (user, 2027-01-02). Hospitals mend hands and legs, head, torso and wear, and do torso surgery.
- Saves get a new version; old ones are not migrated.
- The long run at 10,000 robots is part of the gates, as this changes the balance.
