// What warehouses keep, where goods without a place go, and the surplus that
// goes abroad (specs/012-goods-and-customs/, FR-016 and FR-024, research.md R8).
// REQ-325
// REQ-326

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "TradeRules.hpp"
#include "mechapunk/sim/Venues.hpp"
#include "mechapunk/sim/Wardrobe.hpp"

namespace mechapunk::sim {
namespace {

// The parts hospitals and clinics fit.
bool IsFitted(const Design& design) {
    return design.slot == WardrobeSlot::Torso || design.slot == WardrobeSlot::LeftHand ||
           design.slot == WardrobeSlot::RightHand || design.slot == WardrobeSlot::Legs;
}

}  // namespace

bool IsWarehouse(const Room& room) { return room.kind == RoomKind::Workspace && room.name.starts_with("Pallet Racks"); }

std::vector<GoodTarget> TradeRules::WarehouseTargets(const Room& warehouse) {
    std::vector<GoodTarget> targets;
    // Racks in the city, and those before this one. One that closes buys nothing.
    std::int64_t racks = 0;
    std::int64_t before = 0;
    bool open = false;
    for (const RoomRef& each : world_.rooms_.RoomsOfKind(RoomKind::Workspace)) {
        if (!IsWarehouse(*each.room) || std::ranges::any_of(state_.trade.warehouses, [&](const WarehouseBooks& books) {
                return books.closing && books.building == each.building->id;
            })) {
            continue;
        }
        if (each.room->id == warehouse.id) {
            open = true;
            before = racks;
        }
        racks += each.room->capacity;
    }
    if (!open) {
        return targets;
    }
    // Its share, by its racks, of what the city used up yesterday, for so many
    // days: the shares add up to the whole.
    const auto add = [&](const Good& good, std::int64_t wanted) {
        const std::int64_t count = (wanted * (before + warehouse.capacity) / racks) - (wanted * before / racks);
        if (count > 0) {
            targets.push_back({good, count});
        }
    };
    const std::int64_t parts = std::ranges::count_if(Designs(), IsFitted);
    for (std::size_t at = 0; at != kItemKindCount; ++at) {
        const auto kind = static_cast<ItemKind>(at);
        const GoodsCount& count = state_.trade.yesterday.kinds.at(at);
        const std::int64_t wanted = (count.used + count.broken) * state_.settings.goods.warehouseDays;
        if (WorkOf(kind) == 0 || wanted == 0) {
            continue;
        }
        if (kind != ItemKind::BodyPart) {
            add({kind}, wanted);
            continue;
        }
        std::int64_t left = wanted;
        for (const Design& design : Designs()) {
            if (IsFitted(design)) {
                const std::int64_t some = std::min(left, (wanted + parts - 1) / std::max<std::int64_t>(1, parts));
                add({kind, design.name}, some);
                left -= some;
            }
        }
    }
    // No more than it has room for.
    std::int64_t space = 0;
    for (const GoodTarget& each : targets) {
        space += each.count * SpaceOf(each.good.kind);
    }
    const std::int64_t room = RoomForGoods(state_.settings.goods, warehouse);
    if (space > room) {
        for (GoodTarget& each : targets) {
            each.count = each.count * room / space;
        }
        std::erase_if(targets, [](const GoodTarget& each) { return each.count == 0; });
    }
    return targets;
}

void TradeRules::OrderExports() {
    const Room* customs = CustomsRoom();
    if (customs == nullptr || state_.robots.empty()) {
        return;
    }
    // What the next train takes and a courier's load for those after it, less
    // what is there or on its way.
    const std::int64_t load = state_.settings.delivery.loadUnits;
    std::int64_t space = TrainTakes() + load;
    for (const Delivery& each : state_.trade.deliveries) {
        space -= each.to == customs->id ? each.count * SpaceOf(each.kind) : 0;
        // Bought abroad and waiting for a courier: not for the train.
        space += each.from == customs->id && each.state != DeliveryState::Carrying ? each.count * SpaceOf(each.kind) : 0;
    }
    for (const std::uint32_t at : At(customs->id)) {
        space -= state_.items[at].count * SpaceOf(state_.items[at].kind);
    }
    if (space < load) {
        return;
    }
    Offers offers = OffersNow();
    std::vector<Supply> supplies = Supplies();
    // The most plentiful first, and only what the city has enough of.
    std::erase_if(supplies, [](const Supply& each) { return each.have < each.target; });
    std::ranges::stable_sort(supplies, [](const Supply& a, const Supply& b) { return a.have * b.target > b.have * a.target; });
    std::map<std::uint64_t, std::vector<GoodTarget>> keeps;
    for (const Supply& supply : supplies) {
        const auto found = offers.find({supply.good.kind, std::string{supply.good.design}});
        if (found == offers.end()) {
            continue;
        }
        for (const Offer& offer : found->second) {
            std::int64_t spare = offer.spare;
            if (offer.warehouse) {
                // Above twice what it should have.
                auto [kept, first] = keeps.try_emplace(offer.room->id.value);
                if (first) {
                    kept->second = WarehouseTargets(*offer.room);
                }
                const auto target = std::ranges::find(kept->second, supply.good, &GoodTarget::good);
                spare -= 2 * (target != kept->second.end() ? target->count : 0);
            } else if (StorageUsed(*offer.room) * 4 < StorageOf(*offer.room) * 3) {
                continue;  // It has room to work on.
            }
            const std::int64_t count = std::min(spare, std::min(load, space) / SpaceOf(supply.good.kind));
            // Not for less than the courier costs.
            if (count <= 0 || offer.price * count * state_.settings.customs.exportPricePercent / 100 <= state_.trade.courierFee) {
                continue;
            }
            Delivery& delivery = AddDelivery(supply.good, count, offer.room->id, customs->id);
            delivery.quality = offer.quality;
            delivery.seller = offer.room->owner;
            delivery.buyer = offer.room->owner;
            space -= count * SpaceOf(supply.good.kind);
            if (space < load) {
                return;
            }
        }
    }
}

const Room* TradeRules::PlaceFor(const Item& item) {
    const Room* warehouse = nullptr;
    for (const Building& building : state_.city.buildings) {
        for (const Room& room : building.rooms) {
            const bool racks = IsWarehouse(room);
            // An office would take far more than it uses, and sells nothing.
            if (room.kind == RoomKind::Apartment || room.id == item.where || IsOffice(room)) {
                continue;
            }
            if (room.owner == item.owner &&
                (racks || std::ranges::contains(TargetsOf(state_.settings.items, room), Good{item.kind, item.design}, &GoodTarget::good))) {
                return &room;
            }
            if (racks && warehouse == nullptr &&
                StorageUsed(room) + (item.count * SpaceOf(item.kind)) <=
                    RoomForGoods(state_.settings.goods, room)) {
                warehouse = &room;
            }
        }
    }
    return warehouse;
}

}  // namespace mechapunk::sim
