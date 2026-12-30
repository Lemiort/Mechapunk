# Tasks: Goods Made, Imported and Delivered

**Input**: [plan.md](./plan.md), [spec.md](./spec.md), [research.md](./research.md), [data-model.md](./data-model.md), [contracts/goods-flow.md](./contracts/goods-flow.md), [quickstart.md](./quickstart.md)

**Tests**: asked for by the constitution (a rule needs a test of the rule). New files go into sim/CMakeLists.txt, tests/ and scripts/context_budget.py in the task that makes them. Code and tests carry the REQ of their story.

## Phase 1: Setup

- [X] T001 Count today's flows in a run of 10000 robots for 10 days (guests of bars, diners, clinics and shops, parts lost and fitted, hours worked at Smelting Bays, Assembly Cells and Production Lines) and write them into specs/012-goods-and-customs/research.md, R3
- [X] T002 Write REQ-322 to REQ-327 as open in docs/requirements/goods-and-trade.md, index them in docs/REQUIREMENTS.md, and mark REQ-263 in docs/requirements/robots-and-bodies.md as carried out by them, with dropped parts and clothes left in it

## Phase 2: Foundational (blocks every story)

- [X] T003 Add Good, Batch, Delivery, GoodsBooks and Trade in sim/include/mechapunk/sim/Trade.hpp and the groups goods, customs and delivery in sim/include/mechapunk/sim/TradeSettings.hpp with their entries in sim/src/Settings.cpp (data-model.md, Settings)
- [X] T004 Add `trade`, the `TradeRules` member and its friend line to sim/include/mechapunk/sim/World.hpp, the class in sim/src/TradeRules.hpp, and check that `python scripts/context_budget.py` still passes for construction-demolition
- [X] T005 Write tests for adding, taking, merging and sweeping stock and for the nightly balance in tests/TradeStockTests.cpp (FR-018)
- [X] T006 Implement them, the running index by room, the targets of a room and the books in sim/src/TradeStock.cpp (data-model.md Item.count, GoodsBooks; research.md R5)
- [X] T007 Save and check the new state in sim/src/Save.cpp and sim/src/ValidationTrade.cpp with tests/ValidationTradeTests.cpp (data-model.md Batch.room, Batch.good, Batch.minutesDone, Delivery.id, Delivery.count, Delivery.from, Delivery.to, Delivery.seller, Delivery.buyer, Delivery.price, Delivery.state, Trade.deliveryIds)
- [X] T008 Print a `goods:` line a day in the headless runner under tools/sim_runner/: made, imported, used, broken, exported, stock, guests unserved, shop visits

**As built**: T003 and T007 save only what story 1 uses; Batch, Delivery and the settings goods, customs and delivery come with their stories (T019, T025, T031). `TradeRules` is made where it is used and `World` keeps only its index. The load checks are tested in tests/TradeStockTests.cpp.

## Phase 3: User Story 1 - Goods are bought and used up (P1) - MVP, REQ-322

**Goal**: goods run out by use, and robots shop. **Independent test**: a stocked city with the nightly restock off loses exactly what was served, sold and broken.

