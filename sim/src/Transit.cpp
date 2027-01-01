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
// Trains run at 30 km/h along the elevated lines.
constexpr double kRideMetersPerMinute = 500.0;

// Streets up to this long have their minutes in a table.
constexpr std::uint32_t kTableMeters = 16384;

// Out of a room, along the street, into a room, rounded up once as the route
// does: without the doors, commutes arrived a minute late (task Z, Z6).
// REQ-180
std::uint32_t WalkMinutes(std::uint32_t meters, double indoorBefore, double indoorAfter) {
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
        const double indoors = static_cast<double>(settings.indoorSeconds) / 60.0;
        walks_.clear();
        walks_.reserve(std::size_t{kTableMeters} * 4);
        for (std::uint32_t meters = 0; meters != kTableMeters; ++meters) {
            for (const double before : {0.0, indoors}) {
                for (const double after : {0.0, indoors}) {
                    walks_.push_back(
                        static_cast<std::uint16_t>(WalkMinutes(meters, before, after)));
                }
            }
        }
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

std::uint32_t FloorTimes::Walk(std::uint32_t meters, bool roomBefore, bool roomAfter) const {
    if (meters < kTableMeters) {
        return walks_[(std::size_t{meters} * 4) + (roomBefore ? 2U : 0U) + (roomAfter ? 1U : 0U)];
    }
    const double indoors = static_cast<double>(settings_.indoorSeconds) / 60.0;
    return WalkMinutes(meters, roomBefore ? indoors : 0.0, roomAfter ? indoors : 0.0);
}

void World::IndexRooms() {
    rooms_ = RoomIndex(state_.city);
    venueEnds_.clear();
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

// REQ-276
TripEnd World::EndOf(const RoomRef& place) {
    IndexStations();
    FloorTimes& times = floorTimes_.For(state_.settings.nav);
    const Room& room = *place.room;
    TripEnd end{.building = place.building,
                .corner = place.building->entrance.value,
                .floor = room.floor,
                .floorMinutes = room.kind == RoomKind::Square
                                    ? 1U  // Across the paving.
                                    : times.Minutes(place.building->floors, room.floor),
                // The way from a room to its floor's core, as `PlanRoute` walks
                // it; a ground-floor venue opens on the street.
                .indoors = room.floor != 0 || !CanVisit(room.kind) || room.kind == RoomKind::Customs};
    if (!nearestStation_.empty()) {
        const std::uint32_t meters = metersToStation_.at(end.corner);
        end.station = nearestStation_.at(end.corner);
        end.toStation = times.Walk(meters, end.indoors, false) + end.floorMinutes;
        end.fromStation = times.Walk(meters, false, end.indoors) + end.floorMinutes;
    }
    return end;
}

Trip World::PlanTrip(const RoomRef& from, const RoomRef& to, bool metroAllowed) {
    const TripEnd start = EndOf(from);
    const TripEnd end = EndOf(to);
    return PlanTrip(start, end, routes_.DistancesFrom(NodeId{start.corner}).at(end.corner),
                    metroAllowed);
}

Trip World::PlanTrip(const TripEnd& from, const TripEnd& to, std::uint32_t meters,
                     bool metroAllowed) {
    if (from.building == to.building) {
        const std::uint32_t floors =
            from.floor > to.floor ? from.floor - to.floor : to.floor - from.floor;
        // Even next door takes a minute.
        return {.minutes = std::max<std::uint32_t>(
                    1, floorTimes_.Minutes(from.building->floors, floors) +
                           floorTimes_.Walk(0, from.indoors, to.indoors))};
    }
    if (meters == RoutePlanner::kUnreachable) {
        throw std::logic_error("No route between buildings");
    }
    Trip trip{.minutes = std::max<std::uint32_t>(
                  1, floorTimes_.Walk(meters, from.indoors, to.indoors) + from.floorMinutes +
                         to.floorMinutes)};
    if (!metroAllowed || nearestStation_.empty() || from.station == to.station) {
        return trip;
    }
    const Tick onPlatform = state_.tick + from.toStation;
    const RideEstimate ride = rides_.Ask(metro_, from.station, to.station, onPlatform);
    if (!ride.found) {
        return trip;
    }
    const auto underground = static_cast<std::uint32_t>(ride.off - onPlatform);
    const std::uint32_t byMetro = from.toStation + underground + to.fromStation;
    if (byMetro < trip.minutes) {
        trip = {.minutes = byMetro,
                .metro = true,
                .fromStation = from.station,
                .viaStation = ride.via,
                .toStation = to.station,
                .minutesToStation = from.toStation,
                .minutesUnderground = underground};
    }
    return trip;
}

// REQ-337
std::uint32_t World::LeastMinutes(const TripEnd& from, const TripEnd& to, std::uint32_t meters, const Legs& legs) {
    const std::uint32_t onFoot = legs.Minutes(PlanTrip(from, to, meters, false), false);
    if (nearestStation_.empty() || from.station == to.station || from.building == to.building) {
        return onFoot;
    }
    // As if the train stood waiting and took no time.
    return std::min(onFoot, legs.Minutes({.minutes = from.toStation + to.fromStation, .metro = true}, false));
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
    return Legs(robot.body, state_.settings.body).Minutes(PlanTrip(from, to), strict);
}

Legs::Legs(const Body& body, const BodySettings& settings) noexcept
    : factorPercent_(WalkFactorPercent(body, settings)),
      broken_(!Part(body, BodyPart::Legs).lost &&
              Part(body, BodyPart::Legs).condition <= settings.brokenLegsCondition) {}

std::uint32_t Legs::Minutes(const Trip& trip, bool strict) const noexcept {
    constexpr std::uint32_t kLongestBrokenWalk = 10;
    if (strict && broken_ && !trip.metro && trip.minutes > kLongestBrokenWalk) {
        return kCannotTravel;
    }
    return factorPercent_ == 100 ? trip.minutes : ScaledForLegs(trip, factorPercent_).minutes;
}

// REQ-276
const std::vector<TripEnd>& World::VenueEnds(RoomKind kind) {
    if (settingsOfEnds_ != state_.settings.nav) {
        venueEnds_.clear();
        settingsOfEnds_ = state_.settings.nav;
    }
    if (const auto known = venueEnds_.find(kind); known != venueEnds_.end()) {
        return known->second;
    }
    const std::vector<RoomRef>& venues = rooms_.RoomsOfKind(kind);
    std::vector<TripEnd> ends;
    ends.reserve(venues.size());
    for (const RoomRef& venue : venues) {
        ends.push_back(EndOf(venue));
    }
    return venueEnds_.emplace(kind, std::move(ends)).first->second;
}

}  // namespace mechapunk::sim
