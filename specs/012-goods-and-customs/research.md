# Research: Goods Made, Imported and Delivered

## R1. What stands today (code of 2026-12-30, save version 96)

- `StockCity` stocks a new city once; nothing uses, moves or makes items. A visit's price buys an effect only.
- Clinics and black markets fit parts from nowhere (`World::TendBody`). The worn item of the lost part stays, because a load wants one part in every slot and one style (REQ-279).
- Buyers pay a share of revenue into the supply market (`PaySupplies`), shared at midnight among industry by its wages (`Settlement.cpp`).
- An officer on shift walks out and back while staying at work (`Robot::patrol`, `BehaviourPatrols.cpp`).
- City Hall opens police stations in empty units (`World::OpenUnit`).
- Seed 1, 10000 robots, 3 days, visits on day 3: 3501 bars, 1899 diners, 2104 clinics, 1413 black markets, **2 shops in all three days**. Supplies 340,219 to 484,335 credits a day.

## R2. Robots must want to shop

- **Decision**: a home has targets for snacks, coolant, a battery, plates and cups; what is missing adds to a shop's appeal in the choice of an outing (`Outings.cpp`). At home a snack gives fun, coolant condition, a battery charge.
- **Rationale**: with 2 visits in 3 days, full shelves would distribute nothing.
- **Alternatives**: a fixed shopping day (robots in step, shops empty between); goods delivered home (no walk to a shop, against the user's words).

## R3. How much flows (estimate, to be measured in T001 and T042)

10000 robots: 1,900 meals, 700 bottles, and with a purchase of 4 units every 3 days some 13,000 units from shops: about 16,000 units a day, well under 100,000 credits, so goods fit into what is paid for supplies. At 40 units a load and two legs (maker to warehouse to buyer) that is 800 trips a day; at 7 minutes a walk and 12 to 15 trips a shift, about 60 couriers.

**Measured before story 1** (seed 1, 10000 robots, days 1 to 10): 3,500 to 3,800 guests a day in 47 bars, 1,900 to 2,160 in 47 diners, 2,000 to 2,450 in 46 clinics, about 1,400 in 47 black markets, and 0 to 5 in 45 shops. No part was lost or fitted and no torso exchanged in days 8 to 10. Workers: 1,104 in Smelting Bays, 727 in Assembly Cells, 290 on Production Lines, 156 at Pallet Racks. 169,000 items.

**Measured with story 1** (same city, days 10 to 12): 2,850 to 2,950 visits to shops a day, of which 2,350 to 2,400 bought 7,100 to 7,500 units; 8,800 to 8,900 guests served and 11 to 23 not; 9,800 to 9,950 units used and about 50 broken. 1,530 minutes a second, 54 MB. Shelves of 20 of a kind were empty by noon, so a shop has 100. An urge of 400 or 700 instead of 200 sold a sixth more at most: supply, not the wish, sets the number.

## R4. Money

- **Decision**: a buyer pays the seller on arrival, through `Pay`. The amount is remembered on the buyer (`Organization::goodsPaid`) and taken off its next payments to the supply market. What is left there stands for raw materials and services.
- Imports: the price is destroyed and exports' price created through `World::ChangeMoney` with new reasons `Import` and `Export`; the fee goes to City Hall through `Pay`.
- **Rationale**: nobody pays twice, `ValidateEconomy` holds unchanged, and makers earn by what they make instead of by the wages they pay.
- **Alternatives**: drop the supply market (offices and data farms would lose their income); keep the import price in City Hall (refused by the user).

## R5. Items at run time

- **Decision**: new items go at the end of `WorldState::items`, whose ids only grow; an item used up gets count 0 and is swept out at midnight. The index by room is kept up to date in place, not rebuilt.
- **Rationale**: a city holds 169,079 items (REQ-279); an erase in the middle costs too much a thousand times a day.
- Stacks of the same kind, material, quality and owner in one room merge. The maker and time of a stack are those of its latest batch.

## R6. Who makes what

- **Decision**: workspaces whose name begins with Smelting Bay, Assembly Cell or Production Line make goods, as `StockCity` already tells trades apart. Each works at one batch, chosen as the kind with the lowest stock against target in the city; ties go to the lower kind and style. Work done is the minutes robots spent in the room. Quality follows the job level of the last worker by a fixed table and (item id) % n, so no random draw moves.
- **Alternatives**: a trade per kind of workplace (the user sees no difference between them).

## R7. Couriers

- **Decision**: `Sector::Delivery`, `RoomKind::CourierDepot`, opened in empty units like police stations but owned by a firm that a robot founds or that has money to spare. The city starts with one depot per 2,500 robots, at least one. Places follow the population (one per 160 robots, at least 2). A courier on shift takes the oldest waiting delivery of the emptiest buyer that it can finish before its shift ends; `Robot::delivery` names it.
- Goods under way are `Held` by the courier; `HeldItem::Load` fills both hands.
- **Alternatives**: warehouse workers carry (the user wants a profession); trucks (no road vehicles).

## R8. Warehouses

- **Decision**: a warehouse's owner buys from makers and sells on with a margin (a setting); room follows its pallet racks. Between rooms of one owner no money moves. Without a warehouse makers sell straight to buyers.

## R9. Every step leaves a working game

Each story is a commit on `master`. Until couriers exist, use would empty the city, so story 1 brings a nightly restock out of nothing, story 2 turns it into nightly orders at customs, and story 4 removes it. FR-018 holds in full only from story 4 on.

## R10. Small files

`World.hpp` is part of modules at 24,804 and 24,621 of 25,000 tokens (2026-12-30). It gets three lines: the saved `Trade trade`, the rules object and a friend declaration. Rules live in the class `TradeRules` in new files. `money` (24,561), `items` (23,096), `stocking` (23,485) and `careers` (22,837) get calls only.

## R11. Customs in the hall

- **Decision**: one of the counters beside City Hall's grand stair becomes a room, `RoomKind::Customs`, staffed by the first clerks (REQ-305). Goods arrive and leave with the trains of `IntercityTrainAt`, which run whether or not newcomers come.
