#pragma once

// The settings of goods: part of `SimSettings` (Settings.hpp), in a file of
// their own to keep that one small.
// REQ-322

#include <cstdint>

namespace mechapunk::sim {

// What a venue stocks and what a home owns (task P, step P2). These are the
// targets of the nightly restock: a venue stocks up to its target times the
// share of today's supplies its owner could pay, a home its plates and cups
// per sleeper. Goods run out by use (TradeUse.cpp).
// REQ-104
// REQ-322
struct ItemSettings {
    // Cups and bottles a bar stocks per seat; one opened bottle pours
    // `drinksPerBottle` drinks before the next is opened.
    std::int64_t cupsPerSeat{1};
    std::int64_t bottlesPerSeat{2};
    std::int64_t drinksPerBottle{5};

    // Plates and meals a diner or noodle bar stocks per seat: enough meals for
    // the days a small town's customs has no clerk (REQ-323).
    std::int64_t platesPerSeat{1};
    std::int64_t mealsPerSeat{9};

    // Of each kind a shop stocks on every `kShelvesPerStock` shelves it has, and
    // on fewer: snacks, coolant, plates and cups; of batteries a tenth.
    // REQ-335
    std::int64_t shopGoods{100};

    // Plates and cups per sleeper of an apartment, owned by the apartment's
    // owner.
    std::int64_t homePlates{2};
    std::int64_t homeCups{2};

    // Every `fineEvery`-th item, counted by its id, is stocked fine instead
    // of plain.
    std::int64_t fineEvery{10};

    // What a home wants for each sleeper besides, bought in shops; an office
    // the same and cups for each place. REQ-339
    std::int64_t homeSnacks{3};
    std::int64_t homeCoolant{2};
    std::int64_t homeBatteries{1};

    // Of each hand, legs and torso in each style, what a treatment ward keeps,
    // and a clinic in reserve.
    std::int64_t partsPerWard{1};
    std::int64_t partsPerClinic{1};

    // What a visit does for a guest who found nothing left, in percent.
    std::int64_t outOfStockPercent{50};

    // How much a home that lacks everything of a kind adds to a shop's appeal.
    std::int64_t shoppingUrge{200};

    // What a shop asks for goods, in percent of their price.
    std::int64_t shopPercent{150};

    // A robot coming home uses a snack, coolant or its battery when its fun,
    // condition or charge is below this, and gains so much by it.
    std::int64_t homeUseNeed{800};
    std::int64_t snackFun{60};
    std::int64_t coolantCondition{60};
    std::int64_t batteryCharge{150};

    bool operator==(const ItemSettings&) const = default;
};

// Customs in City Hall: goods from abroad.
// REQ-323
struct CustomsSettings {
    // City Hall's fee on an import, in percent of its price.
    std::int64_t feePercent{20};
    // What an intercity train brings of each kind; of body parts a tenth.
    // The shelf holds what a day's trains bring.
    std::int64_t unitsPerTrain{400};
    // What a train pays for the city's surplus, in percent of its price, and
    // the robots of the city for each unit it takes; what does not stack
    // counts ten.
    // REQ-326
    std::int64_t exportPricePercent{80};
    std::int64_t exportRobotsPerUnit{25};

    bool operator==(const CustomsSettings&) const = default;
};

// What foundries, assembly lines and factories make.
// REQ-324
struct GoodsSettings {
    // Scales the minutes of work every kind takes (`WorkOf`).
    std::int64_t workPercent{100};
    // Units a maker makes before it may change over; of body parts, tools and
    // batteries a tenth.
    std::int64_t batchUnits{40};
    // Units a maker has room for, for every `makerStoragePlaces` places it has or
    // part of them, beside its own tools; a body part, tool or battery takes the
    // room of ten.
    std::int64_t makerStorage{200};
    std::int64_t makerStoragePlaces{10};

    // Racks each robot of a warehouse looks after, and the units of space it
    // sends out in a day.
    // REQ-330
    std::int64_t racksPerWorker{4};
    std::int64_t warehouseUnitsPerWorker{300};
    // What a warehouse asks above what it pays, in percent.
    std::int64_t warehouseMarginPercent{20};
    // For how many days of the city's use the warehouses keep goods, as far as
    // their racks go; what is above twice that is sold abroad.
    std::int64_t warehouseDays{7};
    // Nights in the red after which a warehouse closes.
    std::int64_t warehouseCloseNights{21};
    // Nights a new one has to fill its racks before it is judged, and nights a
    // closing one has to sell what it holds.
    std::int64_t warehouseFirstNights{14};
    std::int64_t warehouseLastNights{30};
    // Days the averages of its profit and of the trade past the warehouses run
    // over.
    std::int64_t warehouseAverageDays{7};
    // Of that trade, what a new warehouse counts on, in percent, and the days of
    // it whose goods it buys at first.
    std::int64_t warehouseTradePercent{75};
    std::int64_t warehouseStartDays{2};
    // What a new city expects before it has traded: the units of space 100
    // robots use in a day, and the price of 100 units. Measured in cities of
    // 10,000 robots.
    std::int64_t unitsPer100Robots{110};
    std::int64_t pricePer100Units{350};
    // Of what a room should have, in percent: at this much it orders more.
    std::int64_t reorderPercent{50};

    bool operator==(const GoodsSettings&) const = default;
};

// Courier companies.
// REQ-325
struct DeliverySettings {
    // Units a courier carries; what does not stack counts ten.
    std::int64_t loadUnits{40};
    // What a delivery costs the buyer at first. Every night it moves by one
    // toward what the couriers cost, from a quarter to four times this.
    std::int64_t fee{8};
    // Robots of the city for each courier's place and for each depot.
    std::int64_t robotsPerCourier{160};
    std::int64_t robotsPerDepot{2500};
    // Deliveries a day for each of its couriers at which a depot takes on more.
    std::int64_t tripsForMore{8};
    // A delivery that waited longer than this is late. After two nights with a
    // quarter of those that wait late, another depot opens.
    std::int64_t lateHours{24};
    // Minutes to load or unload.
    std::int64_t handlingMinutes{3};

    bool operator==(const DeliverySettings&) const = default;
};

}  // namespace mechapunk::sim
