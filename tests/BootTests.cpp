// The start of a game, whole: the loading screen, the renderer and the city's
// meshes in a hidden window. Needs a graphics card with OpenGL 4.6, so ctest
// runs it under the label gl (CI leaves it out), from the folder the game runs in.

#include <glad/gl.h>
// glad goes first
#include <GLFW/glfw3.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "AsyncAssetLoader.hpp"
#include "BootAssets.hpp"
#include "CityView.hpp"
#include "Game.hpp"
#include "GameRenderer.hpp"
#include "GraphicsSettings.hpp"
#include "LoadingScreen.hpp"
#include "Startup.hpp"
#include "TrainModels.hpp"
#include "imgui.h"

namespace fs = std::filesystem;

namespace mechapunk {

// The view's one friend, here to read the meshes it made.
struct BuildingTrial {
    static auto& Bodies(CityView& city) { return city.kitMeshes_; }
    static auto& Accents(CityView& city) { return city.kitAccents_; }
    static auto& Softs(CityView& city) { return city.kitSofts_; }
    static void LoadKit(CityView& city) { city.LoadKitMeshes(); }
};

}  // namespace mechapunk

using namespace mechapunk;

namespace {

// The player's own files stay out of it: the user data directory and the
// save are in a temporary folder.
class Boot : public testing::Test {
protected:
    void SetUp() override {
        folder_ = fs::temp_directory_path() / "mechapunk-boot-gl";
        fs::remove_all(folder_);
        fs::create_directories(folder_);
#ifdef _WIN32
        _putenv_s("LOCALAPPDATA", folder_.string().c_str());
#else
        setenv("HOME", folder_.string().c_str(), 1);
#endif
        ASSERT_TRUE(fs::exists("shaders")) << "run it in the build folder";
        ASSERT_NE(glfwInit(), 0);
        glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
        window_ = glfwCreateWindow(640, 360, "boot test", nullptr, nullptr);
        ASSERT_NE(window_, nullptr);
        glfwMakeContextCurrent(window_);
        glfwSwapInterval(1);
        ASSERT_NE(gladLoadGL(static_cast<GLADloadfunc>(glfwGetProcAddress)), 0);
    }
    void TearDown() override {
        if (window_ != nullptr) {
            glfwDestroyWindow(window_);
        }
        glfwTerminate();
        fs::remove_all(folder_);
    }

    [[nodiscard]] Options NewCity() const {
        Options options;
        options.startNew = true;
        options.seed = 3;
        // Enough that its making takes several frames.
        options.robots = 10000;
        options.town = false;
        options.savePath = folder_ / "save.json";
        options.saveGiven = true;
        return options;
    }

    GLFWwindow* window_{};
    fs::path folder_;
};

using History = std::vector<LoadingScreen::Shown>;

std::ptrdiff_t PlaceOf(const History& shown, std::string_view status) {
    const auto found = std::ranges::find(shown, status, &LoadingScreen::Shown::status);
    return found == shown.end() ? -1 : found - shown.begin();
}

void LoadAll(BootAssets& assets) {
    AsyncAssetLoader loader;
    EnqueueBootAssets(loader, assets);
    while (loader.GetStatus().done != loader.GetStatus().total) {
        loader.Poll(32);
        std::this_thread::sleep_for(std::chrono::milliseconds{1});
    }
}

void RunSteps(GameRenderer& renderer) {
    for (const GameRenderer::GlStep& step : renderer.GlSteps()) {
        step.run();
    }
}

void ExpectSameBox(const Mesh& mesh, const Mesh& other, const std::string& what) {
    for (int axis = 0; axis < 3; ++axis) {
        EXPECT_FLOAT_EQ(mesh.GetBounds().min[axis], other.GetBounds().min[axis]) << what;
        EXPECT_FLOAT_EQ(mesh.GetBounds().max[axis], other.GetBounds().max[axis]) << what;
    }
}

bool SameBox(const Mesh& mesh, const Mesh& other) {
    return mesh.GetBounds().min == other.GetBounds().min && mesh.GetBounds().max == other.GetBounds().max;
}

}  // namespace

// The world's steps show while its worker runs, so this thread was drawing;
// then each GL step for one frame; then the last line, which stands until the
// game, whose own overlay needs the screen's gone, is made.
// REQ-197 REQ-198 REQ-200 REQ-224
TEST_F(Boot, TheScreenLivesThroughTheLoadAndHandsOverToTheGame) {
    const Options options = NewCity();
    BootResult boot = LoadWorldOnScreen(*window_, options);
    const History shown = boot.screen->History();

    const std::ptrdiff_t generating = PlaceOf(shown, "Generating a new city ...");
    ASSERT_GE(generating, 0);
    EXPECT_GE(shown[static_cast<std::size_t>(generating)].frames, 2);

    const std::vector<GameRenderer::GlStep> steps = GameRenderer(1, 1).GlSteps();
    ASSERT_GE(steps.size(), 3U);
    std::ptrdiff_t before = generating;
    for (const GameRenderer::GlStep& step : steps) {
        const std::ptrdiff_t place = PlaceOf(shown, step.label);
        ASSERT_GT(place, before) << step.label;
        EXPECT_EQ(shown[static_cast<std::size_t>(place)].frames, 1) << step.label;
        before = place;
    }
    EXPECT_EQ(shown.back().status, "Preparing the game ...");
    EXPECT_NE(ImGui::GetCurrentContext(), nullptr);
    EXPECT_NE(boot.renderer.Assets().cube, nullptr);
    const std::size_t buildings = boot.world.State().city.buildings.size();
    EXPECT_GT(buildings, 0U);

    // A second overlay throws, so a game that is made found the screen gone.
    GraphicsSettings settings;
    {
        Game game(*window_, options, std::move(boot), settings);
        EXPECT_NE(ImGui::GetCurrentContext(), nullptr);
        // Leaves at once, and saves.
        glfwSetWindowShouldClose(window_, GLFW_TRUE);
        EXPECT_EQ(game.Run(), GameOutcome::Desktop);
    }
    EXPECT_EQ(ImGui::GetCurrentContext(), nullptr);

    // The same way in for a saved city.
    Options again = options;
    again.startNew = false;
    const BootResult continued = LoadWorldOnScreen(*window_, again);
    const History& read = continued.screen->History();
    EXPECT_EQ(PlaceOf(read, "Generating a new city ..."), -1);
    EXPECT_TRUE(PlaceOf(read, "Reading the save ...") >= 0 || PlaceOf(read, "Rebuilding the city ...") >= 0);
    EXPECT_EQ(continued.world.State().city.buildings.size(), buildings);
}

