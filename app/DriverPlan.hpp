#pragma once

// The plan of a metro driver's shift, as the view walks it (CityDrivers.cpp).

#include <cstdint>
#include <optional>

#include "mechapunk/sim/Ids.hpp"
#include "mechapunk/sim/Metro.hpp"

namespace mechapunk {

// A metro driver's shift: crew room to its line's first platform, into
// the cab, driving until its last stop there before the shift ends, then
// back. Planned once per shift; nothing when it has no train.
struct DriverPlan {
    std::uint32_t line{};
    std::uint32_t station{};
    std::uint32_t platform{};  // Its first stop's: the first station, up track.
    sim::EntityId room;
    sim::EntityId building;
    double leaves{};      // Out of the crew room.
    double onPlatform{};  // Waiting for the doors to open.
    sim::DriverRun run;
    double back{};        // In the crew room again.
    // Takes its train out of the shed then (the day's first run), and puts
    // it away, standing in its siding, then (the last); -1 for neither.
    double fromShed{-1.0};
    double intoShed{-1.0};
};
struct CachedDriverPlan {
    double clockIn{};
    std::uint32_t rank{};
    std::optional<DriverPlan> plan;
};

}  // namespace mechapunk
