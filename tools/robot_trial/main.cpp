// REQ-277
// The robot trial (task T012; specs/004-animated-robots/quickstart.md "The
// trial"): draws a city of robots in a hidden window, as box figures or as
// parts, and reports the time per picture for three views and the graphics
// memory, with a picture of each view.

#include <glad/gl.h>

#include <GLFW/glfw3.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <format>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <vector>

#include <glm/geometric.hpp>

#include "Camera.hpp"
#include "Figures.hpp"
#include "GameRenderer.hpp"
#include "GraphicsSettings.hpp"
#include "MeshInstanceRenderer.hpp"
#include "Platform.hpp"
#include "Screenshot.hpp"

namespace {

using namespace mechapunk;
namespace fs = std::filesystem;

constexpr int kWidth = 1600;
constexpr int kHeight = 900;
constexpr int kWarmupFrames = 30;
// The longest wait for a view's pictures.
constexpr int kLoadingFrames = 3000;
constexpr int kMeasuredFrames = 120;
// GL_NVX_gpu_memory_info: the memory still free, in KiB.
constexpr GLenum kGpuMemoryAvailable = 0x9049;

struct Options {
    std::size_t robots{10000};
    bool parts{false};
    fs::path assets{"assets/robots"};
    fs::path out{"robot-trial"};
};

// Where the camera stands and looks, in metres.
struct View {
    const char* name;
    glm::vec3 position;
    glm::vec3 target;
};

constexpr View kViews[]{
    {"city", {0.0F, 300.0F, 400.0F}, {0.0F, 0.0F, 0.0F}},
    {"district", {0.0F, 30.0F, 50.0F}, {0.0F, 0.0F, 0.0F}},
    {"street", {0.5F, 3.0F, 8.0F}, {0.5F, 1.0F, 0.0F}},
    {"close", {0.9F, 1.6F, 2.6F}, {0.3F, 1.0F, 0.0F}},
};

std::optional<Options> Parse(int argc, char** argv) {
    Options options;
    for (int index = 1; index + 1 < argc; index += 2) {
        const std::string_view name = argv[index];
        const std::string value = argv[index + 1];
        if (name == "--robots") {
            options.robots = std::stoul(value);
        } else if (name == "--figure" &&
                   (value == "boxes" || value == "parts")) {
            options.parts = value == "parts";
        } else if (name == "--assets") {
            options.assets = value;
        } else if (name == "--out") {
            options.out = value;
        } else {
            return std::nullopt;
        }
    }
    if (argc % 2 == 0 || options.robots == 0) {
        return std::nullopt;
    }
    return options;
}

// The graphics memory still free in MiB, if the driver says.
std::optional<double> FreeMemory() {
    while (glGetError() != GL_NO_ERROR) {
    }
    GLint kibibytes = 0;
    glGetIntegerv(kGpuMemoryAvailable, &kibibytes);
    if (glGetError() != GL_NO_ERROR) {
        return std::nullopt;
    }
    return kibibytes / 1024.0;
}

double Median(std::vector<double>& values) {
    std::ranges::sort(values);
    return values[values.size() / 2];
}

// The slowest hundredth of the frames starts here.
double Slowest(std::vector<double>& values) {
    std::ranges::sort(values);
    return values[values.size() * 99 / 100];
}

void Run(const Options& options) {
    const std::optional<double> freeAtStart = FreeMemory();
    GameRenderer renderer(kWidth, kHeight);
    for (const auto& step : renderer.GlSteps()) {
        step.run();
    }
    renderer.Resize(kWidth, kHeight);
    renderer.SetRenderSettings(GameDefaultRenderSettings());
    renderer.Assets().palette->SetUnitsPerMeter(trial::kScale);

    Scene scene;
    scene.AddDirectionalLight(DirectionalLight(0.3F, -1.0F, -0.5F, 1.0F, 1.0F,
                                               1.0F, LightOn(1.0F)));
    scene.AddDirectionalLight(DirectionalLight(-0.4F, -0.6F, 0.3F, 1.0F, 1.0F,
                                               1.0F, LightOn(0.4F)))
        .SetShadowsEnabled(false);

    const auto loadedFrom = std::chrono::steady_clock::now();
    const auto figures =
        options.parts
            ? trial::MakePartFigures(renderer.Assets(), options.robots,
                                     options.assets)
            : trial::MakeBoxFigures(renderer.Assets(), options.robots);
    std::println("loaded in {:.2f} s",
                 std::chrono::duration<double>(
                     std::chrono::steady_clock::now() - loadedFrom)
                     .count());

    std::array<GLuint, 2> stamps{};
    glGenQueries(2, stamps.data());
    std::println("{} robots, {}, {}x{}; medians of {} frames", options.robots,
                 options.parts ? "parts" : "boxes", kWidth, kHeight,
                 kMeasuredFrames);
    RenderQueue queue;
    float seconds = 0.0F;
    for (const View& view : kViews) {
        const glm::vec3 position = view.position * trial::kScale;
        const Camera camera(
            kWidth, kHeight, 60.0F, 0.02F, 100.0F, position,
            glm::normalize(view.target * trial::kScale - position),
            {0.0F, 1.0F, 0.0F});
        std::vector<double> processor;
        std::vector<double> graphics;
        std::vector<double> whole;
        // The longest frame while pictures were loading, past the first few.
        double loading = 0.0;
        int measured = 0;
        for (int frame = 0; measured < kMeasuredFrames; ++frame) {
            seconds += 1.0F / 60.0F;
            glQueryCounter(stamps[0], GL_TIMESTAMP);
            const auto start = std::chrono::steady_clock::now();
            queue.Clear();
            queue.SubmitOpaqueMesh(
                *renderer.Assets().plane,
                Transform{.position = {0.0F, 0.0F, 0.0F},
                          .rotationDegrees = {0.0F, 0.0F, 0.0F},
                          .scale = {20.0F, 1.0F, 20.0F}},
                renderer.Assets().land);
            figures->Submit(queue, camera, seconds);
            renderer.Render(scene, queue, camera);
            const auto end = std::chrono::steady_clock::now();
            glQueryCounter(stamps[1], GL_TIMESTAMP);
            glFinish();
            const double lasted =
                std::chrono::duration<double, std::milli>(
                    std::chrono::steady_clock::now() - start)
                    .count();
            const bool warm =
                frame >= kWarmupFrames &&
                (measured > 0 || figures->Settled() || frame >= kLoadingFrames);
            if (!warm && frame >= 5) {
                loading = std::max(loading, lasted);
            }
            if (warm) {
                ++measured;
                whole.push_back(lasted);
                std::array<GLuint64, 2> times{};
                glGetQueryObjectui64v(stamps[0], GL_QUERY_RESULT, &times[0]);
                glGetQueryObjectui64v(stamps[1], GL_QUERY_RESULT, &times[1]);
                processor.push_back(
                    std::chrono::duration<double, std::milli>(end - start)
                        .count());
                graphics.push_back(static_cast<double>(times[1] - times[0]) /
                                   1.0e6);
            }
        }
        const fs::path picture =
            options.out / std::format("{}-{}.png",
                                      options.parts ? "parts" : "boxes",
                                      view.name);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
        if (const auto saved = SaveScreenshot(picture, kWidth, kHeight);
            !saved) {
            throw std::runtime_error(saved.error());
        }
        std::println("{:>8}: processor {:7.2f} ms, graphics card {:7.2f} ms, "
                     "slowest 1% {:7.2f} ms, warming up {:7.2f} ms, {} parts "
                     "in full size, {}",
                     view.name, Median(processor), Median(graphics),
                     Slowest(whole), loading, figures->FullParts(),
                     picture.string());
    }
    glDeleteQueries(2, stamps.data());
    if (options.parts) {
        std::println("crowds: {}", figures->CrowdCount());
    }
    if (const auto freeNow = FreeMemory(); freeAtStart && freeNow) {
        std::println("graphics memory: {:.0f} MiB", *freeAtStart - *freeNow);
    } else {
        std::println("graphics memory: the driver does not say");
    }
}

}  // namespace