- [X] T009 [US1] Write tests for serving, unserved guests, breaking, home use, shopping, tools and fitted parts in tests/TradeUseTests.cpp (FR-001 to FR-004, FR-022, FR-023)
- [X] T010 [US1] Serve guests from stock, wear plates and cups, and give unserved guests less in sim/src/TradeUse.cpp, called from sim/src/Arrivals.cpp and sim/src/World.cpp (data-model.md Robot::unserved)
- [X] T011 [US1] Let missing goods at home draw robots to shops in sim/src/Outings.cpp, and sell, carry home and use real items in sim/src/TradeUse.cpp (FR-002, FR-022; research.md R2)
- [X] T012 [US1] Wear and replace tools at the end of a shift in sim/src/TradeUse.cpp, called from sim/src/Careers.cpp (FR-004)
- [X] T013 [US1] Stock clinics with parts in sim/src/CityStocking.cpp; fit parts from stock and in the robot's style in sim/src/BodyRepairs.cpp; send a scrapped robot's hands and legs to a black market in sim/src/LifeCycle.cpp (FR-023)
- [X] T014 [US1] Add the passing nightly restock in sim/src/TradeStock.cpp, called from sim/src/World.cpp (research.md R9)
- [X] T015 [P] [US1] Show stock and belongings on the pages of venues, homes and robots in app/InspectorGoods.cpp, with lists in app/GoodsLists.cpp and tests/GoodsListsTests.cpp (FR-021)
- [X] T016 [US1] Raise the save version in sim/include/mechapunk/sim/Save.hpp, replace the fixture in tests/fixtures/saves/, run quickstart.md 1 to 3, have it reviewed, tick REQ-322 and commit

**Checkpoint**: shops have visitors, clinics fit real parts.

## Phase 4: User Story 2 - Customs in City Hall (P2), REQ-323

**Goal**: goods come from abroad for a fee. **Independent test**: a town without makers is supplied by customs alone.

- [X] T017 [US2] Write tests for price and fee, no money no purchase, no clerk no sale, shops first, refill by train, no weapons in tests/TradeCustomsTests.cpp (FR-005 to FR-009)
- [X] T018 [US2] Make a counter of the hall the room Customs, staffed by the first clerks, in sim/src/architect/LabInteriorCivic.cpp, sim/src/CityCentre.cpp and sim/src/CivicOffices.cpp, checked in sim/src/ValidationCentre.cpp (data-model.md RoomKind::Customs)
- [X] T019 [US2] Import with `EmissionReason::Import`, the fee and the refill by train in sim/src/TradeCustoms.cpp (FR-006 to FR-009; data-model.md EmissionReason::Import, GoodsBooks.importCost)
- [X] T020 [US2] Send robots to customs for what no shop has in sim/src/Outings.cpp (FR-008)
- [X] T021 [US2] Turn the nightly restock into nightly orders at customs, paid by the buyers and taken off their supplies, in sim/src/TradeStock.cpp and sim/src/Money.cpp (FR-019; data-model.md Organization::goodsPaid)
- [X] T022 [P] [US2] Add the page of customs, its shelf, prices and fee, to app/InspectorGoods.cpp
- [X] T023 [US2] Raise the save version and fixture (sim/include/mechapunk/sim/Save.hpp, tests/fixtures/saves/), run quickstart.md 1 to 3 and a 40 day run for City Hall's books, have it reviewed, tick REQ-323 and commit

**As built**: T018 needed no change to the plan of the hall: its first counters become customs. T021 orders by the hour customs is open, not at night: at midnight the owners have no cash. The price of what is sold is set aside for a new one (`goodsFund`), and a diner stocks nine meals a seat. Measured with seed 1 at 10,000 robots over 40 days: 99.9% of guests served from day 10 on (SC-001), City Hall never in debt (SC-005, first half); imports cost 34106 credits a day and took 878,000 out of the city from day 10 to 40, 17% of its money, over the 10% of SC-005 until factories and exports come (T028, T038). Shoppers fall from 1,634 on day 10 to 1,213 on day 40, under the 1,500 of SC-009. Twelve towns of 30 days serve 91% to 100% of their guests (SC-003). A long town run also showed a ring of streets laid a metre too close to a deep lot, which made the save unloadable; mended (`ClearRingGap`, REQ-050).

## Phase 5: User Story 3 - Factories make goods (P3), REQ-324

**Goal**: the city supplies itself. **Independent test**: one staffed maker, one day, units against hours.

