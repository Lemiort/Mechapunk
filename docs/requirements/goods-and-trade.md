# Goods and trade

Things are made, brought in, carried, sold, used up and broken. Robots shop for their homes, venues serve what they have, clinics fit real parts.

REQ coverage: REQ-322..REQ-324 (implemented), REQ-325..REQ-327 (open).

What and why: the city's items (REQ-102..REQ-108) stood in rooms and nothing used them. The user asked on 2026-12-30 for customs in City Hall, for makers and for couriers. The spec, the plan, the numbers and the reasons are in `specs/012-goods-and-customs/`. It carries out the plan REQ-263 asked for; dropped body parts and clothes stay with REQ-263.

## Implemented rules

- REQ-322 | Goods are used up and bought. A diner serves a meal on a plate, a bar a drink out of a bottle in a cup; plates and cups wear and break. A guest who finds nothing to serve pays nothing and gets `outOfStockPercent` of the visit's gain. A home without snacks, coolant or a battery draws its robots to shops, where they buy what the home lacks and they can pay; they carry it home and use it there. A shift wears the workplace's tool. A clinic fits a hand, legs or a torso it has, in the robot's own style, and a black market sells the hands and legs of scrapped robots; without the part the robot goes without. A new city starts stocked; after that nothing comes out of nothing (REQ-323). The books of a day account for every item that came and went, and the pages of rooms and robots list what is there | sim/src/TradeRules.hpp, sim/src/TradeStock.cpp, sim/src/TradeUse.cpp, sim/src/TradeParts.cpp, sim/src/ValidationTrade.cpp, app/InspectorGoods.cpp, app/GoodsLists.cpp; tests/TradeStockTests.cpp, tests/TradeUseTests.cpp, tests/GoodsListsTests.cpp
- REQ-323 | Customs in City Hall. The first counters by the entrance are customs, staffed by City Hall's first clerks and open in their hours (8:00 to 16:00) while one is there. It sells goods from abroad for their price and a fee of `customs.feePercent`, rounded up: the price leaves the city (`EmissionReason::Import`), the fee is City Hall's. Its shelf is filled by the intercity trains, `customs.unitsPerTrain` of each kind a train and a tenth of that in body parts, up to a day's trains; no weapons but the batons of the police. A robot goes there for what its home lacks and no shop has, if it can pay. The owners of shops, venues, clinics and workplaces order there every hour it is open what their rooms lack and the city does not make (REQ-324), as far as their money goes; nobody borrows for it. What a sold, served or broken thing costs anew is set aside (`Organization::goodsFund`) before wages can take it, and goods bought stand for as much of the owner's payments for supplies (`goodsPaid`). A city without a City Hall orders at the same price and without a shelf. Its page shows what is left, what it costs and the fee | sim/src/TradeCustoms.cpp, sim/src/TradeRules.hpp, sim/include/mechapunk/sim/TradeSettings.hpp, sim/src/CityCentre.cpp, sim/src/CivicOffices.cpp, sim/src/Outings.cpp, sim/src/Money.cpp, app/InspectorGoods.cpp, app/GoodsLists.cpp; tests/TradeCustomsTests.cpp, tests/GoodsListsTests.cpp, tests/TradeStockTests.cpp
- REQ-324 | Factories make goods. The rooms of foundries (Smelting Bay), assembly lines (Assembly Cell) and factories (Production Line) make plates, cups, bottles, meals, snacks, coolant, batteries, tools, batons and the body parts clinics fit, in every style; no knives, pipes, pistols or clothes. On every hour each robot on shift there adds an hour of work, an hour begun counting whole; a unit takes `WorkOf` minutes, scaled by `goods.workPercent`. A maker works at one batch of `goods.batchUnits` (a tenth of what does not stack): the good the city's rooms and makers have least of against what the rooms want. It begins none that its storage (`goods.makerStorage`) has no room for. Better hands make more fine and superior things. A thing keeps the room that made it and when; a stack those of the last one added. Owners order every hour of the day from the makers first, at the price of the thing and without a fee, paid to the maker's owner, and nothing between rooms of one owner; what makers have not comes from customs. A maker keeps its own tools. Until couriers come (REQ-325) the goods are there at once. A maker's page shows its batch and what it made today, the lists of goods who made them | sim/src/TradeMaking.cpp, sim/src/TradeCustoms.cpp, sim/src/TradeRules.hpp, sim/include/mechapunk/sim/TradeSettings.hpp, sim/src/ValidationTrade.cpp, app/InspectorGoods.cpp, app/GoodsLists.cpp; tests/TradeMakingTests.cpp, tests/GoodsListsTests.cpp

## Open and paused steps

#### REQ-325 (Open): Couriers and warehouses

- Courier companies with depots carry goods on foot from maker to warehouse to buyer. Tasks T029 to T034, T036 to T038.

#### REQ-326 (Open): Exports

- Intercity trains take the surplus, and its price comes into the city. Task T035.

#### REQ-327 (Open): The trade in figures

- Daily figures for goods made, imported, exported, used and broken. Tasks T039 to T043.
