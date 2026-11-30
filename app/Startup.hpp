#pragma once

// How the game starts: its command line, and the world it continues or begins.

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>

#include "mechapunk/sim/World.hpp"

namespace mechapunk {

struct Options {
    bool startNew{false};
    std::uint64_t seed{1};
    std::uint32_t robots{10000};
    std::filesystem::path savePath{"mechapunk-save.json"};
    // A robot to select and follow from the start, by id; 0 for none.
    std::uint64_t follow{0};
    // --plan-metro: a generated city of --robots robots, laid without a metro,
    // whose City Hall plans one night by night (sim::NetworkPlan).
    bool planMetro{false};
    // --town: a seed town that grows (sim::TownSettings), 30 robots unless --robots says.
    bool town{true};
    bool robotsGiven{false};
};

// The options, or nothing (and the usage logged) when an argument is wrong.
[[nodiscard]] std::optional<Options> ParseOptions(std::span<char*> arguments);

// Continues the saved world when there is one, otherwise starts a new city.
[[nodiscard]] sim::World LoadOrCreateWorld(const Options& options);

}  // namespace mechapunk
