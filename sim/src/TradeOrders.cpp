// Who orders what from whom: the rooms that run short, from the warehouses,
// the makers and customs (specs/012-goods-and-customs/, FR-014 to FR-019,
// research.md R8). What warehouses keep and what goes abroad is in
// TradeWarehouses.cpp.
// REQ-325

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "TradeRules.hpp"
#include "mechapunk/sim/Venues.hpp"

namespace mechapunk::sim {
namespace {

// A tool in use is not for sale.
constexpr std::int32_t kNew = 1000;

// Whether goods take the place of what this sector pays for supplies.
bool BuysSupplies(Sector sector) {
    return sector == Sector::Venues || sector == Sector::Utilities || sector == Sector::Transit ||
           sector == Sector::Housing;
}

}  // namespace

std::int64_t TradeRules::MetersBetween(EntityId from, EntityId to) const {
    const auto door = [&](EntityId room) {
        const auto found = world_.rooms_.Find(room);
        return state_.city.nodes.at(found ? found->building->entrance.value : 0);
    };
    const CityNode a = door(from);
    const CityNode b = door(to);
    return std::abs(static_cast<std::int64_t>(a.x) - b.x) + std::abs(static_cast<std::int64_t>(a.z) - b.z);
}

TradeRules::Waiting TradeRules::WaitingGoods() const {
    Waiting waiting;
    for (const Delivery& each : state_.trade.deliveries) {
        if (each.state != DeliveryState::Carrying) {
            waiting[{each.from.value, each.kind, each.design, each.quality}] += each.count;
        }
    }
    return waiting;
}

TradeRules::Offers TradeRules::OffersNow(Hands* hands) {
    Offers offers;
    const Waiting waiting = WaitingGoods();
    for (const RoomRef& each : world_.rooms_.RoomsOfKind(RoomKind::Workspace)) {
        const Room& room = *each.room;
        const bool warehouse = IsWarehouse(room);
        if (!warehouse && !MakesGoods(room)) {
            continue;
        }
        // The plain ones first: they are the cheapest.
        std::map<GoodKey, std::map<Quality, Offer>> here;
        for (const std::uint32_t at : At(room.id)) {
            const Item& item = state_.items[at];
            if (item.condition != kNew || item.owner != room.owner) {
                continue;
            }
            Offer& offer = here[{item.kind, item.design}][item.quality];
            if (offer.room == nullptr) {
                offer = {.room = &room, .hands = warehouse && hands != nullptr ? &hands->at(each.building->id.value) : nullptr, .warehouse = warehouse, .spare = 0, .price = std::max<std::int64_t>(1, sim::PriceOf(item)), .quality = item.quality};
                if (warehouse) {
                    offer.price += FeeOn(offer.price, state_.settings.goods.warehouseMarginPercent);
                }
            }
            offer.spare += item.count;
        }
        for (auto& [key, qualities] : here) {
            std::int64_t left = Spare(room, {key.first, key.second});
            for (auto& [quality, offer] : qualities) {
                offer.spare = std::min(offer.spare, left);
                left -= offer.spare;
                if (const auto found = waiting.find({room.id.value, key.first, key.second, quality}); found != waiting.end()) {
                    offer.spare -= found->second;
                }
                if (offer.spare > 0) {
                    offers[key].push_back(offer);
                }
            }
        }
    }
    return offers;
}

TradeRules::Offer* TradeRules::Nearest(std::vector<Offer>& offers, const Room& buyer, bool fromWarehouses, std::int64_t money) {
    Offer* best = nullptr;
    std::int64_t meters = 0;
    for (Offer& each : offers) {
        if (each.spare <= 0 || (each.hands != nullptr && *each.hands <= 0) || each.warehouse != fromWarehouses || each.room->id == buyer.id ||
            (each.room->owner != buyer.owner && each.price > money)) {
            continue;
        }
        // Ties by room id, and there the first, the cheapest.
        const std::int64_t away = MetersBetween(each.room->id, buyer.id);
        if (best == nullptr || away < meters || (away == meters && each.room->id < best->room->id)) {
            best = &each;
            meters = away;
        }
    }
    return best;
}

Delivery& TradeRules::AddDelivery(const Good& good, std::int64_t count, EntityId from, EntityId to) {
    return state_.trade.deliveries.emplace_back(Delivery{.id = EntityId{state_.trade.nextDelivery++},
                                                         .orderedAt = state_.tick,
                                                         .kind = good.kind,
                                                         .design = std::string{good.design},
                                                         .count = count,
                                                         .from = from,
                                                         .to = to});
}

std::map<std::uint64_t, std::int64_t> TradeRules::Promised() const {
    std::map<std::uint64_t, std::int64_t> promised;
    for (const Delivery& each : state_.trade.deliveries) {
        if (!each.returned) {
            promised[each.buyer.value] += each.price + state_.trade.courierFee;
        }
    }
    return promised;
}

void TradeRules::BookGoods(Organization& buyer, std::int64_t paid, std::int64_t replaced) {
    buyer.today.supplies += paid;
    // No supplies are bought twice. What was set aside for goods stood for
    // supplies already, at customs' price: the rest is put right, as far as it
    // has not been taken off supplies yet.
    const std::int64_t kept = std::min(buyer.goodsFund, replaced);
    buyer.goodsFund -= kept;
    if (BuysSupplies(buyer.sector)) {
        buyer.goodsPaid = std::max<std::int64_t>(0, buyer.goodsPaid + paid - kept);
    }
}

void TradeRules::Order(bool abroad) {
    // Needs first, then big shops' extras, then warehouses. REQ-335
    enum class Turn : std::uint8_t { Need, Extra, Warehouse };
    struct Want {
        Turn turn{};
        const Room* room{};
        Good good;
        std::int64_t target{};
        std::int64_t have{};  // There and on its way.
    };
    std::map<std::pair<std::uint64_t, GoodKey>, std::int64_t> coming;
    for (const Delivery& each : state_.trade.deliveries) {
        coming[{each.to.value, {each.kind, each.design}}] += each.count;
    }
    std::vector<Want> wants;
    // What each owner still lacks, at customs' price.
    std::map<std::uint64_t, std::int64_t> lacking;
    for (const Building& building : state_.city.buildings) {
        for (const Room& room : building.rooms) {
            if (room.kind == RoomKind::Apartment || world_.FindOrganization(room.owner) == nullptr) {
                continue;  // The robots of a home shop.
            }
            const bool warehouse = IsWarehouse(room);
            for (const GoodTarget& target : TargetsIn(building, room)) {
                const std::int64_t there = Count(room.id, target.good);
                if (there >= target.count) {
                    continue;
                }
                if (!warehouse) {
                    lacking[room.owner.value] += std::max<std::int64_t>(0, target.least - there) * CostOf(target.good.kind);
                }
                const auto found = coming.empty() ? coming.end() : coming.find({room.id.value, {target.good.kind, std::string{target.good.design}}});
                const std::int64_t have = there + (found != coming.end() ? found->second : 0);
                // Not for every cup: a courier brings many at once.
                if (have * 100 > target.count * state_.settings.goods.reorderPercent) {
                    continue;
                }
                const auto want = [&](Turn turn, std::int64_t from, std::int64_t to) {
                    if (from < to) {
                        wants.push_back({.turn = turn, .room = &room, .good = target.good, .target = to, .have = from});
                    }
                };
                if (warehouse) {
                    want(Turn::Warehouse, have, target.count);
                } else {
                    want(Turn::Need, have, target.least);
                    want(Turn::Extra, std::max(have, target.least), target.count);
                }
            }
        }
    }
    // Nobody keeps more money for goods than what it lacks costs.
    for (Organization& each : state_.economy.organizations) {
        const auto found = lacking.find(each.id.value);
        each.goodsFund = std::min(each.goodsFund, found != lacking.end() ? found->second : 0);
    }
    if (wants.empty()) {
        return;
    }
    // The emptiest first, then by room id.
    std::ranges::stable_sort(wants, [](const Want& a, const Want& b) {
        if (a.turn != b.turn) {
            return a.turn < b.turn;
        }
        const std::int64_t left = a.have * b.target;
        const std::int64_t right = b.have * a.target;
        return left != right ? left < right : a.room->id < b.room->id;
    });
    Hands hands = WarehouseHands();
    Offers offers = OffersNow(&hands);
    std::map<std::uint64_t, std::int64_t> promised = Promised();
    const Room* customs = CustomsRoom();
    const std::int64_t fee = state_.trade.courierFee;
    std::int64_t leaves = 0;
    for (const Want& want : wants) {
        const Organization& owner = *world_.FindOrganization(want.room->owner);
        const ItemKind kind = want.good.kind;
        const std::int64_t load = std::max<std::int64_t>(1, state_.settings.delivery.loadUnits / SpaceOf(kind));
        const bool warehouse = want.turn == Turn::Warehouse;
        std::int64_t missing = want.target - want.have;
        // Stock is bought with what the owner does not need for its bills.
        const std::int64_t kept = want.turn != Turn::Need ? world_.ReserveOf(owner) : 0;
        const auto means = [&] { return owner.credits - kept - promised[owner.id.value]; };
        const auto found = offers.find({kind, std::string{want.good.design}});
        while (missing > 0 && found != offers.end()) {
            Offer* offer = warehouse ? nullptr : Nearest(found->second, *want.room, true, means() - fee);
            if (offer == nullptr) {
                offer = Nearest(found->second, *want.room, false, means() - fee);
            }
            if (offer == nullptr) {
                break;
            }
            // Between the rooms of one owner no money moves.
            const std::int64_t price = offer->room->owner == owner.id ? 0 : offer->price;
            std::int64_t count = std::min({missing, offer->spare, load});
            const std::int64_t space = SpaceOf(kind);
            if (offer->hands != nullptr) {
                count = std::min(count, std::max<std::int64_t>(1, *offer->hands / space));
            }
            if (price > 0) {
                const std::int64_t paid = (means() - fee) / price;  // Only with money it has.
                if (paid < count && want.turn == Turn::Extra) {
                    break;  // Not worth a courier.
                }
                count = std::min(count, paid);
            }
            Delivery& delivery = AddDelivery(want.good, count, offer->room->id, want.room->id);
            delivery.quality = offer->quality;
            delivery.seller = offer->room->owner;
            delivery.buyer = owner.id;
            delivery.price = price * count;
            promised[owner.id.value] += delivery.price + fee;
            offer->spare -= count;
            missing -= count;
            // REQ-330
            if (offer->hands != nullptr) {
                *offer->hands -= count * space;
                BooksOfWarehouse(state_.trade, world_.rooms_.Find(offer->room->id)->building->id).today.sent += count * space;
            } else if (!warehouse) {
                state_.trade.missedUnits += count * space;
                state_.trade.missedIncome += FeeOn(offer->price, state_.settings.goods.warehouseMarginPercent) * count;
            }
        }
        // What nobody in the city has comes from abroad: paid at the counter,
        // and carried from there. Needs only.
        while (abroad && want.turn == Turn::Need && missing > 0) {
            const std::int64_t wanted = std::min({missing, load, OnShelf(kind)});
            std::int64_t count = 0;
            std::int64_t price = 0;
            // One quality a load: the courier takes the right ones.
            const Quality quality = NewGoods(want.good, 1).quality;
            const std::int64_t money = PriceWithin(means() - (customs != nullptr ? fee : 0), state_.settings.customs.feePercent);
            while (count < wanted) {
                Item item = NewGoods(want.good, wanted - count);
                item.quality = quality;
                const std::int64_t unit = std::max<std::int64_t>(1, sim::PriceOf(item));
                const std::int64_t some = std::min<std::int64_t>(item.count, (money - price) / unit);
                if (some <= 0) {
                    break;
                }
                item.count = static_cast<std::uint32_t>(some);
                item.owner = owner.id;
                item.where = customs != nullptr ? customs->id : want.room->id;
                Put(std::move(item));
                count += some;
                price += some * unit;
            }
            if (count == 0) {
                break;
            }
            OffShelf(kind, count);
            Today(kind).imported += count;
            missing -= count;
            leaves += price;
            PayCustoms(owner.id, price);
            BookGoods(*world_.MutableOrganization(owner.id), price + FeeOn(price, state_.settings.customs.feePercent), count * CostOf(kind));
            if (customs != nullptr) {
                Delivery& delivery = AddDelivery(want.good, count, customs->id, want.room->id);
                delivery.quality = quality;
                delivery.seller = owner.id;
                delivery.buyer = owner.id;
                promised[owner.id.value] += fee;
            }
        }
    }
    // In one sum: the log of the money supply keeps only so many entries.
    PayAbroad(leaves);
}

void TradeRules::ReviewDeliveries() {
    std::vector<Delivery>& deliveries = state_.trade.deliveries;
    std::vector<EntityId> stranded;
    for (Delivery& each : deliveries) {
        if (each.state == DeliveryState::Carrying) {
            // Its courier was laid off on the way.
            const Robot* courier = world_.FindRobot(each.courier);
            if (courier == nullptr || !IsCourier(*courier)) {
                stranded.push_back(each.courier);
            }
            continue;  // Settled where it arrives.
        }
        const auto from = world_.rooms_.Find(each.from);
        const auto to = world_.rooms_.Find(each.to);
        const bool customs = from && from->room->kind == RoomKind::Customs;
        const bool abroad = to && to->room->kind == RoomKind::Customs;
        // Goods and orders go with the property; so does what waits at customs.
        if (from && !customs) {
            each.seller = from->room->owner;
        } else if (customs && to && to->room->owner.IsValid() && to->room->owner != each.seller) {
            static_cast<void>(Shift(each.from, each, ItemPlace::Room, each.from, to->room->owner));
        }
        if (abroad) {
            each.buyer = each.seller;
        } else if (to && to->room->owner.IsValid()) {
            each.buyer = to->room->owner;
        }
        each.seller = customs ? each.buyer : each.seller;
    }
    for (const EntityId id : stranded) {
        if (const Robot* courier = world_.FindRobot(id)) {
            DropLoad(*courier);
        }
    }
    const auto open = [&](EntityId room) {
        const auto found = world_.rooms_.Find(room);
        return found && found->room->kind != RoomKind::VacantStore && world_.FindOrganization(found->room->owner) != nullptr;
    };
    std::erase_if(deliveries, [&](const Delivery& each) {
        return each.state != DeliveryState::Carrying && (!open(each.from) || !open(each.to));
    });
    // Late ones, of those that wait.
    std::int64_t waiting = 0;
    std::int64_t late = 0;
    const Room* customs = CustomsRoom();
    for (const Delivery& each : deliveries) {
        if (each.state == DeliveryState::Waiting && (customs == nullptr || each.to != customs->id)) {
            ++waiting;
            late += each.orderedAt + static_cast<Tick>(state_.settings.delivery.lateHours * static_cast<std::int64_t>(kMinutesPerHour)) < state_.tick ? 1 : 0;
        }
    }
    state_.trade.lateNights = late > 0 && late * 4 >= waiting ? state_.trade.lateNights + 1 : 0;
}

}  // namespace mechapunk::sim
