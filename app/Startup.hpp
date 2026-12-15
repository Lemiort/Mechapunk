#pragma once

// How the game starts: its command line, and the world it continues or begins.

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "mechapunk/sim/World.hpp"

namespace mechapunk {

// A time of day to light the city as, for --look-at.
struct LookAt {
    double minuteOfDay{};
    bool rain{false};
    // Close up: low over the city's middle, 40 m away, to see surfaces.
    bool close{false};
    // Inside: a habitat near the middle opened on its first flat floor.
    bool inside{false};
    // With the navigation debug lines on.
    bool navigation{false};
};

class CityView;

// The habitat of at least two floors nearest `near`, for a --look-at shot
// inside; none when the city has none.
[[nodiscard]] sim::EntityId HabitatNear(const CityView& city, glm::vec3 near);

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
    // --look-at 05:30,12:00,20:15r: light the city as at each time (r: in
    // rain), screenshot it toward the sun and away from it into
    // screenshots/look-HHMM[r]-toward.png and -away.png, then quit. The
    // simulation runs as usual; only the lighting and sky are set.
    std::vector<LookAt> lookAt;
};

// The options, or nothing (and the usage logged) when an argument is wrong.
[[nodiscard]] std::optional<Options> ParseOptions(std::span<char*> arguments);

// Continues the saved world when there is one, otherwise starts a new city.
[[nodiscard]] sim::World LoadOrCreateWorld(const Options& options);

}  // namespace mechapunk
