// The game's command line and the world it starts with (Startup.hpp).

#include "Startup.hpp"

#include <algorithm>
#include <charconv>
#include <exception>
#include <expected>
#include <format>
#include <fstream>
#include <limits>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

#include <GLFW/glfw3.h>
#include <glm/geometric.hpp>
#include <spdlog/spdlog.h>

#include "BootAssets.hpp"
#include "RobotStore.hpp"
#include "CityView.hpp"
#include "GameRenderer.hpp"
#include "LoadingScreen.hpp"
#include "Platform.hpp"
#include "UpdateFiles.hpp"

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
// The save's head the version pre-check reads (decision 17): the writer
// pins format, version and gameVersion near the top, so a fraction of a
// kilobyte covers any save.
constexpr std::size_t kSaveHeadBytes = 512;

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

// "X,Z,YAW,DISTANCE,PITCH", exactly five numbers: the orbit point, the
// viewing direction in degrees, the distance and the pitch in degrees.
std::optional<CameraPose> ParseCameraPose(std::string_view text) {
    if (std::count(text.begin(), text.end(), ',') != 4) {
        return std::nullopt;
    }
    CameraPose pose;
    float* fields[] = {&pose.x, &pose.z, &pose.yaw, &pose.distance, &pose.pitch};
    for (float* field : fields) {
        const auto comma = text.find(',');
        const std::string_view item = text.substr(0, comma);
        const auto [end, error] =
            std::from_chars(item.data(), item.data() + item.size(), *field);
        if (error != std::errc{} || end != item.data() + item.size()) {
            return std::nullopt;
        }
        text = text.substr(comma + 1);
    }
    return pose;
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
            options.saveGiven = true;
        } else if (name == "--follow" && hasValue && parse(options.follow)) {
        } else if (name == "--look-at" && hasValue) {
            auto looks = ParseLookAt(arguments[++index]);
            if (!looks) {
                spdlog::error("--look-at takes times like 05:30,20:15r,12:00c,21:00in");
                return std::nullopt;
            }
            options.lookAt = std::move(*looks);
        } else if (name == "--camera" && hasValue) {
            auto pose = ParseCameraPose(arguments[++index]);
            if (!pose) {
                spdlog::error("--camera takes X,Z,YAW,DIST,PITCH like 8,7,35,22,40");
                return std::nullopt;
            }
            options.cameraPose = std::move(*pose);
        } else {
            spdlog::error(
                "Usage: mechapunk [--new] [--town] [--plan-metro] [--seed N] [--robots N] "
                "[--save FILE] [--follow ROBOT_ID] [--look-at HH:MM[r][c][i][n],...] "
                "[--camera X,Z,YAW,DIST,PITCH]");
            return std::nullopt;
        }
    }
    if (options.town && !options.robotsGiven) {
        options.robots = sim::kTownRobots;
    }
    if (!options.saveGiven) {
        options.savePath = DefaultSavePath();
    }
    return options;
}

namespace {

// The one-time pickup of task AJ: the save used to live in the working
// directory, next to the game. When the game would continue, the resolved
// save does not exist, --save was not given and the working directory holds
// the old save, move it to the user data directory - one source of truth
// beats two diverging copies. Rename when the file system allows; copy and
// delete when the two folders sit on different volumes. A failed move logs
// and the game starts a new city, as an unreadable save does.
void PickUpWorkingDirectorySave(const Options& options) {
    if (options.startNew || options.saveGiven) {
        return;
    }
    const std::filesystem::path legacy{kLegacySaveName};
    if (legacy == options.savePath || std::filesystem::exists(options.savePath) ||
        !std::filesystem::exists(legacy)) {
        return;
    }
    std::error_code ec;
    std::filesystem::rename(legacy, options.savePath, ec);
    if (ec) {
        std::error_code copyError;
        std::filesystem::copy_file(legacy, options.savePath, {}, copyError);
        if (copyError) {
            spdlog::error("Cannot move {} to {}: {}; starting a new city.",
                          legacy.string(), options.savePath.string(),
                          copyError.message());
            return;
        }
        std::error_code removeError;
        std::filesystem::remove(legacy, removeError);
        if (removeError) {
            spdlog::warn(
                "Moved {} to {} but the working-directory copy stays: {}",
                legacy.string(), options.savePath.string(),
                removeError.message());
            return;
        }
    }
    spdlog::info("Moved {} to {}.", legacy.string(), options.savePath.string());
}

}  // namespace

