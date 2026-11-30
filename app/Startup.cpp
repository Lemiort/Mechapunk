// The game's command line and the world it starts with (Startup.hpp).

#include "Startup.hpp"

#include <charconv>
#include <expected>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

#include <spdlog/spdlog.h>

#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/Save.hpp"
#include "mechapunk/sim/Settings.hpp"

namespace mechapunk {

std::optional<Options> ParseOptions(std::span<char*> arguments) {
    Options options;
    for (std::size_t index = 1; index < arguments.size(); ++index) {
        const std::string_view name = arguments[index];
        const bool hasValue = index + 1 < arguments.size();
        const auto parse = [&](auto& value) {
            const std::string_view text = arguments[++index];
            const auto [end, error] =
                std::from_chars(text.data(), text.data() + text.size(), value);
            return error == std::errc{} && end == text.data() + text.size();
        };
        if (name == "--new") {
            options.startNew = true;
        } else if (name == "--seed" && hasValue && parse(options.seed)) {
            options.startNew = true;
        } else if (name == "--town") {
            options.town = true;
            options.startNew = true;
        } else if (name == "--plan-metro") {
            options.planMetro = true;
            options.town = false;
            options.startNew = true;
        } else if (name == "--robots" && hasValue && parse(options.robots) &&
                   options.robots > 0) {
            options.startNew = true;
            options.robotsGiven = true;
        } else if (name == "--save" && hasValue) {
            options.savePath = arguments[++index];
        } else if (name == "--follow" && hasValue && parse(options.follow)) {
        } else {
            spdlog::error(
                "Usage: mechapunk [--new] [--town] [--plan-metro] [--seed N] [--robots N] "
                "[--save FILE] [--follow ROBOT_ID]");
            return std::nullopt;
        }
    }
    if (options.town && !options.robotsGiven) {
        options.robots = sim::kTownRobots;
    }
    return options;
}

sim::World LoadOrCreateWorld(const Options& options) {
    if (!options.startNew && std::filesystem::exists(options.savePath)) {
        auto state = sim::LoadWorldFromFile(options.savePath);
        std::expected<sim::World, std::string> world =
            state ? sim::World::FromState(std::move(*state))
                  : std::unexpected(state.error());
        if (world) {
            spdlog::info("Continuing {} at {}", options.savePath.string(),
                         sim::FormatTime(world->CurrentTick()));
            return std::move(*world);
        }
        // Keep the unreadable save for inspection instead of overwriting it.
        std::filesystem::path broken = options.savePath;
        broken += ".broken";
        std::error_code renameError;
        std::filesystem::rename(options.savePath, broken, renameError);
        spdlog::error(
            "Cannot continue {}: {}. Moved it to {} and started a new city.",
            options.savePath.string(), world.error(), broken.string());
    }
    spdlog::info("Starting a new city: seed {}, {} robots", options.seed,
                 options.robots);
    sim::SimSettings settings = options.town ? sim::TownSettings() : sim::SimSettings{};
    settings.city.plannedMetro = options.planMetro ? 1 : 0;
    return sim::World::Generate({.seed = options.seed, .robots = options.robots, .settings = settings});
}

}  // namespace mechapunk
