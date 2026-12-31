# Data Model: Goods Made, Imported and Delivered

**As built in story 1**: `Trade` holds `today`, `yesterday` and `stock` (the counts of last midnight, per item kind); batches, deliveries, their ids and the settings groups `goods`, `customs` and `delivery` come with the stories that use them. An item of count 0 may be saved: it lies nowhere, loads skip it, and midnight sweeps it out. The books have `restocked` until story 4, and are kept per item kind, not per design. More settings of the group `items` are in `TradeSettings.hpp`.

**As built in story 2**: `Trade::customs` is the shelf, per item kind (body parts of all designs together); the books have `imported` in place of `restocked`, `importers`, `importCost` (fee included) and `customsFees`. `Organization::goodsFund` was added: the part of its credits kept to replace what it sold. `customs.exportUnitsPerTrain` and `exportPricePercent` come with story 4, `Export` too. `items.mealsPerSeat` is 9.

**As built in story 3**: `Batch` has `units` (0 between batches) and `madeToday` besides; the books have `made`, `delivered` (bought from makers) and `makerIncome`; `Item::maker` is the workspace's room, not its organization, and may be gone. A battery counts ten like tools and body parts. The warehouse settings of the group `goods` come with story 4.

**As built in story 4**: a Delivery has `kind`, `design` and `quality` in place of a Good, and `returned` when the goods go back; the counter is `Trade::nextDelivery`. `Trade` also saves `courierFee` (follows the couriers' costs) and `lateNights`; the books have `exported` per kind and `deliveries`, `deliveriesInTime`, `courierFees` and `exportIncome`. There is no `Robot::delivery`: the delivery names its courier, and `Robot::patrol` the room it walks to. `customs.exportRobotsPerUnit` (25: a train takes one unit for so many robots) replaces `exportUnitsPerTrain`, so that a small town does not live on exports; `goods.reorderPercent` (50) and `delivery.handlingMinutes` (3) were added; the couriers' wage and hours are constants, as other shifts' are.

**As built in story 5**: `DailyStats::goods` is a `GoodsDay`: all kinds together, the stock at the end of the day and the figures of guests, shoppers, deliveries and money. `Trade` saves `wanted` and `ready`, per item kind: what rooms but homes should have, and what of it was there last midnight.

Saved unless marked. Every change of a step raises the save version by one (now 96). Lists are sorted by id.

## Trade (`WorldState::trade`, new, `Trade.hpp`)

| Field | Meaning | Rule on load |
|---|---|---|
| `batches` | list of Batch, sorted by room | one a room at most |
| `deliveries` | list of Delivery, sorted by id | see Delivery |
| `deliveryIds` | the counter their ids come from | above every id |
| `today`, `yesterday` | GoodsBooks | not negative |

## Batch

| Field | Meaning | Rule |
|---|---|---|
| `room` | the maker's workspace | exists and makes goods |
| `good` | Good: item kind, and for a body part its design | in scope: no knife, pipe, pistol, bag, parcel, garment, head or arm |
| `minutesDone` | work done | 0 to the batch's need |

## Delivery

| Field | Meaning | Rule |
|---|---|---|
| `id`, `orderedAt` | | id unique, time not in the future |
| `good`, `count` | what and how much | count 1 to `delivery.loadUnits` |
| `from`, `to` | rooms | exist and differ |
| `seller`, `buyer` | organizations | open |
| `price` | for the goods, set at the order | not negative |
| `state` | Waiting, Collecting, Carrying | Waiting has no courier, the others one |
| `courier` | a robot | its `delivery` names this delivery |

States: Waiting -> Collecting (a courier takes it) -> Carrying (loaded) -> gone (delivered and paid). Collecting -> Waiting when the courier gives up. Carrying -> gone with the goods back at the seller when the buyer cannot pay, has closed, or the courier is scrapped. What waits is promised: a seller never sells the same units twice.

## GoodsBooks (per Good)

`made`, `imported`, `brought`, `used`, `broken`, `exported`, `scrapped`, `writtenOff`, `soldToRobots`; and in credits `importCost`, `exportIncome`, `customsFees`, `deliveryFees`; and `guestsServed`, `guestsUnserved`.

Balance: stock tonight = stock last night + made + imported + brought - used - broken - exported - scrapped - writtenOff.

## Changes to what exists

| Type | Change | Rule |
|---|---|---|
| `Item` | `maker` and `madeAt` are filled in | maker is empty or a workspace's organization, living or closed |
| `Item.count` | 0 only between use and midnight | swept at midnight |
| `Robot::delivery` | the delivery a courier has | on shift at a depot, and the delivery names the robot |
| `Robot::unserved` | the visit under way found nothing to serve | only while visiting |
| `HeldItem::Load` | a courier's goods | only with a delivery being carried |
| `Organization::goodsPaid` | paid for goods, not yet taken off supplies | not negative |
| `Sector::Delivery` | courier companies | |
| `RoomKind::CourierDepot`, `RoomKind::Customs` | | one Customs, in City Hall, if the city has a centre |
| `EmissionReason::Import`, `Export` | | import negative, export positive |

## Targets (not saved, worked out)

Diner: meals and plates; bar: bottles and cups; shop: snacks, coolant, plates, cups, batteries; clinic: scanners and each hand, legs and torso in each style; workplaces, site offices and police stations: a tool a seat; home: plates, cups, snacks, coolant and a battery a sleeper; warehouse: its share of the city's use of some days; customs: by train.

## Settings

| Name | Start | Range | |
|---|---|---|---|
| `items.homeSnacks`, `homeCoolant` | 3, 2 | 0-100 | a sleeper |
| `items.partsPerClinic` | 1 | 0-20 | of each part and style |
| `items.outOfStockPercent` | 50 | 0-100 | effect of an unserved visit |
| `items.shoppingUrge` | 200 | 0-1000 | appeal of a shop to an empty home |
| `customs.feePercent` | 20 | 0-500 | |
| `customs.unitsPerTrain` | 400 | 0-100000 | brought, of each kind; body parts a tenth |
| `customs.exportRobotsPerUnit` | 25 | 1-100000 | a train takes one unit for so many robots, all kinds |
| `customs.exportPricePercent` | 80 | 0-100 | |
| `goods.workPercent` | 100 | 1-10000 | scales every kind's minutes |
| `goods.batchUnits` | 40 | 1-1000 | body parts and tools a tenth |
| `goods.makerStorage` | 200 | 1-100000 | units a maker holds for every `makerStoragePlaces` places or part of them |
| `goods.makerStoragePlaces` | 10 | 1-1000 | see above |
| `goods.racksPerWorker` | 4 | see `Settings.cpp` | racks one robot minds; a rack holds 48 cartons (REQ-330) |
| `goods.warehouseUnitsPerWorker` | 300 | see `Settings.cpp` | units a robot sends out a day (REQ-330) |
| `goods.warehouseCloseNights` | 21 | 1-1000 | nights in the red until a warehouse closes (REQ-330) |
| `goods.warehouseFirstNights` | 14 | 0-1000 | nights before a new warehouse is judged (REQ-330) |
| `goods.warehouseLastNights` | 30 | 0-1000 | nights a closing one has to sell its stock (REQ-330) |
| `goods.warehouseAverageDays` | 7 | 1-100 | days its averages run over (REQ-330) |
| `goods.warehouseTradePercent` | 75 | 0-100 | of the trade past the warehouses, what a new one counts on (REQ-330) |
| `goods.warehouseStartDays` | 2 | 0-100 | days of trade whose goods it buys at first (REQ-330) |
| `goods.unitsPer100Robots` | 110 | 0-10000 | units of space 100 robots use a day, for a new city's warehouses (REQ-330) |
| `goods.pricePer100Units` | 350 | 0-10000 | what 100 of them cost (REQ-330) |
| `goods.warehouseMarginPercent` | 20 | 0-500 | |
| `goods.warehouseDays` | 7 | 0-100 | days of use kept; above twice that is surplus |
| `delivery.loadUnits` | 40 | 10-1000 | body parts and tools count ten |
| `delivery.fee` | 8 | 0-1000 | credits a delivery |
| `delivery.robotsPerCourier` | 160 | 1-100000 | |
| `delivery.robotsPerDepot` | 2500 | 1-100000 | at the start |
| `delivery.tripsForMore` | 8 | 1-1000 | deliveries a day for each courier at which a depot takes on more |
| `delivery.lateHours` | 24 | 1-240 | older than this for two nights opens a depot |
| `delivery.wage`, `startMinute`, `shiftMinutes` | 100, 420, 600 | as other shifts | |

Minutes of work a unit at 100%: snack 5, coolant 5, meal 8, plate 8, cup 8, bottle 10, wrench 60, baton 60, battery 90, welder 120, scanner 180, hand 240, legs 300, torso 480.
