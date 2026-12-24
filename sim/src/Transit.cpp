// The metro: robots walk to the station nearest them, ride the trains of the
// timetable to the station nearest where they are going, changing lines once
// if they must, and walk on, whenever that is faster than walking all the
// way. Trains run from 05:00 to 01:00.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <stdexcept>

#include "mechapunk/sim/Venues.hpp"
#include "mechapunk/sim/World.hpp"

namespace mechapunk::sim {

namespace {
constexpr std::uint32_t kWalkingMetersPerMinute = 75;
// Trains run at 30 km/h along the elevated lines.
constexpr double kRideMetersPerMinute = 500.0;

// A room to its floor's core, as `PlanRoute` walks it (a ground-floor venue
// opens on the street).
double IndoorMinutes(const NavSettings& nav, const Room& room) {
    return room.floor == 0 && IsVenue(room.kind) ? 0.0
                                                 : static_cast<double>(nav.indoorSeconds) / 60.0;
}

// Out of a room, along the street, into a room, rounded up once as the route
// does: without the doors, commutes arrived a minute late (task Z, Z6).
// REQ-180
std::uint32_t WalkMinutes(std::uint32_t meters, double indoorBefore = 0.0,
                          double indoorAfter = 0.0) {
    const double minutes = indoorBefore +
                           (static_cast<double>(meters) / kWalkingMetersPerMinute) +
                           indoorAfter;
    return static_cast<std::uint32_t>(std::ceil(minutes - 1e-9));
}

// Minutes to change `floors` floors in a building of `buildingFloors`: the
// stairs, or where the building has an elevator, half a pass's wait (a car
// passes a floor once a cycle in each direction, and two cars halve that) and
// the ride, if that is quicker. An estimate: the route books the real one.
std::uint32_t WorkOutFloorMinutes(const NavSettings& nav, std::uint32_t buildingFloors,
                                  std::uint32_t floors) {
    const auto perMinute = static_cast<std::uint32_t>(nav.stairFloorsPerMinute);
    const std::uint32_t stairs = (floors + perMinute - 1) / perMinute;
    const ElevatorRules rules = RulesOf(nav);
    const std::uint32_t cars = CarsOf(buildingFloors, rules);
    if (floors == 0 || cars == 0) {
        return stairs;
    }
    const double perFloor = 1.0 / static_cast<double>(rules.floorsPerMinute) +
                            static_cast<double>(rules.stopSeconds) / 60.0;
    const double ride = CycleMinutes(buildingFloors, rules) /
                            (2.0 * static_cast<double>(cars)) +
                        static_cast<double>(floors) * perFloor;
    return std::min(stairs, static_cast<std::uint32_t>(std::ceil(ride)));
}
// Buildings below this many floors have a place in the table of floor minutes.
constexpr std::uint32_t kTableFloors = 128;
}  // namespace

// REQ-272
FloorTimes& FloorTimes::For(const NavSettings& settings) {
    if (minutes_.empty() || settings != settings_) {
        settings_ = settings;
        minutes_.assign(std::size_t{kTableFloors} * kTableFloors, 0);
    }
    return *this;
}

std::uint32_t FloorTimes::Minutes(std::uint32_t buildingFloors, std::uint32_t floors) {
    if (buildingFloors >= kTableFloors || floors >= kTableFloors) {
        return WorkOutFloorMinutes(settings_, buildingFloors, floors);
    }
    std::uint32_t& known = minutes_[(std::size_t{buildingFloors} * kTableFloors) + floors];
    if (known == 0) {
        known = WorkOutFloorMinutes(settings_, buildingFloors, floors) + 1;
    }
    return known - 1;
}

void World::IndexStations() {
    const std::vector<Station>& stations = state_.city.stations;
    if (!nearestStation_.empty() || stations.empty()) {
        return;
    }
    const std::size_t nodes = state_.city.nodes.size();
    nearestStation_.assign(nodes, 0);
    metersToStation_.assign(nodes, std::numeric_limits<std::uint32_t>::max());
    for (std::uint32_t node = 0; node < nodes; ++node) {
        for (std::uint32_t station = 0; station < stations.size(); ++station) {
            const auto meters = routes_.DistanceMeters(NodeId{node}, stations[station].node);
            if (meters && *meters < metersToStation_[node]) {
                metersToStation_[node] = *meters;
                nearestStation_[node] = station;
            }
        }
    }
}

RoomRef World::KnownRoom(EntityId room) const {
    const auto found = rooms_.Find(room);
    if (!found) {
        throw std::logic_error("Trip between unknown rooms");
    }
    return *found;
}

Trip World::PlanTrip(EntityId fromRoom, EntityId toRoom, bool metroAllowed) {
    return PlanTrip(KnownRoom(fromRoom), KnownRoom(toRoom), metroAllowed);
}

Trip World::PlanTrip(const RoomRef& from, const RoomRef& to, bool metroAllowed) {
    const NavSettings& nav = state_.settings.nav;
    FloorTimes& floorTimes = floorTimes_.For(nav);
    Trip trip;
    if (from.building == to.building) {
        const std::uint32_t floors = from.room->floor > to.room->floor
                                         ? from.room->floor - to.room->floor
                                         : to.room->floor - from.room->floor;
        // Even next door takes a minute.
        trip.minutes = std::max<std::uint32_t>(
            1, floorTimes.Minutes(from.building->floors, floors) +
                   WalkMinutes(0, IndoorMinutes(nav, *from.room),
                               IndoorMinutes(nav, *to.room)));
        return trip;
    }
    const NodeId start = from.building->entrance;
    const NodeId end = to.building->entrance;
    const auto meters = routes_.DistanceMeters(start, end);
    if (!meters) {
        throw std::logic_error("No route between buildings");
    }
    trip.minutes = std::max<std::uint32_t>(
        1, WalkMinutes(*meters, IndoorMinutes(nav, *from.room),
                       IndoorMinutes(nav, *to.room)) +
               floorTimes.Minutes(from.building->floors, from.room->floor) +
               floorTimes.Minutes(to.building->floors, to.room->floor));

    IndexStations();
    if (!metroAllowed || nearestStation_.empty()) {
        return trip;
    }
    const std::uint32_t board = nearestStation_.at(start.value);
    const std::uint32_t alight = nearestStation_.at(end.value);
    if (board == alight) {
        return trip;
    }
    const std::uint32_t toStation =
        WalkMinutes(metersToStation_.at(start.value),
                    IndoorMinutes(nav, *from.room)) +
        floorTimes.Minutes(from.building->floors, from.room->floor);
    const Tick onPlatform = state_.tick + toStation;
    const RideEstimate ride = rides_.Ask(metro_, board, alight, onPlatform);
    if (!ride.found) {
        return trip;
    }
    const auto underground = static_cast<std::uint32_t>(ride.off - onPlatform);
    const std::uint32_t fromStation =
        WalkMinutes(metersToStation_.at(end.value), 0.0,
                    IndoorMinutes(nav, *to.room)) +
        floorTimes.Minutes(to.building->floors, to.room->floor);
    const std::uint32_t byMetro = toStation + underground + fromStation;
    if (byMetro < trip.minutes) {
        trip = {.minutes = byMetro,
                .metro = true,
                .fromStation = board,
                .viaStation = ride.via,
                .toStation = alight,
                .minutesToStation = toStation,
                .minutesUnderground = underground};
    }
    return trip;
}

std::uint32_t World::TravelMinutes(EntityId fromRoom, EntityId toRoom) {
    return PlanTrip(fromRoom, toRoom).minutes;
}

Trip ScaledForLegs(Trip trip, std::uint32_t factorPercent) noexcept {
    const auto scaled = [&](std::uint32_t minutes) {
        return static_cast<std::uint32_t>((static_cast<std::uint64_t>(minutes) * factorPercent + 99) / 100);
    };
    const std::uint32_t walking = trip.minutes - trip.minutesUnderground;
    trip.minutes = scaled(walking) + trip.minutesUnderground;
    // The walk to the station is the first part of the walking, so it is
    // scaled the same way and never ends later than the whole trip does.
    trip.minutesToStation = scaled(trip.minutesToStation);
    return trip;
}

std::uint32_t World::TravelMinutesFor(const Robot& robot, EntityId fromRoom, EntityId toRoom,
                                      bool strict) {
    return TravelMinutesFor(robot, KnownRoom(fromRoom), KnownRoom(toRoom), strict);
}

std::uint32_t World::TravelMinutesFor(const Robot& robot, const RoomRef& from, const RoomRef& to,
                                      bool strict) {
    const Trip trip = PlanTrip(from, to);
    const BodySettings& settings = state_.settings.body;
    const PartState& legs = Part(robot.body, BodyPart::Legs);
    constexpr std::uint32_t kLongestBrokenWalk = 10;
    if (strict && !trip.metro && !legs.lost && legs.condition <= settings.brokenLegsCondition &&
        trip.minutes > kLongestBrokenWalk) {
        return kCannotTravel;
    }
    return ScaledForLegs(trip, WalkFactorPercent(robot.body, settings)).minutes;
}

}  // namespace mechapunk::sim
