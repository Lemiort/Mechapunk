// The rules on goods a loaded world keeps (specs/012-goods-and-customs/,
// data-model.md).
// REQ-322

#include <algorithm>
#include <expected>
#include <format>
#include <string>
#include <unordered_set>

#include "WorldInternal.hpp"
#include "mechapunk/sim/Trade.hpp"

namespace mechapunk::sim {

std::expected<void, std::string> ValidateTrade(const WorldState& state) {
    const auto fail = [](std::string message) { return std::unexpected(std::move(message)); };
    for (const GoodsBooks* books : {&state.trade.today, &state.trade.yesterday}) {
        for (const GoodsCount& count : books->kinds) {
            if (std::min({count.brought, count.made, count.imported, count.delivered, count.exported, count.sold, count.used, count.broken, count.scrapped,
                          count.writtenOff}) < 0) {
                return fail("The goods of a day hold a negative count");
            }
        }
        if (std::min({books->guestsServed, books->guestsUnserved, books->shoppers, books->importers, books->importCost,
                      books->customsFees, books->makerIncome, books->deliveries, books->deliveriesInTime, books->courierFees,
                      books->exportIncome}) < 0) {
            return fail("The guests or imports of a day hold a negative count");
        }
    }
    if (std::ranges::any_of(state.trade.stock, [](std::int64_t count) { return count < 0; })) {
        return fail("The stock of a day is negative");
    }
    // REQ-327
    for (std::size_t kind = 0; kind != kItemKindCount; ++kind) {
        if (state.trade.ready.at(kind) < 0 || state.trade.ready.at(kind) > state.trade.wanted.at(kind)) {
            return fail("The rooms have more of what they want than they want");
        }
    }
    for (const DailyStats& day : state.history) {
        const GoodsDay& goods = day.goods;
        const GoodsCount& all = goods.all;
        if (std::min({all.brought, all.made, all.imported, all.delivered, all.exported, all.sold, all.used, all.broken, all.scrapped,
                      all.writtenOff, goods.stock, goods.guestsServed, goods.guestsUnserved, goods.shoppers, goods.importers,
                      goods.importCost, goods.customsFees, goods.exportIncome, goods.makerIncome, goods.deliveries,
                      goods.deliveriesInTime, goods.courierFees}) < 0) {
            return fail(std::format("The goods of day {} hold a negative count", day.day));
        }
    }
    // REQ-323
    if (std::ranges::any_of(state.trade.customs, [](std::int64_t count) { return count < 0; })) {
        return fail("Customs has less than nothing to sell");
    }
    if (std::ranges::any_of(state.economy.organizations, [](const Organization& each) { return std::min(each.goodsPaid, each.goodsFund) < 0; })) {
        return fail("An organization paid less than nothing for goods");
    }
    std::unordered_set<std::uint64_t> rooms;
    std::unordered_set<std::uint64_t> makers;
    for (const Building& building : state.city.buildings) {
        for (const Room& room : building.rooms) {
            rooms.insert(room.id.value);
            if (MakesGoods(room)) {
                makers.insert(room.id.value);
            }
        }
    }
    // REQ-324
    const Batch* before = nullptr;
    for (const Batch& batch : state.trade.batches) {
        if (!makers.contains(batch.room.value) || (before != nullptr && before->room >= batch.room)) {
            return fail(std::format("A batch lies in room {}, which makes nothing or has two", batch.room.value));
        }
        if (batch.units < 0 || batch.minutesDone < 0 || batch.madeToday < 0 || (batch.units > 0 && WorkOf(batch.kind) == 0)) {
            return fail(std::format("The batch in room {} cannot be made", batch.room.value));
        }
        before = &batch;
    }
    // REQ-330
    if (std::ranges::adjacent_find(state.trade.warehouses, std::ranges::greater_equal{}, &WarehouseBooks::building) != state.trade.warehouses.end()) {
        return fail("The books of the warehouses are out of order");
    }
    if (std::min({state.trade.missedUnits, state.trade.missedIncome, state.trade.missedUnitsAverage, state.trade.missedIncomeAverage,
                  state.trade.warehouseNights}) < 0) {
        return fail("The city bought less than nothing past its warehouses");
    }
    // REQ-325
    if (state.trade.courierFee < 0 || state.trade.lateNights < 0) {
        return fail("A delivery costs less than nothing");
    }
    std::uint64_t last = 0;
    for (const Delivery& each : state.trade.deliveries) {
        if (each.id.value <= last || each.id.value >= state.trade.nextDelivery || each.orderedAt > state.tick) {
            return fail(std::format("Delivery {} is out of order", each.id.value));
        }
        last = each.id.value;
        if (each.count <= 0 || each.price < 0 || each.from == each.to || WorkOf(each.kind) == 0) {
            return fail(std::format("Delivery {} is of nothing", each.id.value));
        }
        const bool carried = each.state == DeliveryState::Carrying;
        // What is carried may have lost the room it came from.
        if (!rooms.contains(each.to.value) || (!carried && !rooms.contains(each.from.value))) {
            return fail(std::format("Delivery {} is for a room that does not exist", each.id.value));
        }
        const auto courier = std::ranges::lower_bound(state.robots, each.courier, {}, &Robot::id);
        const bool taken = courier != state.robots.end() && courier->id == each.courier;
        if (each.state == DeliveryState::Waiting ? each.courier.IsValid() : !taken || !courier->patrol.IsValid()) {
            return fail(std::format("Delivery {} has no courier, or one it does not wait for", each.id.value));
        }
        if (carried) {
            std::int64_t held = 0;
            for (const Item& item : state.items) {
                held += item.place == ItemPlace::Held && item.where == each.courier && item.kind == each.kind && item.design == each.design ? item.count : 0;
            }
            if (held < each.count) {
                return fail(std::format("Delivery {} is not in its courier's hands", each.id.value));
            }
        }
    }
    for (const Item& item : state.items) {
        if (item.count == 0) {
            continue;  // Gone, until midnight sweeps it out.
        }
        if (item.madeAt > state.tick) {
            return fail(std::format("Item {} is from the future", item.id.value));
        }
        if (item.place == ItemPlace::Room && !rooms.contains(item.where.value)) {
            return fail(std::format("Item {} lies in room {}, which does not exist", item.id.value, item.where.value));
        }
        if (item.place == ItemPlace::Held) {
            const auto robot = std::ranges::lower_bound(state.robots, item.where, {}, &Robot::id);
            if (robot == state.robots.end() || robot->id != item.where) {
                return fail(std::format("Item {} is held by {}, which is no robot", item.id.value, item.where.value));
            }
        }
    }
    for (const Robot& robot : state.robots) {
        if (robot.unserved && robot.activity != RobotActivity::Visiting) {
            return fail(std::format("Robot '{}' was not served but visits nothing", robot.name));
        }
    }
    return {};
}

}  // namespace mechapunk::sim