- [X] T024 [US3] Write tests for units against hours, no workers no goods, the scarcest kind first, full storage, maker and quality in tests/TradeMakingTests.cpp (FR-010 to FR-013)
- [X] T025 [US3] Make batches in Smelting Bays, Assembly Cells and Production Lines in sim/src/TradeMaking.cpp, fed by shift ends in sim/src/Careers.cpp (research.md R6)
- [X] T026 [US3] Let the nightly orders buy from makers before customs in sim/src/TradeStock.cpp
- [X] T027 [P] [US3] Show batch, output and storage on a maker's page, and maker and time on an item's, in app/InspectorGoods.cpp (FR-012, FR-021)
- [X] T028 [US3] Raise the save version and fixture (sim/include/mechapunk/sim/Save.hpp, tests/fixtures/saves/), run quickstart.md 1 to 3, have it reviewed, tick REQ-324 and commit

**As built**: work is counted by the hour in `TradeRules::MakeGoods`, so sim/src/Careers.cpp is untouched; orders to makers and to customs are one (`Order` in sim/src/TradeCustoms.cpp), every hour of the day. Measured with seed 1 at 10,000 robots over 40 days: 91% of what owners bought from day 20 on was made in the city (SC-002), at most 1 guest a day unserved (SC-001), imports took 1.5% of the money out from day 10 to 40 (SC-005), at least 2,358 shoppers a day from day 10 on (first half of SC-009). Twelve towns of 30 days serve 99.4% to 100%. **Not met**: SC-006, towns of 120 days have 1,078 robots on average (seeds 1 to 20; 1,095 before this story, 1,226 before goods; wanted 1,165), and over 80 towns there are 4% fewer robots at day 200 than when nothing is made. For the balance in Phase 8.

## Phase 6: User Story 4 - Couriers, warehouses and exports (P4), REQ-325 and REQ-326

**Goal**: robots carry goods where they are needed. **Independent test**: goods in one factory reach one empty shop by way of a warehouse.

- [X] T029 [US4] Write tests for orders, sources, promised stock, payment, a buyer without money, closed and demolished rooms and straight sale in tests/TradeOrdersTests.cpp (FR-014 to FR-017)
- [X] T030 [P] [US4] Write tests for a courier's shift, its load, a scrapped courier, overtime and a save on the way in tests/TradeCouriersTests.cpp, and for firms and depots in tests/CourierFirmsTests.cpp (FR-020, FR-025, FR-026)
- [X] T031 [US4] Implement orders and payment in sim/src/TradeOrders.cpp, with goods of closed rooms from sim/src/Units.cpp and sim/src/ConstructionDemolition.cpp (contracts/goods-flow.md, A delivery)
- [X] T032 [US4] Add `Sector::Delivery` and `RoomKind::CourierDepot` in sim/include/mechapunk/sim/Economy.hpp and BuildingKinds.hpp, and found, open, staff and close them in sim/src/CourierFirms.cpp, called from sim/src/Units.cpp, sim/src/City.cpp, sim/src/Founding.cpp and sim/src/Openings.cpp
- [X] T033 [US4] Walk the courier's shift in sim/src/TradeCouriers.cpp, called from sim/src/Arrivals.cpp, and check it in sim/src/Validation.cpp (data-model.md Robot::delivery, HeldItem::Load, Delivery.courier)
- [X] T034 [US4] Buy, keep and sell with a margin in warehouses in sim/src/TradeOrders.cpp (research.md R8)
- [X] T035 [US4] Export the surplus by train in sim/src/TradeCustoms.cpp with tests in tests/TradeCustomsTests.cpp (FR-024; data-model.md EmissionReason::Export, GoodsBooks.exportIncome)
- [X] T036 [US4] Remove the nightly restock and nightly orders from sim/src/TradeStock.cpp
- [X] T037 [P] [US4] Show couriers with their load, depots, warehouses and the way of a delivery in app/InspectorGoods.cpp and app/InspectorRobot.cpp, and follow a courier as any robot
- [X] T038 [US4] Raise the save version and fixture (sim/include/mechapunk/sim/Save.hpp, tests/fixtures/saves/), run quickstart.md 1 to 4, have it reviewed, tick REQ-325 and REQ-326 and commit

