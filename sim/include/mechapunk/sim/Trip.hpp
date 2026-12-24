// A trip from room to room as it is estimated: on foot, or partly by metro.
// `World::PlanTrip` (Transit.cpp) works it out.
#pragma once

#include <cstdint>
#include <vector>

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

// The minutes it takes to change floors in a building of each height, by the
// stairs or an elevator, worked out once for a world's settings. A cache: never
// saved.
// REQ-272
class FloorTimes {
public:
    // The same table, for these settings: made afresh if it was for others.
    FloorTimes& For(const NavSettings& settings);
    // Minutes to change `floors` floors in a building of `buildingFloors`.
    [[nodiscard]] std::uint32_t Minutes(std::uint32_t buildingFloors, std::uint32_t floors);

private:
    NavSettings settings_;
    std::vector<std::uint32_t> minutes_;  // One more than the minutes; 0: not known yet.
};

// The trip with its walking minutes scaled by `factorPercent`, rounded up.
[[nodiscard]] Trip ScaledForLegs(Trip trip, std::uint32_t factorPercent) noexcept;

// Fare of a metro ride; a robot that cannot pay it all pays what it has.
inline constexpr std::uint32_t kMetroFare = 4;

}  // namespace mechapunk::sim
