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

    // Of each kind a shop stocks: snacks, coolant, plates and cups; of
    // batteries a tenth.
    std::int64_t shopGoods{100};

    // Plates and cups per sleeper of an apartment, owned by the apartment's
    // owner.
    std::int64_t homePlates{2};
    std::int64_t homeCups{2};

    // Every `fineEvery`-th item, counted by its id, is stocked fine instead
    // of plain.
    std::int64_t fineEvery{10};

    // What a home wants for each sleeper besides, bought in shops.
    std::int64_t homeSnacks{3};
    std::int64_t homeCoolant{2};
    std::int64_t homeBatteries{1};

    // Of each hand, legs and torso in each style, what a clinic keeps.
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
    // Units a maker has room for beside its own tools; a body part, tool or
    // battery takes the room of ten.
    std::int64_t makerStorage{200};

    bool operator==(const GoodsSettings&) const = default;
};

}  // namespace mechapunk::sim