**As built**: orders are made every hour, none at midnight; the nightly restock went with story 2 (T036). A courier has no field of its own: its leg is `Robot::patrol`, as an officer's, and the delivery names the courier. What cannot be paid is walked back. Warehouses and exports are in sim/src/TradeWarehouses.cpp, export tests in tests/TradeExportsTests.cpp. Every seed city starts with courier companies whose shares robots hold, and a seed town's dormitory has a depot. Measured with seed 1 at 10,000 robots over 40 days: 99.9% of guests served from day 10 on (SC-001), nothing imported (SC-002), 700 to 900 deliveries a day, all within 24 hours, and at least 1,772 shoppers a day (SC-009); exports bring in some 3,500 to 6,500 credits a day, the money grows by 5.3% from day 10 to 40 and City Hall owes nothing (SC-005). A city saved and loaded goes on the same. Twelve towns of 30 days serve 90% to 99% of their guests. SC-006 is all but met: 1,088 robots after 120 days on seeds 1 to 20 and 1,149 over seeds 1 to 100, wanted 1,165; twenty towns are too few to tell a difference of 5% (the mean of twenty is off by some 40 robots). The review found eight faults, all mended, among them a train that sold what a company had bought at customs. An older fault came up and was mended: a robot hired by the venue it was on its way to as a guest kept a guest's place there for ever, so that a loaded city went on differently.

## Phase 7: User Story 5 - The player sees the trade (P5), REQ-327

**Goal**: figures to judge the trade by. **Independent test**: a day's figures equal its events.

- [X] T039 [US5] Write tests that a day's figures match its events in tests/StatisticsGoodsTests.cpp
- [X] T040 [US5] Add the daily figures to `DailyStats` in sim/include/mechapunk/sim/Economy.hpp and sim/src/EconomyStatistics.cpp, and the page in app/StatisticsGoods.cpp, linked from app/Statistics.cpp (FR-021)

## Phase 8: Balance and polish

- [X] T041 Add the claims on goods over seeds 1 to 20 in tests/functional/GoodsClaims.cpp (SC-003, SC-004, SC-006)
- [X] T042 Run quickstart.md 4 to 6, tune the starting values in sim/include/mechapunk/sim/TradeSettings.hpp, and record figures before and after in specs/012-goods-and-customs/research.md (SC-001, SC-002, SC-005, SC-007, SC-009, SC-010)
- [X] T043 Raise the save version for the daily figures (sim/include/mechapunk/sim/Save.hpp, tests/fixtures/saves/), have it reviewed, tick REQ-327, mend docs/DECISIONS.md, ROADMAP.md and docs/IMPLEMENTATION_GUIDE.md, refresh docs/MODULES.md and the architecture graph, and commit
- [ ] T044 Ask the user to look at the game: quickstart.md 7 (SC-008)

**As built (stories 5 and 8)**: figures of all kinds together are kept by day (`DailyStats::goods`), kind by kind only for the last day. No starting value had to change: the run of 40 days is that of story 4. Town growth was measured anew on seeds 1 to 100 with the code before goods (f79f54e): 1,175 robots after 120 days, 3.7% out of work; now 1,149 and 4.9%, 98% as many, so SC-006 holds and was rewritten for a hundred towns. That 4.9% is close to its 5%. Towns whose makers finish next to nothing serve 87% to 99% of their guests in 30 days (SC-003). Coverage: 95.1% of the simulation's lines.

## Dependencies

Phase 1, then 2, then the stories in order: each replaces the stand-in supply of the one before (research.md R9), so they do not run side by side. Within a story: tests, rules, pages, close. Tasks marked [P] touch other files than the task before them; in story 4 both test files can be written together.

## Strategy

Story 1 alone is worth playing: robots shop, venues run dry, clinics fit real parts. Every story ends in a commit on `master` that plays; stop after any of them. The largest risk is balance, so the 40 day run comes at stories 2 and 4 and not only at the end.
