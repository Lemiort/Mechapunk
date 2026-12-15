// The game's command line and the world it starts with (Startup.hpp).

#include "Startup.hpp"

#include <charconv>
#include <exception>
#include <expected>
#include <limits>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <utility>

#include <glm/geometric.hpp>
#include <spdlog/spdlog.h>

#include "CityView.hpp"
#include "LoadingScreen.hpp"

#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/Save.hpp"
#include "mechapunk/sim/Settings.hpp"

namespace mechapunk {

sim::EntityId HabitatNear(const CityView& city, glm::vec3 near) {
    sim::EntityId best;
    float bestDistance = std::numeric_limits<float>::max();
    for (const sim::Building& building : city.City().buildings) {
        if (building.kind != sim::BuildingKind::Habitat || building.floors < 2) {
            continue;
        }
        const float distance = glm::length(city.FloorCenter(building.id, 0) - near);
        if (distance < bestDistance) {
            bestDistance = distance;
            best = building.id;
        }
    }
    return best;
}

namespace {
// "HH:MM", then r (rain), c (close up), i (inside a habitat) or n (the
// navigation lines), in that order, comma separated: "05:30,20:15r,12:00cn".
std::optional<std::vector<LookAt>> ParseLookAt(std::string_view text) {
    std::vector<LookAt> looks;
    while (!text.empty()) {
        const auto comma = text.find(',');
        std::string_view item = text.substr(0, comma);
        text = comma == std::string_view::npos ? std::string_view{} : text.substr(comma + 1);
        LookAt look;
        if (item.ends_with('n')) {
            look.navigation = true;
            item.remove_suffix(1);
        }
        if (item.ends_with('i')) {
            look.inside = true;
            item.remove_suffix(1);
        }
        if (item.ends_with('c')) {
            look.close = true;
            item.remove_suffix(1);
        }
        if (item.ends_with('r')) {
            look.rain = true;
            item.remove_suffix(1);
        }
        int hours = 0;
        int minutes = 0;
        if (item.size() != 5 || item[2] != ':' ||
            std::from_chars(item.data(), item.data() + 2, hours).ec != std::errc{} ||
            std::from_chars(item.data() + 3, item.data() + 5, minutes).ec != std::errc{} ||
            hours < 0 || hours > 23 || minutes < 0 || minutes > 59) {
            return std::nullopt;
        }
        look.minuteOfDay = (hours * 60.0) + minutes;
        looks.push_back(look);
    }
    if (looks.empty()) {
        return std::nullopt;
    }
    return looks;
}
}  // namespace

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
        } else if (name == "--look-at" && hasValue) {
            auto looks = ParseLookAt(arguments[++index]);
            if (!looks) {
                spdlog::error("--look-at takes times like 05:30,20:15r,12:00c,21:00in");
                return std::nullopt;
            }
            options.lookAt = std::move(*looks);
        } else {
            spdlog::error(
                "Usage: mechapunk [--new] [--town] [--plan-metro] [--seed N] [--robots N] "
                "[--save FILE] [--follow ROBOT_ID] [--look-at HH:MM[r][c][i][n],...]");
            return std::nullopt;
        }
    }
    if (options.town && !options.robotsGiven) {
        options.robots = sim::kTownRobots;
    }
    return options;
}

sim::World LoadOrCreateWorld(const Options& options, const StatusSink& status) {
    if (!options.startNew && std::filesystem::exists(options.savePath)) {
        if (status) {
            status("Reading the save ...");
        }
        auto state = sim::LoadWorldFromFile(options.savePath);
        if (state && status) {
            status("Rebuilding the city ...");
        }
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
    if (status) {
        status("Generating a new city ...");
    }
    spdlog::info("Starting a new city: seed {}, {} robots", options.seed,
                 options.robots);
    sim::SimSettings settings = options.town ? sim::TownSettings() : sim::SimSettings{};
    settings.city.plannedMetro = options.planMetro ? 1 : 0;
    return sim::World::Generate({.seed = options.seed, .robots = options.robots, .settings = settings});
}

sim::World LoadWorldOnScreen(GLFWwindow& window, const Options& options) {
    LoadingScreen loading(window);

    // The world loads on a worker thread while this thread keeps the screen
    // alive: the GL context belongs to this thread, the load does not. The
    // worker reports each step into `progress` through the status sink; the
    // loop below shows the latest status and turns the spinner until the
    // load is done. `progress` is declared before the thread, so the thread
    // is joined - and its last writes to `progress` finish - before
    // `progress` is destroyed, even if a Show throws on the way out.
    struct Progress {
        std::mutex mutex;
        std::string status = "Starting ...";
        std::optional<sim::World> world;
        std::exception_ptr failure;
        bool finished = false;
    };
    Progress progress;
    std::jthread worker([&progress, &options] {
        try {
            progress.world = LoadOrCreateWorld(
                options, [&](std::string_view step) {
                    const std::scoped_lock lock(progress.mutex);
                    progress.status = step;
                });
        } catch (...) {
            progress.failure = std::current_exception();
        }
        const std::scoped_lock lock(progress.mutex);
        progress.finished = true;
    });

    // Every Show blocks on the swap with vsync on, so the loop turns the
    // spinner at the display's rate while the worker loads.
    while (true) {
        std::string status;
        bool finished;
        {
            const std::scoped_lock lock(progress.mutex);
            status = progress.status;
            finished = progress.finished;
        }
        loading.Show(status);
        if (finished) {
            break;
        }
    }
    // The join orders the worker's writes to the world and the failure
    // before the reads below.
    worker.join();

    if (progress.failure != nullptr) {
        std::rethrow_exception(progress.failure);
    }

    // The renderer and the city view are made inside the Game; the window
    // keeps this last frame until the first game frame.
    loading.Show("Preparing the game ...");
    return std::move(*progress.world);
}

}  // namespace mechapunk
