# Feature Specification: Goods Made, Imported and Delivered

**Feature Branch**: `012-goods-and-customs` (work goes straight to `master`, as the constitution says)

**Created**: 2026-12-30

**Status**: Implemented; the user's look at the game (T044) is open

**Input**: User description: "Let's add customs, that will be located in city hall. There robots and companies can buy items with some fee. We also need to start manufactoring items on factories. So they will be delivered to local warehouses, shops and distributed between robots."

**Answers of the user (2026-12-30)**: money for imports leaves the city and exports bring money in; goods are carried on foot by couriers, a profession of its own with its own kind of company; body parts are made too, because robots use them; factories, foundries and assembly lines all make goods; knives and pistols wait; the other assumptions are accepted.

This is the re-plan that REQ-263 waits for. Items exist since REQ-102 to REQ-108: a new city is stocked with them, but nothing makes, moves or uses them.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Goods are bought and used up (Priority: P1)

A robot eats a meal at a diner and the diner has one meal less. It buys snacks, coolant or a battery in a shop, carries them home and uses them there. Plates and cups break. The player opens a venue's or robot's page and sees what is really there.

**Why this priority**: Without use, a factory would fill the city once and stop. Every other story needs goods to run out.

**Independent Test**: Run a stocked city with no new goods and watch stocks fall by exactly what was served, sold and broken.

**Acceptance Scenarios**:

1. **Given** a diner with 10 meals, **When** 3 guests are served, **Then** it has 7.
2. **Given** a shop with goods, **When** a robot buys one, **Then** the item is the robot's, goes home with it, and the shop has one less.
3. **Given** a bar with no bottles, **When** a guest comes, **Then** the guest is not served, gets less out of the visit, and is less drawn to that bar while it is out of stock.
4. **Given** a cup worn out by use, **When** it breaks, **Then** it is gone from the city.
5. **Given** a robot out of snacks at home, **When** it next has time and money, **Then** a shop draws it.
6. **Given** a robot that lost a hand and a clinic with a hand of its style, **When** it is treated, **Then** that hand is fitted, is the robot's own item, and the clinic has one less.
7. **Given** a clinic without a fitting part, **When** the robot is treated, **Then** no part is fitted or paid for, and the clinic orders one.

---

### User Story 2 - Customs in City Hall (Priority: P2)

City Hall has a customs counter in its hall. A robot that needs something no shop has walks there, pays the price and a fee, and walks away with it. A company short of goods orders there too.

**Why this priority**: A young town has no factory. Customs keeps it supplied, and is the first place where goods enter the city.

**Independent Test**: Run a town without factories and watch its shops and robots supplied through customs alone.

**Acceptance Scenarios**:

1. **Given** a robot that needs a battery and no shop that has one, **When** customs is open, **Then** the robot walks to City Hall, pays price plus fee and holds the battery.
2. **Given** a purchase at customs, **When** it is paid, **Then** City Hall's books show the fee as income of its own.
3. **Given** a shop that has the item, **When** a robot needs it, **Then** it goes to the shop and not to customs.
4. **Given** a robot or company without the money, **When** it wants an import, **Then** it buys nothing and owes nothing.
5. **Given** customs out of a kind, **When** the next intercity train arrives, **Then** customs has it again.
6. **Given** a paid import, **When** the money is counted, **Then** the price has left the city and the fee has not.

---

### User Story 3 - Factories make goods (Priority: P3)

Robots on shift in a factory, a foundry or an assembly line make items, body parts among them. Below, "factory" means all three. The factory's page says what it makes, how many it made today and what waits to be collected. Each item remembers which factory made it and when.

**Why this priority**: It gives factories a purpose and makes the city supply itself.

**Independent Test**: Staff one factory, run one day and count the finished items against the hours worked.

**Acceptance Scenarios**:

1. **Given** a staffed factory, **When** a shift ends, **Then** goods lie in the factory in proportion to the hours worked.
2. **Given** a factory with no workers present, **When** time passes, **Then** nothing is made.
3. **Given** a city short of meals and full of cups, **When** a factory chooses its next goods, **Then** it makes meals.
4. **Given** a factory whose storage is full, **When** its robots work on, **Then** no more goods are made until some leave.

---

### User Story 4 - Couriers, warehouses and exports (Priority: P4)

Courier companies have depots and employ couriers, who carry goods on foot during their shift. Finished goods go from factories to warehouses, and from there to the shops, diners, bars and workplaces that run short. What the city has too much of is carried to customs and sold abroad. The player can follow a courier and see on a warehouse's page what it holds and where it goes.

**Why this priority**: It joins the makers to the sellers. Until it exists, goods stay at the factory.

**Independent Test**: Put goods in one factory, leave one shop empty and follow them through the warehouse to the shop's shelf.