sim::World LoadOrCreateWorld(const Options& options, const StatusSink& status) {
    PickUpWorkingDirectorySave(options);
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

SaveStanding ReadSaveStanding(const Options& options) {
    // The save's path: the resolved one, or the working-directory one the
    // pickup would move (the old SaveAvailable's shape, decision 17
    // carrying the version along).
    std::filesystem::path path;
    if (std::filesystem::exists(options.savePath)) {
        path = options.savePath;
    } else if (!options.saveGiven &&
               std::filesystem::exists(kLegacySaveName)) {
        path = kLegacySaveName;
    } else {
        return {.state = SaveState::None, .version = std::nullopt};
    }
    // The version from the file's head - sim::ParseSaveVersion reads it
    // without parsing the city; a head that cannot be read leaves the
    // boot to refuse the file.
    std::ifstream file(path, std::ios::binary);
    std::string head(kSaveHeadBytes, '\0');
    file.read(head.data(), static_cast<std::streamsize>(head.size()));
    head.resize(static_cast<std::size_t>(file.gcount()));
    const std::optional<std::uint64_t> version =
        file ? sim::ParseSaveVersion(head) : std::nullopt;
    return {.state = SaveStateFor(version, sim::kOldestSupportedSaveVersion,
                                  sim::kCurrentSaveVersion),
            .version = version};
}

void SpawnUpdaterIfStaged() {
    // Decision 14: the update applies when the game closes. When the marker
    // stands under this install's update folder (decision 20: the folder
    // the install's own key stands under, so two installs never share a
    // marker), spawn the updater exe detached with the paths and this
    // process's id: it waits for the process to exit - so the mirror never
    // runs while the install folder holds an open file - then mirrors the
    // staging payload, replaces its own exe (decision 16), cleans the
    // staging it no longer needs and clears the marker.
    const std::filesystem::path exeFolder = ExeFolder();
    const std::filesystem::path updateDirectory =
        UpdateDirectoryFor(UserDataDirectory(), exeFolder);
    const std::filesystem::path markerPath = updateDirectory / kUpdateMarkerName;
    std::error_code ec;
    if (!std::filesystem::exists(markerPath, ec)) {
        return;
    }
    const std::vector<std::string> arguments = {
        "--staging", (updateDirectory / kUpdateStagingName).string(),
        "--install", exeFolder.string(),
        "--marker", markerPath.string(),
        "--pid", std::to_string(CurrentProcessId()),
    };
    if (SpawnDetached(exeFolder / kUpdaterExeName, arguments)) {
        spdlog::info("Update: staged - the updater applies it when the game "
                     "closes.");
    } else {
        spdlog::warn("Update: the updater did not start; the marker stays "
                     "for the next clean exit.");
    }
}

// REQ-198
BootResult LoadWorldOnScreen(GLFWwindow& window, const Options& options) {
    auto screen = std::make_unique<LoadingScreen>(window);
    LoadingScreen& loading = *screen;

    // The boot's assets load on NEE's loader workers beside the world
    // worker below: asset import and city generation are independent, so
    // they overlap instead of following each other. The assets are
    // declared before the loader that fills them, so the loader's
    // destructor joins its workers before the payloads they write are
    // destroyed (the loader's rule).
    BootAssets assets;
    AsyncAssetLoader loader;
    EnqueueBootAssets(loader, assets);

    // The world loads on a worker thread while this thread keeps the screen
    // alive: the GL context belongs to this thread, the load does not. The
    // worker reports each step into `progress` through the status sink; the
    // loop below shows the latest status and turns the spinner until the
    // load is done. `progress` is declared before the thread, so the thread
    // is joined - and its last writes to `progress` finish - before
    // `progress` is destroyed, even if a Show throws on the way out.
    // REQ-201
    struct Progress {
        std::mutex mutex;
        std::string status = "Starting ...";
        std::optional<sim::World> world;
        std::exception_ptr failure;
        bool finished = false;
    };
    Progress progress;
    // REQ-200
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

    // The renderer is made empty under the boot window's size, with the
    // store's address: the window's GL context exists under it the whole
    // boot, and the loading screen's Show stays the only drawer while it
    // runs. Its GL steps - the shaders and pipelines, the texture uploads
    // and the primitive meshes - run one per frame below, once the world
    // and the loader are done: the steps read the store's decoded images
    // and models, so they wait for the loader to deliver them, and their
    // labels follow the world worker's step and the loader's done over
    // total on the screen, as the design's order says. The steps are the
    // renderer's last readers of the store - the city's models are not
    // theirs, they stay for the CityView in the Game - so once they are
    // spent the renderer may move on, its pointer to the store never read
    // again.
    int width = 0;
    int height = 0;
    glfwGetFramebufferSize(&window, &width, &height);
    GameRenderer renderer(width, height, &assets);
    const std::vector<GameRenderer::GlStep> glSteps = renderer.GlSteps();
    std::size_t nextGlStep = 0;

    // Every Show blocks on the swap with vsync on, so the loop turns the
    // spinner at the display's rate while the world loads and the loader
    // delivers: it shows the world worker's step while it runs, then the
    // loader's done over total, then each GL step's label as the steps
    // run one per frame, and is done when the world is done, the loader
    // is done and the steps are spent.
    // REQ-225
    while (true) {
        // Decoded data only changes hands here, so many deliveries a frame
        // cost little (REQ-281).
        loader.Poll(32);
        const AsyncAssetLoader::Status assetStatus = loader.GetStatus();
        const bool assetsDone = assetStatus.done == assetStatus.total;
        std::string status;
        bool worldFinished;
        bool worldFailed;
        {
            const std::scoped_lock lock(progress.mutex);
            status = progress.status;
            worldFinished = progress.finished;
            worldFailed = progress.failure != nullptr;
        }
        if (!worldFinished) {
            loading.Show(status);
        } else if (!assetsDone) {
            loading.Show(std::format("Loading assets ... {}/{}",
                                     assetStatus.done, assetStatus.total));
        } else if (worldFailed || assets.FirstRequiredFailure() != nullptr) {
            // A failure landed - the world's or a required file's: once
            // one has, the remaining steps are moot, and some cannot even
            // run without what failed (the demo's bootError_ check says
            // as much), so the loop ends here and the throw below ends
            // the boot on the failure, as AH3's path does.
            break;
        } else if (nextGlStep < glSteps.size()) {
            // One GL step per frame after the poll, as the NEE demo does:
            // the step runs before this frame is drawn, and its label is
            // what the screen shows for it. A step that throws ends the
            // boot as a required failure: the exception leaves this
            // function, for main to log and exit on.
            glSteps[nextGlStep].run();
            loading.Show(glSteps[nextGlStep].label);
            ++nextGlStep;
        } else if (assets.robots &&
                   !assets.robots->Build(*renderer.Assets().palette, 3)) {
            // REQ-281
            loading.Show(std::format("Building robots ... {}/{}",
                                     assets.robots->Built(),
                                     assets.robots->PartCount()));
        } else {
            break;
        }
    }
    // The join orders the worker's writes to the world and the failure
    // before the reads below.
    worker.join();

    if (progress.failure != nullptr) {
        std::rethrow_exception(progress.failure);
    }
    // A required file's failure ends the boot as today's LoadTexture throw
    // does: it leaves this function as an exception, and main logs it and
    // exits. The optional failures already warned per file when they
    // landed; nothing more to do here.
    // REQ-220
    if (const BootFailure* failure = assets.FirstRequiredFailure()) {
        throw std::runtime_error(failure->path + ": " + failure->reason);
    }

    // The city view is made inside the Game, from the finished renderer
    // and the store's models; the window keeps this last frame until the
    // first game frame.
    // REQ-197
    loading.Show("Preparing the game ...");
    return BootResult{.world = std::move(*progress.world),
                      .assets = std::move(assets),
                      .renderer = std::move(renderer),
                      .screen = std::move(screen)};
}

}  // namespace mechapunk
