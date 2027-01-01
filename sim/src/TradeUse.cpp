// How goods are used up: guests served, shopping, what a robot uses at home and
// the tools of a shift (specs/012-goods-and-customs/, FR-001 to FR-004, FR-022).

#include <algorithm>
#include <array>
#include <cstdint>
#include <utility>
#include <vector>

#include "TradeRules.hpp"
#include "mechapunk/sim/Venues.hpp"

namespace mechapunk::sim {

bool TradeRules::CanServe(const Room& venue) {
    switch (venue.kind) {
        case RoomKind::Bar:
            return Count(venue.id, {ItemKind::Bottle}) > 0 && Count(venue.id, {ItemKind::Cup}) > 0;
        case RoomKind::Diner:
            return Count(venue.id, {ItemKind::Meal}) > 0 && Count(venue.id, {ItemKind::Plate}) > 0;
        case RoomKind::Shop:
            return Count(venue.id, {ItemKind::Snack}) > 0 || Count(venue.id, {ItemKind::Coolant}) > 0;
        default: return true;
    }
}

bool TradeRules::Serve(const Room& venue) {
    if (venue.kind != RoomKind::Bar && venue.kind != RoomKind::Diner) {
        return true;
    }
    if (!CanServe(venue)) {
        ++state_.trade.today.guestsUnserved;
        return false;
    }
    ++state_.trade.today.guestsServed;
    if (venue.kind == RoomKind::Diner) {
        static_cast<void>(TakeOne(venue.id, {ItemKind::Meal}));
        ++Today(ItemKind::Meal).used;
        SetAside(venue.owner, {ItemKind::Meal});
        WearOne(venue.id, ItemKind::Plate);
        return true;
    }
    // The open bottle's charge is the drinks left in it.
    Item& bottles = *First(venue.id, {ItemKind::Bottle});
    if (bottles.charge <= 0) {
        bottles.charge = static_cast<std::int32_t>(state_.settings.items.drinksPerBottle);
    }
    if (--bottles.charge == 0) {
        ++Today(ItemKind::Bottle).used;
        SetAside(venue.owner, {ItemKind::Bottle});
        if (bottles.count > 1) {
            --bottles.count;
        } else {
            Remove(bottles);
        }
    }
    WearOne(venue.id, ItemKind::Cup);
    return true;
}

// What it carries home already is not bought again.
std::int64_t TradeRules::Lacking(const Robot& robot, const GoodTarget& target) {
    return std::max<std::int64_t>(0, target.count - Count(robot.apartment, target.good) - Count(robot.id, target.good));
}

std::vector<GoodTarget> TradeRules::Missing(const Robot& robot) {
    std::vector<GoodTarget> missing;
    if (const auto home = world_.rooms_.Find(robot.apartment)) {
        for (const GoodTarget& target : HomeTargetsOf(state_.settings.items, *home->room)) {
            const std::int64_t count = Lacking(robot, target);
            if (count > 0) {
                missing.push_back({target.good, count});
            }
        }
    }
    return missing;
}

std::int64_t TradeRules::HomeWant(const Robot& robot) {
    const auto home = world_.rooms_.Find(robot.apartment);
    if (!home) {
        return 0;
    }
    std::int64_t want = 0;
    for (const GoodTarget& target : HomeTargetsOf(state_.settings.items, *home->room)) {
        // A battery is dear: bought when there is money for it, and nobody
        // walks to a shop again and again for want of one.
        if (target.count > 0 && target.good.kind != ItemKind::Battery) {
            want = std::max(want, Lacking(robot, target) * 100 / target.count);
        }
    }
    return want;
}

TradeRules::Basket TradeRules::FillBag(Robot& robot, const Room& shop) {
    Basket basket;
    const std::vector<GoodTarget> wanted = Missing(robot);
    if (wanted.empty()) {
        return basket;  // Only looking round.
    }
    basket.served = false;
    std::int64_t money = std::min(
        robot.credits - world_.RentOf(robot) - robot.rentOwed - static_cast<std::int64_t>(kMetroFare),
        world_.BudgetOf(robot) - robot.spentToday);
    const std::int64_t percent = state_.settings.items.shopPercent * shop.pricePercent;
    std::int64_t bought = 0;
    for (const GoodTarget& want : wanted) {
        for (std::int64_t n = 0; n < want.count; ++n) {
            const Item* shelf = First(shop.id, want.good);
            if (shelf == nullptr) {
                break;
            }
            basket.served = true;
            const std::int64_t price = std::max<std::int64_t>(1, PriceOf(*shelf) * percent / 10000);
            if (price > money) {
                break;
            }
            if (bought == 0) {
                if (FreeHands(robot, state_.settings.body) == 0) {
                    return basket;
                }
                PickUp(robot, HeldItem::Shopping, state_.settings.body);
            }
            Item item = *TakeOne(shop.id, want.good);
            item.place = ItemPlace::Held;
            item.where = robot.id;
            item.owner = robot.id;
            ++Today(item.kind).sold;
            SetAside(shop.owner, want.good);
            Put(std::move(item));
            money -= price;
            basket.price += price;
            ++bought;
        }
    }
    if (bought > 0) {
        ++state_.trade.today.shoppers;
    }
    ++(basket.served ? state_.trade.today.guestsServed : state_.trade.today.guestsUnserved);
    return basket;
}

void TradeRules::ComeHome(Robot& robot) {
    const EntityId home = robot.apartment;
    if (std::ranges::contains(robot.held, HeldItem::Shopping)) {
        const std::vector<std::uint32_t> carried = At(robot.id);  // A copy: `Remove` changes it.
        for (const std::uint32_t at : carried) {
            if (state_.items[at].place != ItemPlace::Held) {
                continue;
            }
            Item item = state_.items[at];
            Remove(state_.items[at]);
            item.place = ItemPlace::Room;
            item.where = home;
            Put(std::move(item));
        }
    }
    Refresh(robot, home);
}

void TradeRules::Refresh(Robot& robot, EntityId room) {
    const ItemSettings& settings = state_.settings.items;
    const auto low = [&](std::int32_t need) { return need < static_cast<std::int32_t>(settings.homeUseNeed); };
    const auto raise = [](std::int32_t& need, std::int64_t by, std::int32_t most) {
        need = std::max(need, std::min(need + static_cast<std::int32_t>(by), most));
    };
    if (low(robot.needs.fun) && TakeOne(room, {ItemKind::Snack})) {
        ++Today(ItemKind::Snack).used;
        WearOne(room, ItemKind::Plate);
        raise(robot.needs.fun, settings.snackFun, Needs::kMax);
    }
    if (low(robot.needs.condition) && TakeOne(room, {ItemKind::Coolant})) {
        ++Today(ItemKind::Coolant).used;
        WearOne(room, ItemKind::Cup);
        raise(robot.needs.condition, settings.coolantCondition, kMaxWear - robot.wear);
    }
    if (low(robot.needs.charge) && WearOne(room, ItemKind::Battery)) {
        raise(robot.needs.charge, settings.batteryCharge, Needs::kMax);
    }
}

void TradeRules::EndShift(Robot& robot) {
    if (const auto workplace = world_.rooms_.Find(robot.workspace)) {
        if (IsOffice(*workplace->room)) {
            Refresh(robot, workplace->room->id);  // REQ-339
        }
        if (const std::optional<ItemKind> tool = ToolOf(*workplace->room)) {
            WearOne(workplace->room->id, *tool);
        }
    }
}

}  // namespace mechapunk::sim
