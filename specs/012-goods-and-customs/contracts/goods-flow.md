# Contract: The Flow of Goods

What simulation, saves, pages and tests agree on. Fields and settings: [data-model.md](../data-model.md).

## Who may create and remove items

| Event | Books | Who |
|---|---|---|
| batch finished | `made` | the maker owns it, it lies in its workspace |
| train arrives | `imported` | when bought: customs' shelf is the outside world, not the city's stock |
| newcomer | `brought` | plates and cups at home, its worn parts and clothes |
| eaten, drunk, used up | `used` | |
| condition reaches 0 | `broken` | |
| export train leaves | `exported` | |
| robot scrapped | `scrapped` | but hands and legs it still has go to a black market |
| no place left | `writtenOff` | |

Nothing else may add or remove an item. A test counts it every night.

## A purchase at customs

1. The buyer can pay price + fee from its own money (a robot: pocket, then savings); otherwise nothing happens.
2. Price: destroyed, reason `Import`. Fee: `price * feePercent / 100`, rounded up, paid to City Hall as revenue.
3. A robot carries it off; for a company a delivery from customs is made.

**As built in story 2**: a company orders on every hour customs is open with a clerk at the counter, and until couriers come the goods are in its room at once. All prices of an hour's orders leave the city in one emission by City Hall's account.

## A delivery

1. Every hour, and at midnight, rooms below target order. The emptiest first (stock against target), ties by room id.
2. The source: the nearest warehouse with the goods, else the nearest maker, else customs. Ties by room id.
3. A courier at its depot takes the first it can finish before its shift ends, walks depot - seller - buyer, then takes the next or goes back.
4. On unloading the buyer pays the seller the price and the courier company the fee. If it cannot pay both, the goods go back to the seller's stock.
5. A courier always finishes what it carries, after its shift if need be.

**As built in story 4**: orders are made on the hour only, by rooms at half of their target or less. An offer the buyer cannot pay for is passed over for the next nearest. Goods bought at customs are paid there at once and wait at the counter in the buyer's name; the train does not take them. In step 4 the courier walks the goods back. Exports go last: a courier takes one when no order of the city fits.

## The order of a night

At the very end, after `ReviewConstruction`, so rooms opened or taken down that night count: sweep items of count 0, close the day's books, choose batches, make orders, review depots. All loops go by id.

## The order of a minute

`TradeRules::Minute` runs before robots act: trains at customs first, then on the hour orders. On the hour the makers' work comes before the orders (as built in story 3; not at shift ends).
