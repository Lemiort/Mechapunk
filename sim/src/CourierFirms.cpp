// Courier companies: how many depots and couriers the city needs, when a depot
// closes, and what a delivery costs (specs/012-goods-and-customs/, FR-025 and
// FR-026). Their firms are founded and wound up as venues' are
// (VenueFirms.cpp), their depots open in empty units (Units.cpp).
// REQ-325

#include <algorithm>
#include <cstdint>
#include <unordered_set>
#include <vector>

#include "mechapunk/sim/Economy.hpp"
#include "mechapunk/sim/World.hpp"

namespace mechapunk::sim {
namespace {

// Deliveries a day for each of its couriers at which a depot takes on more.
constexpr std::uint32_t kTripsForMore = 8;

}  // namespace

std::uint32_t PlacesOfDepot(const DeliverySettings& settings, std::int64_t robots, std::int64_t depots) {
    const std::int64_t couriers = (robots + settings.robotsPerCourier - 1) / settings.robotsPerCourier;
    return static_cast<std::uint32_t>(std::max<std::int64_t>(2, (couriers + depots - 1) / std::max<std::int64_t>(1, depots)));
}

std::int64_t DepotsFor(const DeliverySettings& settings, std::int64_t robots) {
    return std::max<std::int64_t>(1, (robots + settings.robotsPerDepot - 1) / settings.robotsPerDepot);
}

std::uint32_t World::DepotPlaces() const {
    const std::int64_t robots = std::ssize(state_.robots);
    return PlacesOfDepot(state_.settings.delivery, robots, DepotsFor(state_.settings.delivery, robots));
}

std::int64_t World::ReviewDepots(const std::unordered_set<std::uint64_t>& busy) {
    // What a delivery costs follows what the couriers cost, a credit a night.
    std::int64_t revenue = 0;
    std::int64_t costs = 0;
    for (const Organization& each : state_.economy.organizations) {
        if (each.sector == Sector::Delivery) {
            revenue += each.today.revenue;
            costs += each.today.wages + each.today.supplies + each.today.upkeep + each.today.rent + each.today.taxes;
        }
    }
    const std::int64_t usual = state_.settings.delivery.fee;
    std::int64_t& fee = state_.trade.courierFee;
    if (revenue < costs) {
        fee = std::min(usual * 4, fee + 1);
    } else if (revenue * 5 > costs * 6) {
        fee = std::max((usual + 3) / 4, fee - 1);
    }
    // A courier still out on a delivery keeps its depot open.
    std::unordered_set<std::uint64_t> out;
    for (const Robot& robot : state_.robots) {
        if (robot.patrol.IsValid()) {
            out.insert(robot.workspace.value);
        }
    }
    const std::int64_t wanted = DepotsFor(state_.settings.delivery, std::ssize(state_.robots));
    const std::uint32_t places = DepotPlaces();
    std::vector<EntityId> depots;
    for (const RoomRef& each : rooms_.RoomsOfKind(RoomKind::CourierDepot)) {
        depots.push_back(each.room->id);
    }
    std::int64_t left = std::ssize(depots);
    // Whether the couriers have their hands full: with more depots than work
    // each delivery would cost ever more (REQ-330).
    const bool busyCouriers = std::ranges::all_of(depots, [&](EntityId id) {
        const Room& depot = *rooms_.Find(id)->room;
        return depot.visits >= depot.capacity * kTripsForMore;
    });
    for (const EntityId id : depots) {
        Room& depot = MutableRoom(id);
        if (depot.visits >= depot.capacity * kTripsForMore || state_.trade.lateNights > 0) {
            depot.capacity = std::max(depot.capacity, places);
        }
        // One nobody needs closes, as a quiet venue does; never the last.
        depot.quietNights = depot.visits < depot.capacity ? depot.quietNights + 1 : 0;
        depot.visits = 0;
        if (left > wanted && depot.quietNights >= static_cast<std::uint32_t>(state_.settings.venues.closeAfterNights) &&
            !busy.contains(id.value) && !out.contains(id.value)) {
            CloseUnit(depot);
            --left;
        }
    }
    // Another one when deliveries wait too long two nights running.
    if (state_.trade.lateNights >= 2) {
        return std::max<std::int64_t>(1, wanted - left);  // Asked for until one opens (Units.cpp).
    }
    return left == 0 || busyCouriers ? std::max<std::int64_t>(0, wanted - left) : 0;
}

}  // namespace mechapunk::sim