int main(int argc, char** argv) {
    try {
        std::optional<Options> options = Parse(argc, argv);
        if (!options) {
            std::println(stderr,
                         "usage: mechapunk-robot-trial [--robots N] "
                         "[--figure boxes|parts] [--assets DIR] [--out DIR]");
            return 2;
        }
        // The paths given are the caller's; the game's shaders and models sit
        // beside the exe.
        options->assets = fs::absolute(options->assets);
        options->out = fs::absolute(options->out);
        fs::current_path(mechapunk::ExeFolder());

        if (glfwInit() == 0) {
            std::println(stderr, "cannot start GLFW");
            return 1;
        }
        glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
        GLFWwindow* window = glfwCreateWindow(kWidth, kHeight, "robot trial",
                                              nullptr, nullptr);
        if (window == nullptr) {
            std::println(stderr, "cannot create an OpenGL 4.6 window");
            glfwTerminate();
            return 1;
        }
        glfwMakeContextCurrent(window);
        int status = 0;
        if (gladLoadGL(static_cast<GLADloadfunc>(glfwGetProcAddress)) == 0) {
            std::println(stderr, "cannot load OpenGL");
            status = 1;
        } else {
            try {
                Run(*options);
            } catch (const std::exception& error) {
                std::println(stderr, "{}", error.what());
                status = 1;
            }
        }
        glfwDestroyWindow(window);
        glfwTerminate();
        return status;
    } catch (const std::exception& error) {
        std::println(stderr, "{}", error.what());
        return 1;
    }
}
