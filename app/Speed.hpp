#pragma once

// REQ-346
// A speed as the pages of robots and trains show it.

#include <format>
#include <string>

namespace mechapunk {

// From meters a game minute to "4.8 km/h"; whole numbers from 10 on.
[[nodiscard]] inline std::string SpeedText(double metersPerMinute) {
    const double speed = metersPerMinute * 0.06;
    if (speed < 0.05) {
        return "0 km/h";
    }
    return speed < 9.95 ? std::format("{:.1f} km/h", speed) : std::format("{:.0f} km/h", speed);
}

}  // namespace mechapunk