**Acceptance Scenarios**:

1. **Given** finished goods in a factory and a warehouse with room, **When** a delivery is done, **Then** the goods are in the warehouse and nowhere else.
2. **Given** a shop below its target stock and a warehouse that has the goods, **When** a delivery is done, **Then** the shop has the goods and has paid for them.
3. **Given** a city with no warehouse, **When** a shop runs short, **Then** goods go to it from the factory directly.
4. **Given** a shortage no warehouse or factory can fill, **When** the company can pay, **Then** it orders at customs and a courier brings the goods.
5. **Given** a waiting delivery, **When** a courier takes it, **Then** it walks to the seller, loads, walks to the buyer, unloads, and its company is paid.
6. **Given** a warehouse with more of a kind than the city needs, **When** the next train leaves, **Then** what couriers brought to customs is sold abroad and the owner is paid with money new to the city.
7. **Given** deliveries that wait too long, **When** nights pass, **Then** another depot opens and hires.

---

### User Story 5 - The player sees the trade (Priority: P5)

The statistics show, per day, goods made, imported, exported, sold, used and broken, the fees City Hall took, the money imports took out and exports brought in, and which kinds are short.

**Why this priority**: It lets the player judge the system, but the city works without it.

**Independent Test**: Compare the figures of one day with that day's events.

**Acceptance Scenarios**:

1. **Given** a finished day, **When** the player opens the statistics, **Then** made plus imported plus brought by newcomers, less used, broken, exported and otherwise removed, equals the change in stock.

### Edge Cases

- A factory, warehouse or shop is closed or torn down with goods inside: its owner's goods move to another place of the owner, else to a warehouse with room, else they are written off and counted.
- A company goes bankrupt with goods or an order under way: goods go with the property to the new owner; unpaid orders lapse.
- A buyer cannot pay when a delivery arrives: the goods stay the seller's and go back into stock.
- A carrier is hurt, loses its job or its shift ends on the way: the goods are not lost, and the delivery is finished or handed on.
- Two buyers want the last item: the order is fixed by rule, never by chance.
- City Hall is closed or has no clerk at work: customs sells nothing until one is there.
- No intercity train comes (a city that takes no newcomers still has trains, REQ-308): customs is refilled all the same.
- A robot has no free hand: it buys nothing it would have to carry.
- A robot is scrapped: the hands and legs it still had go to a black market as used parts; the rest goes with it.
- A robot with lost legs can reach only a clinic (REQ-061): it waits for the clinic to get legs and is not sent to customs.
- A town with no courier yet, or none at work: deliveries wait, and robots still buy at customs themselves.
- The city imports more than it exports for long: its money shrinks; imports stop for whoever cannot pay, and nobody borrows for them.
- The game is saved with a delivery or purchase under way: it goes on after loading.

## Requirements *(mandatory)*

### Functional Requirements

**Use and sale**

- **FR-001**: Diners and noodle bars MUST use up a meal, and bars drinks from a bottle, for each guest served; plates and cups MUST wear with use and break.
- **FR-002**: A robot that shops MUST get real items out of the shop's stock, carry them home and use them there: snacks, coolant, batteries, and plates and cups in place of broken ones.
- **FR-003**: A venue without stock MUST NOT serve or charge for it; its guest gets a reduced effect (a setting) and robots MUST prefer venues that can serve them.
- **FR-004**: Tools of workplaces MUST wear with shifts, break, and be replaced like other stock.

- **FR-022**: A home short of its goods MUST draw its robots to a shop on their way or in their free time, within their daily budget, so that robots and not only venues get goods.
- **FR-023**: A clinic MUST fit a hand, legs or torso only from its stock and in the robot's own style; the fitted part becomes the robot's item and the old one is gone. A black market MUST fit only used parts, which come from scrapped robots.

**Customs**

- **FR-005**: City Hall MUST have a customs counter in its entrance hall, open while City Hall's clerks work and at least one is there. Robots MUST walk to it to buy.
- **FR-006**: An import MUST cost the item's price plus a customs fee in percent, which is a setting; the fee MUST be City Hall's income. The price itself MUST leave the city and be counted as such.
- **FR-007**: Customs' stock MUST come by intercity train; how much of a kind a train brings is a setting.
- **FR-008**: Robots and companies MUST buy at customs only what they cannot get in the city, and only with money they have.
- **FR-009**: Customs MUST NOT sell weapons other than batons for the police.

- **FR-024**: Customs MUST sell the city's surplus abroad when a train leaves, at a share of its price that is a setting; that money comes into the city, goes to the goods' owner and is counted. How much a train takes is a setting. Exports carry no fee.

**Manufacture**

