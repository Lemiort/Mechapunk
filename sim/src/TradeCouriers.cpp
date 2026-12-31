// A courier's shift: from its depot to the seller, to the buyer, and on to the
// next delivery (specs/012-goods-and-customs/, FR-014, FR-015, FR-020 and
// FR-026). Its legs are walked on the clock, as an officer's patrol is:
// `Robot::patrol` names the room it is on the way to or in.
// REQ-325

#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

#include "TradeRules.hpp"
#include "mechapunk/sim/Venues.hpp"

namespace mechapunk::sim {

bool TradeRules::IsCourier(const Robot& robot) const {
    const auto job = world_.rooms_.Find(robot.workspace);
    return job && job->room->kind == RoomKind::CourierDepot;
}

std::int64_t TradeRules::Shift(EntityId from, const Delivery& delivery, ItemPlace place, EntityId where, EntityId to) {
    std::int64_t left = delivery.count;
    // A copy: goods leave the list as they go.
    const std::vector<std::uint32_t> there = At(from);
    for (const std::uint32_t at : there) {
        if (left == 0) {
            break;
        }
        Item& item = state_.items[at];
        if (item.count == 0 || item.kind != delivery.kind || item.design != delivery.design ||
            item.quality != delivery.quality || item.owner != delivery.seller || item.condition != 1000 || item.place == ItemPlace::Worn || item.place == ItemPlace::Inside) {
            continue;
        }
        Item some = item;
        some.count = static_cast<std::uint32_t>(std::min<std::int64_t>(left, item.count));
        left -= some.count;
        if (!RulesOf(item.kind).stacks) {
            Move(item, place, where, to);  // It stays the thing it is.
            continue;
        }
        if (some.count == item.count) {
            Remove(item);
        } else {
            item.count -= some.count;
        }
        some.place = place;
        some.where = where;
        some.owner = to;
        Put(std::move(some));
    }
    return delivery.count - left;
}

bool TradeRules::Load(Robot& robot, Delivery& delivery) {
    const std::int64_t loaded = Shift(delivery.from, delivery, ItemPlace::Held, robot.id, delivery.seller);
    if (loaded == 0) {
        return false;  // Sold with the property, or gone.
    }
    delivery.price = delivery.price * loaded / delivery.count;
    delivery.count = loaded;
    delivery.state = DeliveryState::Carrying;
    return true;
}

bool TradeRules::Unload(Robot& robot, Delivery& delivery) {
    const auto place = world_.rooms_.Find(delivery.to);
    const bool abroad = place && place->room->kind == RoomKind::Customs;
    if (delivery.returned) {
        if (place && place->room->kind != RoomKind::VacantStore) {
            Shift(robot.id, delivery, ItemPlace::Room, delivery.to, abroad ? delivery.seller : place->room->owner);
        } else {
            WriteOffLoad(robot, delivery);  // Nobody is there any more.
        }
        return true;
    }
    Organization* buyer = world_.MutableOrganization(delivery.buyer);
    Organization* seller = world_.MutableOrganization(delivery.seller);
    const auto depot = world_.rooms_.Find(robot.workspace);
    if (!place || place->room->kind == RoomKind::VacantStore || buyer == nullptr || seller == nullptr || !IsOpen(*seller) || !depot ||
        (!abroad && place->room->owner != delivery.buyer) ||
        (delivery.price > 0 && buyer->credits < delivery.price + state_.trade.courierFee)) {
        return false;
    }
    Shift(robot.id, delivery, ItemPlace::Room, delivery.to, delivery.buyer);
    if (delivery.price > 0) {
        world_.Pay(delivery.buyer, delivery.seller, delivery.price);
        seller->today.revenue += delivery.price;
        if (const auto from = world_.rooms_.Find(delivery.from); from && MakesGoods(*from->room)) {
            state_.trade.today.makerIncome += delivery.price;
        } else if (from && IsWarehouse(*from->room)) {
            // REQ-330
            const std::int64_t cost = delivery.count * std::max<std::int64_t>(1, PriceOf(Item{.kind = delivery.kind, .quality = delivery.quality}));
            WarehouseDay& books = BooksOfWarehouse(state_.trade, from->building->id).today;
            books.sales += delivery.price;
            books.income += std::max<std::int64_t>(0, delivery.price - cost);
        }
    }
    // What was paid for already is brought for what its owner has.
    const std::int64_t fee = std::clamp<std::int64_t>(buyer->credits, 0, state_.trade.courierFee);
    if (fee > 0) {
        world_.Pay(delivery.buyer, depot->room->owner, fee);
        world_.MutableOrganization(depot->room->owner)->today.revenue += fee;
        state_.trade.today.courierFees += fee;
        if (IsWarehouse(*place->room)) {
            BooksOfWarehouse(state_.trade, place->building->id).today.fees += fee;
        }
    }
    if (!abroad) {
        BookGoods(*buyer, delivery.price + fee, delivery.price > 0 ? delivery.count * CostOf(delivery.kind) : 0);
        Today(delivery.kind).delivered += delivery.count;
    } else {
        buyer->today.supplies += fee;
    }
    ++state_.trade.today.deliveries;
    if (state_.tick <= delivery.orderedAt + (static_cast<Tick>(state_.settings.delivery.lateHours) * kMinutesPerHour)) {
        ++state_.trade.today.deliveriesInTime;
    }
    ++world_.MutableRoom(depot->room->id).visits;
    return true;
}

EntityId TradeRules::TakeNext(Robot& robot, Tick shiftEnd) {
    if (WorkingHands(robot, state_.settings.body) == 0) {
        return {};
    }
    // Only so many ways that do not fit are planned.
    constexpr std::size_t kTries = 12;
    const Room* customs = CustomsRoom();
    const Legs legs(robot.body, state_.settings.body);
    const auto minutes = [&](EntityId from, EntityId to) {
        return from == to ? 0U : legs.Minutes(world_.PlanTrip(from, to, false), false);
    };
    const Tick handling = 2 * static_cast<Tick>(state_.settings.delivery.handlingMinutes);
    std::vector<Delivery>& deliveries = state_.trade.deliveries;
    // What the city needs first, then what it sells abroad.
    for (const bool abroad : {false, true}) {
        std::vector<std::pair<EntityId, EntityId>> tooFar;
        for (Delivery& each : deliveries) {
            if (each.state != DeliveryState::Waiting || (customs != nullptr && each.to == customs->id) != abroad) {
                continue;
            }
            if (std::ranges::contains(tooFar, std::pair{each.from, each.to})) {
                continue;
            }
            if (state_.tick + minutes(robot.location, each.from) + minutes(each.from, each.to) + handling > shiftEnd) {
                tooFar.emplace_back(each.from, each.to);
                if (tooFar.size() == kTries) {
                    break;
                }
                continue;
            }
            // And what else goes the same way, as much as its arms hold.
            std::int64_t space = std::max<std::int64_t>(SpaceOf(each.kind) * each.count, state_.settings.delivery.loadUnits);
            const EntityId from = each.from;
            const EntityId to = each.to;
            for (Delivery& other : deliveries) {
                if (other.state == DeliveryState::Waiting && other.from == from && other.to == to && !(other.id < each.id) &&
                    other.count * SpaceOf(other.kind) <= space) {
                    space -= other.count * SpaceOf(other.kind);
                    other.state = DeliveryState::Collecting;
                    other.courier = robot.id;
                }
            }
            return from;
        }
    }
    return {};
}

bool TradeRules::Courier(Robot& robot) {
    if (!IsCourier(robot)) {
        return false;
    }
    std::vector<Delivery>& deliveries = state_.trade.deliveries;
    EntityId next;
    std::vector<EntityId> done;
    for (Delivery& each : deliveries) {
        if (each.courier != robot.id) {
            continue;
        }
        if (each.state == DeliveryState::Collecting) {
            if (robot.location != each.from) {
                next = each.from;
            } else if (Load(robot, each)) {
                next = each.to;
            } else {
                done.push_back(each.id);
            }
        } else if (robot.location != each.to) {
            next = each.to;
        } else if (Unload(robot, each)) {
            done.push_back(each.id);
        } else {
            // Nobody pays for it: back to where it came from, if that stands.
            if (!world_.rooms_.Find(each.from)) {
                WriteOffLoad(robot, each);
                done.push_back(each.id);
                continue;
            }
            std::swap(each.from, each.to);
            each.returned = true;
            each.price = 0;
            each.buyer = each.seller;
            next = each.to;
        }
    }
    std::erase_if(deliveries, [&](const Delivery& each) { return std::ranges::contains(done, each.id); });
    if (!next.IsValid()) {
        PutDown(robot, HeldItem::Load, HeldItem::Load);
        const Tick shiftEnd = robot.shiftStartsAt + world_.ShiftOf(robot).lengthMinutes;
        if (state_.tick >= shiftEnd) {
            return false;
        }
        next = TakeNext(robot, shiftEnd);
        if (!next.IsValid()) {
            if (robot.location == robot.workspace) {
                // Orders are made on the hour.
                robot.patrol = {};
                robot.nextActionAt = std::min(shiftEnd, ((state_.tick / kMinutesPerHour) + 1) * kMinutesPerHour);
                return true;
            }
            next = robot.workspace;
        }
    } else if (std::ranges::any_of(deliveries, [&](const Delivery& each) {
                   return each.courier == robot.id && each.state == DeliveryState::Carrying;
               })) {
        while (FreeHands(robot, state_.settings.body) > 0) {
            PickUp(robot, HeldItem::Load, state_.settings.body);
        }
    }
    robot.patrol = next;
    if (next == robot.location) {
        robot.nextActionAt = state_.tick + static_cast<Tick>(state_.settings.delivery.handlingMinutes);
        return true;
    }
    world_.StartWalk(robot, next);
    return true;
}

void TradeRules::WriteOffLoad(const Robot& robot, const Delivery& delivery) {
    const std::vector<std::uint32_t> there = At(robot.id);
    for (const std::uint32_t at : there) {
        Item& item = state_.items[at];
        if (item.place == ItemPlace::Held && item.owner == delivery.seller && item.kind == delivery.kind && item.design == delivery.design) {
            Today(item.kind).writtenOff += item.count;
            Remove(item);
        }
    }
}

void TradeRules::DropLoad(const Robot& robot) {
    std::vector<Delivery>& deliveries = state_.trade.deliveries;
    for (Delivery& each : deliveries) {
        if (each.courier != robot.id) {
            continue;
        }
        if (each.state == DeliveryState::Collecting) {
            each.state = DeliveryState::Waiting;
            each.courier = {};
            continue;
        }
        const EntityId home = each.returned ? each.to : each.from;
        const auto place = world_.rooms_.Find(home);
        if (place && place->room->kind != RoomKind::VacantStore) {
            Shift(robot.id, each, ItemPlace::Room, home,
                  place->room->kind == RoomKind::Customs ? each.seller : place->room->owner);
            continue;
        }
        WriteOffLoad(robot, each);
    }
    std::erase_if(deliveries, [&](const Delivery& each) { return each.courier == robot.id && each.state == DeliveryState::Carrying; });
}

}  // namespace mechapunk::sim
