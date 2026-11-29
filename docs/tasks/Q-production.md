# Task Q: production and hauling (items, phase 2) - DRAFT

Status: **draft, planned on 2026-11-29 as an outline. Do not dispatch.** It
is re-planned with a strong model once task P is done, because its numbers
depend on what P's 40-day runs show (stock levels, breakage, prices). The
re-plan turns each step below into the usual form (**Module**, **Depends
on**, **Save change**, **Open**, **Do**, **Tests**, **Check**) and runs the
dry-run check on it.

## What and why

After task P items exist, are owned, used, worn and broken, but they come
from nowhere: a night's restock conjures them out of the supplies the owner
already paid into the abstract supply market (`World::PaySupplies`). Phase 2
makes the city produce them, the way Dwarf Fortress's workshops do, and move
them, the way its haulers do:

- **Materials** as stacks: scrap, steel billets, copper wire, polymer and raw
  synthfood. The city imports the raw ones through the supply market, which
  shrinks to that role.
- **Recipes**, a table by workplace kind (`kWorkplaceTypes` in
  `sim/src/CityInternal.hpp`): a foundry turns scrap into billets and billets
  into wrenches, welders, knives, pipes, pistols and steel plates; an
  assembly line turns copper wire and polymer into batteries and scanners; a
  noodle bar's kitchen turns raw synthfood into meals; a repair shop mends
  tools and weapons. A shift makes a number of items by the workers present
  and their tools (task P's tools matter twice).
- **Skill and quality**: robots gain a skill per craft by practice (saved), and
  a made item's quality comes from its maker's skill, picked without a
  random draw (by the item id), as task P's design requires. The maker and
  the date go into the item (`Item::maker`, `Item::madeAt`, already saved by P).
  A masterwork enters the chronicle.
- **Trade between organizations**: a venue's nightly restock becomes an
  order to a maker, paid with `Pay` between the two organizations at a price
  per kind that follows stock, as venue prices follow demand
  (`Units.cpp`'s `SetPrices` is the model). Money still adds up (rule 2).
- **Hauling**: a courier is a staff role at workplaces and venues; deliveries
  are walks of task O carrying a crate (a new container kind) in both hands,
  so goods are in transit, can be late, and can be robbed (task P's theft).
- **Detail pages**: an item's history (maker, owners), a workplace's
  production by day, a robot's skills; statistics of production and trade.

## Outline of steps (to be cut into real steps)

1. Materials and the recipe table, as data (module items).
2. Workers make items during their shift (new module `production`).
3. Skills: saved per robot, grown by practice; quality from skill (careers).
4. Orders and prices between organizations; restock becomes buying
   (money, units).
5. Couriers and crates: deliveries as booked routes (careers, walks).
6. The supply market imports raw materials only; the 40-day economy check
   (settlement).
7. Masterworks and item histories in the chronicle (chronicle).
8. Pages and statistics: a workplace's output, a robot's skills, an item's
   history, production and trade by day (item-lists, inspector, statistics).

## Decisions so far (the user, 2026-11-29)

1. Phase 2 comes after phase 1 (task P): production chains and hauling
   replace the abstract supply market.