// REQ-222
TEST_F(Boot, TheRendererUsesWhatWasPreparedAndLoadsTheRestItself) {
    GameRenderer alone(640, 360);
    RunSteps(alone);
    const RenderAssets& own = alone.Assets();
    ASSERT_TRUE(own.cube && own.plane && own.sphere && own.road && own.land && own.windows);
    ASSERT_FALSE(SameBox(*own.cube, *own.sphere));

    BootAssets assets;
    LoadAll(assets);
    {
        GameRenderer prepared(640, 360, &assets);
        RunSteps(prepared);
        ExpectSameBox(*prepared.Assets().cube, *own.cube, "cube");
        ExpectSameBox(*prepared.Assets().plane, *own.plane, "plane");
        ExpectSameBox(*prepared.Assets().sphere, *own.sphere, "sphere");
    }
    // The prepared data is what is drawn: a sphere stored as the cube.
    assets.models.at(kPrimitiveModels[0]) = assets.models.at(kPrimitiveModels[2]);
    // And no picture is read again: one that is missing is missed.
    assets.interiors.reset();
    GameRenderer swapped(640, 360, &assets);
    RunSteps(swapped);
    ExpectSameBox(*swapped.Assets().cube, *own.sphere, "the stored cube");
    EXPECT_EQ(swapped.Assets().windows, nullptr);
    assets.flatNormal.reset();
    GameRenderer lacking(640, 360, &assets);
    EXPECT_ANY_THROW(RunSteps(lacking));
}

// Every city model in the store is swapped for a sphere, so a mesh of any other
// shape was read from its file.
// REQ-223
TEST_F(Boot, TheCitysMeshesComeFromTheStoreAndTheMissingFromTheirFiles) {
    BootAssets assets;
    LoadAll(assets);
    GameRenderer renderer(640, 360, &assets);
    RunSteps(renderer);
    const Mesh& sphere = *renderer.Assets().sphere;
    const ModelData marker = assets.models.at(kPrimitiveModels[2]);
    for (auto& [path, model] : assets.models) {
        model = marker;
    }
    const std::string lost = ModelPath("deco", OrnamentName(static_cast<Ornament>(1)));
    ASSERT_EQ(assets.models.erase(lost), 1U);
    const std::string lostRail = ModelPath("metro", InfraPieceName(InfraPiece::Rail));
    ASSERT_EQ(assets.models.erase(lostRail), 1U);

    const sim::World world = LoadOrCreateWorld(NewCity());
    CityView city(world.State().city, 3, renderer.Assets(), &assets);
    BuildingTrial::LoadKit(city);
    std::size_t bodies = 0;
    std::size_t variants = 0;
    for (std::size_t at = 1; at < static_cast<std::size_t>(kOrnaments); ++at) {
        const std::string name = OrnamentName(static_cast<Ornament>(at));
        const auto& body = BuildingTrial::Bodies(city).at(at);
        ASSERT_NE(body, nullptr) << name;
        EXPECT_EQ(SameBox(*body, sphere), at != 1) << name;
        ++bodies;
        for (const auto* set : {&BuildingTrial::Accents(city), &BuildingTrial::Softs(city)}) {
            if (const auto& variant = set->at(at)) {
                EXPECT_TRUE(SameBox(*variant, sphere)) << name;
                ++variants;
            }
        }
    }
    EXPECT_GT(bodies, 0U);
    EXPECT_GT(variants, 0U);

    ModelSet<InfraPiece, kInfraPieces> infra;
    infra.Load(renderer.Assets().ground, "metro", InfraPieceName, &assets);
    ASSERT_NE(infra.Of(InfraPiece::Viaduct), nullptr);
    EXPECT_TRUE(SameBox(*infra.Of(InfraPiece::Viaduct), sphere));
    ASSERT_NE(infra.Of(InfraPiece::Rail), nullptr);
    EXPECT_FALSE(SameBox(*infra.Of(InfraPiece::Rail), sphere));

    TrainModels trains;
    trains.Add({});
    RenderQueue queue;
    // Looks at the car from everywhere: the whole of a unit's clip box.
    const ShadowReach reach(glm::mat4(0.001F), {0.0F, -1.0F, 0.0F});
    trains.Submit(queue, reach, renderer.Assets(), &assets, CityView::kUnitsPerMeter);
    std::size_t pieces = 0;
    for (const auto& drawn : queue.GetTransparentMeshes()) {
        EXPECT_TRUE(SameBox(drawn.mesh.get(), sphere));
        ++pieces;
    }
    EXPECT_GT(pieces, 0U);
}
