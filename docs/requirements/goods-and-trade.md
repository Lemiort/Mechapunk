# Goods and trade

Things are made, brought in, carried, sold, used up and broken. Robots shop for their homes, venues serve what they have, clinics fit real parts.

REQ coverage: REQ-322 (implemented), REQ-323..REQ-327 (open).

What and why: the city's items (REQ-102..REQ-108) stood in rooms and nothing used them. The user asked on 2026-12-30 for customs in City Hall, for makers and for couriers. The spec, the plan, the numbers and the reasons are in `specs/012-goods-and-customs/`. It carries out the plan REQ-263 asked for; dropped body parts and clothes stay with REQ-263.

## Implemented rules

- REQ-322 | Goods are used up and bought. A diner serves a meal on a plate, a bar a drink out of a bottle in a cup; plates and cups wear and break. A guest who finds nothing to serve pays nothing and gets `outOfStockPercent` of the visit's gain. A home without snacks, coolant or a battery draws its robots to shops, where they buy what the home lacks and they can pay; they carry it home and use it there. A shift wears the workplace's tool. A clinic fits a hand, legs or a torso it has, in the robot's own style, and a black market sells the hands and legs of scrapped robots; without the part the robot goes without. Every night the rooms fill up again out of nothing, until makers and customs replace that. The books of a day account for every item that came and went, and the pages of rooms and robots list what is there | sim/src/TradeRules.hpp, sim/src/TradeStock.cpp, sim/src/TradeUse.cpp, sim/src/TradeParts.cpp, sim/src/ValidationTrade.cpp, app/InspectorGoods.cpp, app/GoodsLists.cpp; tests/TradeStockTests.cpp, tests/TradeUseTests.cpp, tests/GoodsListsTests.cpp

## Open and paused steps

#### REQ-323 (Open): Customs in City Hall

- A counter of City Hall sells goods from abroad to robots and companies for the price and a fee. The price leaves the city, the fee is City Hall's. Tasks T017 to T023.

#### REQ-324 (Open): Factories make goods

- Smelting Bays, Assembly Cells and Production Lines make what the city is shortest of, body parts too, by the hours worked. No knives, pipes or pistols. Tasks T024 to T028.

#### REQ-325 (Open): Couriers and warehouses

- Courier companies with depots carry goods on foot from maker to warehouse to buyer. Tasks T029 to T034, T036 to T038.

#### REQ-326 (Open): Exports

- Intercity trains take the surplus, and its price comes into the city. Task T035.

#### REQ-327 (Open): The trade in figures

- Daily figures for goods made, imported, exported, used and broken. Tasks T039 to T043.
