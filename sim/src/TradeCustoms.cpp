// Goods from abroad: customs in City Hall, its trains, what robots buy there
// and what the trains take abroad (specs/012-goods-and-customs/, FR-005 to
// FR-009, FR-019 and FR-024).
// REQ-323
// REQ-326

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
    state_.trade.courierFee = state_.settings.delivery.fee;  // REQ-325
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
    Export();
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
    if (minute % kMinutesPerHour != 0) {
        return;
    }
    MakeGoods();  // REQ-324
    const Room* customs = CustomsRoom();
    Order(IsOpen(*FindVenueRules(RoomKind::Customs), minute) && (customs == nullptr || ClerkAt(*customs)));
    OrderExports();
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

const Room* TradeRules::CustomsRoom() const {
    const std::vector<RoomRef>& customs = world_.rooms_.RoomsOfKind(RoomKind::Customs);
    return customs.empty() ? nullptr : customs.front().room;
}

std::int64_t TradeRules::TrainTakes() const {
    return (std::ssize(state_.robots) + state_.settings.customs.exportRobotsPerUnit - 1) / state_.settings.customs.exportRobotsPerUnit;
}

// What lies at customs and waits for no courier is sold abroad: the surplus,
// and what a buyer did not take in the end.
// REQ-326
void TradeRules::Export() {
    const Room* customs = CustomsRoom();
    if (customs == nullptr) {
        return;
    }
    // What was bought here and waits for a courier is its buyer's, not the
    // like goods of somebody else that lie beside it.
    std::map<std::tuple<std::uint64_t, ItemKind, std::string, Quality>, std::int64_t> waiting;
    for (const Delivery& each : state_.trade.deliveries) {
        if (each.from == customs->id && each.state != DeliveryState::Carrying) {
            waiting[{each.seller.value, each.kind, each.design, each.quality}] += each.count;
        }
    }
    std::int64_t space = TrainTakes();
    std::int64_t total = 0;
    std::map<std::uint64_t, std::int64_t> income;  // By the goods' owner.
    // A copy: what is sold leaves the list.
    const std::vector<std::uint32_t> there = At(customs->id);
    for (const std::uint32_t at : there) {
        Item& item = state_.items[at];
        std::int64_t& kept = waiting[{item.owner.value, item.kind, item.design, item.quality}];
        const std::int64_t held = std::min<std::int64_t>(kept, item.count);
        kept -= held;
        // One thing always fits, or a hand would lie in a small town for ever.
        const std::int64_t count = std::min(item.count - held, std::max<std::int64_t>(space / SpaceOf(item.kind), total == 0 ? 1 : 0));
        if (count <= 0) {
            continue;
        }
        const Organization* seller = world_.FindOrganization(item.owner);
        const EntityId owner = seller != nullptr && IsOpen(*seller) ? item.owner : world_.cityHall_;
        const std::int64_t price = PriceOf(item) * count * state_.settings.customs.exportPricePercent / 100;
        income[owner.value] += price;
        total += price;
        space -= count * SpaceOf(item.kind);
        Today(item.kind).exported += count;
        if (count == item.count) {
            Remove(item);
        } else {
            item.count -= static_cast<std::uint32_t>(count);
        }
    }
    if (total == 0) {
        return;
    }
    // In one sum, as for imports; City Hall passes it on and keeps nothing.
    world_.ChangeMoney(world_.cityHall_, total, EmissionReason::Export);
    for (const auto& [owner, price] : income) {
        if (EntityId{owner} != world_.cityHall_) {
            world_.Pay(world_.cityHall_, EntityId{owner}, price);
        }
        world_.MutableOrganization(EntityId{owner})->today.revenue += price;
    }
    state_.trade.today.exportIncome += total;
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
