// A trip from room to room as it is estimated: on foot, or partly by metro.
// `World::PlanTrip` (Transit.cpp) works it out.
#pragma once

#include <cstdint>
#include <vector>

#include "mechapunk/sim/Body.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Settings.hpp"

namespace mechapunk::sim {

// How to get from one room to another: on foot, or partly by metro.
struct Trip {
    std::uint32_t minutes{};  // Door to door.
    bool metro{false};
    std::uint32_t fromStation{};  // Indices into City::stations.
    std::uint32_t viaStation{};   // Where it changes lines; toStation if not.
    std::uint32_t toStation{};
    std::uint32_t minutesToStation{};    // Walk and stairs to the station.
    // From reaching the platform to getting off the last train: waiting,
    // riding and changing.
    std::uint32_t minutesUnderground{};

    bool operator==(const Trip&) const = default;
};

// One end of a trip: what the estimate has to know about a room, whoever goes
// there and wherever from.
// REQ-276
struct TripEnd {
    const Building* building{};
    std::uint32_t corner{};  // Node of the street the building opens on.
    std::uint32_t floor{};
    std::uint32_t floorMinutes{};  // From the street to its floor.
    bool indoors{false};           // Has a way to walk on its floor.
    std::uint32_t station{};       // The nearest to its corner, if there is any.
    std::uint32_t toStation{};     // Minutes from the room to that platform,
    std::uint32_t fromStation{};   // and from there to the room.
};

// The minutes it takes to change floors in a building of each height, by the
// stairs or an elevator, and to walk along the streets, worked out once for a
// world's settings. A cache: never saved.
// REQ-272
class FloorTimes {
public:
    // The same table, for these settings: made afresh if it was for others.
    FloorTimes& For(const NavSettings& settings);
    // Minutes to change `floors` floors in a building of `buildingFloors`.
    [[nodiscard]] std::uint32_t Minutes(std::uint32_t buildingFloors, std::uint32_t floors);
    // Minutes to walk `meters` of street, rounded up, with the way from the
    // room before it and the way to the room after it.
    [[nodiscard]] std::uint32_t Walk(std::uint32_t meters, bool roomBefore, bool roomAfter) const;

private:
    NavSettings settings_;
    std::vector<std::uint32_t> minutes_;  // One more than the minutes; 0: not known yet.
    std::vector<std::uint16_t> walks_;    // Four for each meter.
};

// The trip with its walking minutes scaled by `factorPercent`, rounded up.
[[nodiscard]] Trip ScaledForLegs(Trip trip, std::uint32_t factorPercent) noexcept;

// What a robot's legs make of a trip, worked out once for many trips.
// REQ-276
class Legs {
public:
    Legs(const Body& body, const BodySettings& settings) noexcept;
    // Minutes the trip takes on them; strict: broken legs give kCannotTravel
    // for a long walk.
    [[nodiscard]] std::uint32_t Minutes(const Trip& trip, bool strict) const noexcept;

private:
    std::uint32_t factorPercent_;
    bool broken_;
};

// Fare of a metro ride; a robot that cannot pay it all pays what it has.
inline constexpr std::uint32_t kMetroFare = 4;

}  // namespace mechapunk::sim
