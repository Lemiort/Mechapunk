#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string>

#include "mechapunk/sim/GameTime.hpp"

namespace mechapunk {

// How long each game minute took, by kind of minute: `mechapunk-sim --speed`
// prints it (specs/003-simulation-speed/contracts/speed-report.md). A single
// time for a whole run hides the minutes that are slow for a reason of their
// own: midnight's bookkeeping and the half hours, when shifts end. REQ-270
enum class MinuteKind : std::uint8_t { Ordinary, Talks, HalfHour, Midnight };

// The kind of the minute that ends at `tick`.
[[nodiscard]] MinuteKind MinuteKindOf(sim::Tick tick) noexcept;

class SpeedReport {
public:
    using Duration = std::chrono::duration<double>;

    // What the report says about the city beside the times.
    struct City {
        std::size_t robots{}, buildings{}, stations{};
        // The time it took to generate or load it.
        Duration made{};
    };

    // A step that ended at `tick` and took `time`.
    void Add(sim::Tick tick, Duration time) noexcept;

    [[nodiscard]] std::string Text(const City& city) const;

private:
    struct Line {
        std::uint64_t minutes{};
        Duration total{}, worst{};
    };
    std::array<Line, 4> lines_;  // By `MinuteKind`.
};

// The most memory the process has held at once, in bytes; 0 when the system
// does not say.
[[nodiscard]] std::uint64_t PeakMemoryBytes() noexcept;

}  // namespace mechapunk