- **FR-010**: Factories, foundries and assembly lines MUST make items in proportion to the hours robots work in them; each item kind has its own amount of work, scaled by one setting. They make every kind of goods in scope, body parts in each style included.
- **FR-011**: Each factory MUST make the kind the city is shortest of against its targets, and change over only when a batch is done.
- **FR-012**: Every made item MUST carry its maker and the time it was made, and have a quality.
- **FR-013**: A factory MUST stop making goods when its storage is full, and MUST be paid for what it sells.

**Delivery**

- **FR-014**: Goods MUST move from factory to warehouse and from warehouse to the venues, shops and workplaces below their target stock, carried on foot by couriers on shift, whom the player can see and follow.
- **FR-015**: A delivery MUST belong to one seller and one buyer, be paid once on arrival, and be served in a fixed order: the emptiest buyer first.
- **FR-016**: With no warehouse, goods MUST go straight from factory to buyer.
- **FR-025**: Courier MUST be a job of its own at a depot, with hours, wages and career like other jobs, and courier companies a kind of business of their own with owners, books, profits and closures.
- **FR-026**: The buyer MUST pay the courier company for each delivery, by a setting; a city MUST start with a depot, and open more when deliveries wait too long.
- **FR-017**: Homes MUST be supplied only by what their robots buy and bring home.

**The whole**

- **FR-018**: After a city's first stocking, no item MUST appear except from a factory, customs or a newcomer's luggage and body, and none vanish except by being used, broken, exported, scrapped or written off; each way MUST be counted.
- **FR-019**: Buying goods MUST take the place of the same share of today's payments for supplies, so nobody pays twice; what remains stands for raw materials.
- **FR-020**: Money MUST add up, the same city with the same settings MUST have the same future, and a city saved at any moment MUST go on the same after loading.
- **FR-021**: The pages of shops, venues, factories, warehouses, customs, robots and homes MUST list the items there; the statistics MUST show the daily figures of User Story 5.

### Key Entities

- **Item**: exists today: kind, material, quality, count, condition, owner, place, and maker and time made, which are now filled in.
- **Target stock**: how much of each kind a place wants; what it lacks is its shortage.
- **Production batch**: a factory's current kind, the work done and the work needed.
- **Delivery**: goods, from, to, seller, buyer, price and state (waiting, under way, done).
- **Customs**: City Hall's counter, its stock, its fee, and the goods waiting for export.
- **Courier company, depot, courier**: the business, its room and its workers.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: In a city of 10,000 robots over 40 days, at least 95% of guests are served from day 10 on.
- **SC-002**: In that city at least 70% of the goods used from day 20 on were made in the city.
- **SC-003**: A town with no factory serves at least 85% of its guests, supplied by customs.
- **SC-004**: On every day of every test run the count of items adds up exactly, as money does.
- **SC-005**: City Hall owes nothing on any day of the 40 day run, and the money in the city changes by at most 10% between day 10 and day 40 through trade.
- **SC-006**: Over 100 towns of 120 days the average population is at least 1,116, 95% of the 1,175 before goods, and at most 5% are out of work. (First written for the 20 towns of REQ-320, 1,165 of 1,226; those twenty happened to grow well, and twenty are too few to tell 5%.)
- **SC-007**: Every limit of `docs/requirements/quality.md` on speed, memory and frame time still holds.
- **SC-009**: From day 10 on, at least 1,500 of 10,000 robots visit a shop a day (2 in three days today), and half of all deliveries arrive within 24 hours of their order.
- **SC-010**: From day 20 on, at least 90% of the robots that lost a hand or legs and can pay have a new one within 3 days.
- **SC-008**: A player can follow one item from the factory that made it to the robot that has it using the pages alone.

## Assumptions

- **Goods in scope** are the stock and tool kinds of REQ-102 and the body parts the game replaces: torso, left hand, right hand and legs, in four styles. Heads and arms are never replaced (REQ-065) and not made. Clothes are not made, sold or dropped yet, and the user's note of 2026-12-27 stays with REQ-263.
- Work yards, offices, data farms and repair shops make nothing. The workshop a town starts with is an assembly line, so every town makes goods from its first day.
- Raw materials stay money only: a factory pays for them through the supply market and never runs out.
- Knives, pipes and pistols are neither made nor imported. The black market keeps what it has; smuggling is a later feature.
- Weapons do not change robberies or fights yet, though the old plan had that.
- The fee starts at 20% and is tuned in the balance run; the player changes it as any setting.
- Customs uses City Hall's present clerks and hours (REQ-305), 8:00 to 16:00; no new kind of job there.
- Goods are not carried from the train to City Hall in view; they are there when the train has come.
- New cities still start stocked, and newcomers bring their plates and cups (REQ-106, REQ-107).
- Item props on tables and shelves are not part of this; pages show the items.
- The save version rises and older saves do not load, as the project's rules allow.
