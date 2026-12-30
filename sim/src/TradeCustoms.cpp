// Goods from abroad: customs in City Hall, its trains, what robots buy there
// and what the owners of shops, venues and workplaces order by the hour
// (specs/012-goods-and-customs/, FR-005 to FR-009 and FR-019).
// REQ-323

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <utility>
#include <vector>

#include "TradeRules.hpp"
#include "mechapunk/sim/Intercity.hpp"
#include "mechapunk/sim/Venues.hpp"

namespace mechapunk::sim {
namespace {

// What is sold in the city. No weapons but the batons of the police.
bool IsImported(ItemKind kind) {
    switch (kind) {
        case ItemKind::Plate:
        case ItemKind::Cup:
        case ItemKind::Bottle:
        case ItemKind::Meal:
        case ItemKind::Snack:
        case ItemKind::Coolant:
        case ItemKind::Battery:
        case ItemKind::Wrench:
        case ItemKind::Welder:
        case ItemKind::Scanner:
        case ItemKind::Baton:
        case ItemKind::BodyPart: return true;
        default: return false;
    }
}

std::int64_t UnitsOf(const SimSettings& settings, ItemKind kind) {
    if (!IsImported(kind)) {
        return 0;
    }
    const std::int64_t units = settings.customs.unitsPerTrain;
    return kind == ItemKind::BodyPart ? (units + 9) / 10 : units;
}

// Whether goods take the place of what this sector pays for supplies.
bool BuysSupplies(Sector sector) {
    return sector == Sector::Venues || sector == Sector::Utilities || sector == Sector::Transit ||
           sector == Sector::Housing;
}

}  // namespace

std::int64_t FeeOn(std::int64_t price, std::int64_t percent) { return ((price * percent) + 99) / 100; }

std::int64_t PriceWithin(std::int64_t money, std::int64_t percent) {
    return money <= 0 ? 0 : money * 100 / (100 + percent);
}

std::int64_t ShelfOf(const SimSettings& settings, ItemKind kind) {
    return UnitsOf(settings, kind) * std::ssize(IntercityArrivals(settings.intercity));
}

void TradeRules::OpenCustoms() {
    for (std::size_t kind = 0; kind != kItemKindCount; ++kind) {
        state_.trade.customs.at(kind) = ShelfOf(state_.settings, static_cast<ItemKind>(kind));
    }
}

void TradeRules::TrainAtCustoms() {
    if (!state_.city.centre ||
        !std::ranges::contains(IntercityArrivals(state_.settings.intercity), MinuteOfDay(state_.tick))) {
        return;
    }
    for (std::size_t at = 0; at != kItemKindCount; ++at) {
        const auto kind = static_cast<ItemKind>(at);
        std::int64_t& shelf = state_.trade.customs.at(at);
        shelf = std::max(shelf, std::min(shelf + UnitsOf(state_.settings, kind), ShelfOf(state_.settings, kind)));
    }
}

std::int64_t TradeRules::OnShelf(ItemKind kind) const {
    if (!IsImported(kind)) {
        return 0;
    }
    return state_.city.centre ? state_.trade.customs.at(static_cast<std::size_t>(kind))
                              : std::numeric_limits<std::int64_t>::max();
}

void TradeRules::OffShelf(ItemKind kind, std::int64_t count) {
    if (state_.city.centre) {
        state_.trade.customs.at(static_cast<std::size_t>(kind)) -= count;
    }
}

bool TradeRules::ClerkAt(const Room& customs) const {
    return std::ranges::any_of(state_.robots, [&](const Robot& robot) {
        return robot.workspace == customs.id && robot.location == customs.id && robot.activity == RobotActivity::Working;
    });
}

void TradeRules::Minute() {
    TrainAtCustoms();
    const std::uint32_t minute = MinuteOfDay(state_.tick);
    if (minute % kMinutesPerHour != 0 || !IsOpen(*FindVenueRules(RoomKind::Customs), minute)) {
        return;
    }
    const std::vector<RoomRef>& customs = world_.rooms_.RoomsOfKind(RoomKind::Customs);
    if (customs.empty() || ClerkAt(*customs.front().room)) {
        OrderAbroad();
    }
}

bool TradeRules::InShops(const Good& good) {
    return std::ranges::any_of(world_.rooms_.RoomsOfKind(RoomKind::Shop),
                               [&](const RoomRef& shop) { return First(shop.room->id, good) != nullptr; });
}

std::int64_t TradeRules::MeansAbroad(const Robot& robot) const {
    return std::min(robot.credits + robot.savings - world_.RentOf(robot) - robot.rentOwed -
                        static_cast<std::int64_t>(kMetroFare),
                    world_.BudgetOf(robot) - robot.spentToday);
}

void TradeRules::PayCustoms(EntityId buyer, std::int64_t price) {
    const std::int64_t fee = FeeOn(price, state_.settings.customs.feePercent);
    state_.trade.today.importCost += price + fee;
    state_.trade.today.customsFees += fee;
    world_.Pay(buyer, world_.cityHall_, price + fee);
    world_.MutableOrganization(world_.cityHall_)->today.revenue += fee;
}

void TradeRules::PayAbroad(std::int64_t price) {
    if (price > 0) {
        world_.ChangeMoney(world_.cityHall_, -price, EmissionReason::Import);
    }
}

std::int64_t TradeRules::CostOf(ItemKind kind) const {
    const std::int64_t price = RulesOf(kind).basePrice;
    return price + FeeOn(price, state_.settings.customs.feePercent);
}

void TradeRules::SetAside(EntityId owner, const Good& good) {
    Organization* organization = world_.MutableOrganization(owner);
    if (organization == nullptr || !IsImported(good.kind)) {
        return;
    }
    const std::int64_t cost = CostOf(good.kind);
    organization->goodsFund += cost;
    if (BuysSupplies(organization->sector)) {
        organization->goodsPaid += cost;
    }
}

void TradeRules::OrderAbroad() {
    const std::vector<Building>& buildings = state_.city.buildings;
    // By the owner's id, so that the bills are paid in a fixed order.
    std::map<std::uint64_t, std::int64_t> bills;
    // What the things still lacking after this order would cost.
    std::map<std::uint64_t, std::int64_t> lacking;
    // Another building first each hour: customs may not have enough for all.
    const std::size_t first = buildings.empty() ? 0 : (state_.tick / kMinutesPerHour) % buildings.size();
    for (std::size_t step = 0; step != buildings.size(); ++step) {
        for (const Room& room : buildings[(first + step) % buildings.size()].rooms) {
            const Organization* owner = world_.FindOrganization(room.owner);
            if (owner == nullptr) {
                continue;
            }
            for (const GoodTarget& target : TargetsOf(state_.settings.items, room)) {
                const ItemKind kind = target.good.kind;
                std::int64_t missing = target.count - Count(room.id, target.good);
                const std::int64_t wanted = missing;
                missing = std::min(missing, OnShelf(kind));
                const std::int64_t tried = missing;
                while (missing > 0) {
                    Item item = NewGoods(target.good, missing);
                    const std::int64_t price = std::max<std::int64_t>(1, PriceOf(item));
                    std::int64_t& bill = bills[owner->id.value];
                    const std::int64_t left = PriceWithin(owner->credits, state_.settings.customs.feePercent) - bill;
                    const std::int64_t count = std::min<std::int64_t>(item.count, left / price);
                    if (count <= 0) {
                        break;  // Only with money it has.
                    }
                    bill += count * price;
                    missing -= count;
                    OffShelf(kind, count);
                    Today(kind).imported += count;
                    item.count = static_cast<std::uint32_t>(count);
                    item.owner = room.owner;
                    item.where = room.id;
                    Put(std::move(item));
                }
                const std::int64_t still = wanted - (tried - missing);
                if (still > 0) {
                    lacking[owner->id.value] += still * CostOf(target.good.kind);
                }
            }
        }
    }
    std::int64_t abroad = 0;
    for (const auto& [id, price] : bills) {
        if (price <= 0) {
            continue;
        }
        PayCustoms(EntityId{id}, price);
        abroad += price;
        // No supplies are bought twice.
        Organization& buyer = *world_.MutableOrganization(EntityId{id});
        const std::int64_t paid = price + FeeOn(price, state_.settings.customs.feePercent);
        buyer.today.supplies += paid;
        // What was set aside for goods stood for supplies already.
        const std::int64_t kept = std::min(buyer.goodsFund, paid);
        buyer.goodsFund -= kept;
        if (BuysSupplies(buyer.sector)) {
            buyer.goodsPaid += paid - kept;
        }
    }
    // Nobody keeps more than what it still lacks costs.
    for (Organization& each : state_.economy.organizations) {
        const auto still = lacking.find(each.id.value);
        each.goodsFund = std::min(each.goodsFund, still != lacking.end() ? still->second : 0);
    }
    // In one sum: the log of the money supply keeps only so many entries.
    PayAbroad(abroad);
}

std::int64_t TradeRules::CustomsWant(const Robot& robot) {
    const std::vector<RoomRef>& customs = world_.rooms_.RoomsOfKind(RoomKind::Customs);
    if (customs.empty() || !IsOpen(*FindVenueRules(RoomKind::Customs), MinuteOfDay(state_.tick))) {
        return 0;
    }
    // Nobody walks to a counter without a clerk. Looked up once a minute, for
    // many robots decide in one.
    StockIndex& cache = world_.stock_;
    if (cache.clerkTick != state_.tick) {
        cache.clerkTick = state_.tick;
        cache.clerk = ClerkAt(*customs.front().room);
    }
    if (!cache.clerk) {
        return 0;
    }
    const auto home = world_.rooms_.Find(robot.apartment);
    if (!home) {
        return 0;
    }
    std::int64_t want = 0;
    const std::int64_t money = PriceWithin(MeansAbroad(robot), state_.settings.customs.feePercent);
    for (const GoodTarget& target : HomeTargetsOf(state_.settings.items, *home->room)) {
        const std::int64_t lacking = Lacking(robot, target);
        if (lacking > 0 && RulesOf(target.good.kind).basePrice <= money && OnShelf(target.good.kind) > 0 &&
            !InShops(target.good)) {
            want = std::max(want, lacking * 100 / target.count);
        }
    }
    return want;
}

TradeRules::Basket TradeRules::BuyAbroad(Robot& robot, const Room& customs) {
    Basket basket{.price = 0, .served = false};
    if (!ClerkAt(customs)) {
        return basket;
    }
    const std::int64_t money = PriceWithin(MeansAbroad(robot), state_.settings.customs.feePercent);
    std::int64_t price = 0;
    for (const GoodTarget& want : Missing(robot)) {
        if (InShops(want.good)) {
            continue;
        }
        for (std::int64_t n = 0; n < want.count && OnShelf(want.good.kind) > 0; ++n) {
            Item item = NewGoods(want.good, 1);
            item.quality = Quality::Plain;
            const std::int64_t unit = std::max<std::int64_t>(1, PriceOf(item));
            if (price + unit > money) {
                break;
            }
            if (!basket.served) {
                if (FreeHands(robot, state_.settings.body) == 0) {
                    return basket;
                }
                PickUp(robot, HeldItem::Shopping, state_.settings.body);
                basket.served = true;
            }
            price += unit;
            OffShelf(want.good.kind, 1);
            ++Today(want.good.kind).imported;
            ++Today(want.good.kind).sold;
            item.place = ItemPlace::Held;
            item.where = robot.id;
            item.owner = robot.id;
            Put(std::move(item));
        }
    }
    if (price > 0) {
        ++state_.trade.today.importers;
        basket.price = price + FeeOn(price, state_.settings.customs.feePercent);
        world_.Withdraw(robot, basket.price - robot.credits);
        PayCustoms(robot.id, price);
        PayAbroad(price);
        robot.spentToday += basket.price;
    }
    return basket;
}

}  // namespace mechapunk::sim
