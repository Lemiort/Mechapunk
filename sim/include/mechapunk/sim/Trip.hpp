// A trip from room to room as it is estimated: on foot, or partly by metro.
// `World::PlanTrip` (Transit.cpp) works it out.
#pragma once

#include <cstdint>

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
};

// The trip with its walking minutes scaled by `factorPercent`, rounded up.
[[nodiscard]] Trip ScaledForLegs(Trip trip, std::uint32_t factorPercent) noexcept;

// Fare of a metro ride; a robot that cannot pay it all pays what it has.
inline constexpr std::uint32_t kMetroFare = 4;

}  // namespace mechapunk::sim
