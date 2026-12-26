// REQ-285
// The building trial (specs/005-building-lod/quickstart.md "The trial"): draws a
// saved city in a hidden window with its buildings as today and with levels of
// detail, and writes times, pictures and the comparisons that decide whether
// the levels are good enough.

#include <glad/gl.h>

#include <GLFW/glfw3.h>

#include <cstdint>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <format>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <vector>

#include "GraphicsSettings.hpp"
#include "OrbitCamera.hpp"
#include "Platform.hpp"
#include "Stage.hpp"

namespace {

using namespace mechapunk;
using namespace mechapunk::trial;
namespace fs = std::filesystem;

struct Options {
    fs::path save;
    fs::path settings;
    fs::path out{"building-trial"};
    // Which parts to run, by their first letters: times, districts,
    // windows, styles, night, shadows, flight, viaduct, costs.
    std::string parts{"tdwsnhfvc"};
    float district{400.0F};
    // Compare styles by buildings made with this seed instead of the city's.
    std::uint64_t samples{0};
};

std::optional<Options> Parse(int argc, char** argv) {
    Options options;
    for (int index = 1; index + 1 < argc; index += 2) {
        const std::string_view name = argv[index];
        const std::string value = argv[index + 1];
        if (name == "--save") {
            options.save = value;
        } else if (name == "--settings") {
            options.settings = value;
        } else if (name == "--out") {
            options.out = value;
        } else if (name == "--parts") {
            options.parts = value;
        } else if (name == "--district") {
            options.district = std::stof(value);
        } else if (name == "--samples") {
            options.samples = std::stoull(value);
        } else {
            return std::nullopt;
        }
    }
    if (argc % 2 == 0 || options.save.empty()) {
        return std::nullopt;
    }
    return options;
}

void Print(const char* what, const ViewPoint& view, double minute, const Times& times, const Stage& stage) {
    auto levels = stage.CountLevels();
    std::println("{:>16} {:>8} {:>5}: {:6.1f} ms (processor {:6.1f}, graphics card {:6.1f}), {:6} draws, {:5.1f} M triangles; "
                 "{} full, {} medium, {} simple",
                 what, view.name, minute == kNoon ? "noon" : "night", times.whole, times.processor, times.graphics, times.draws,
                 static_cast<double>(times.triangles) / 1.0e6, levels[BuildingLevel::Full], levels[BuildingLevel::Medium],
                 levels[BuildingLevel::Simple]);
    std::fflush(stdout);
}

void MeasureViews(Stage& stage, const char* what, Draw draw, bool shots) {
    BuildingTrial::SetBeams(*stage.city_, draw != Draw::Today);
    for (const ViewPoint& view : stage.Views()) {
        for (const double minute : {kNoon, kNight}) {
            Print(what, view, minute, stage.Measure(draw, view, minute), stage);
            if (shots) {
                stage.Shot(std::format("view-{}-{}-{}", view.name, minute == kNoon ? "noon" : "night", what));
            }
        }
    }
}

// The metro alone, from above the city and from 440 m, with and without beams.
void CompareTracks(Stage& stage) {
    stage.leave_ = {.full = true, .medium = true, .simple = true, .robots = true};
    std::vector<ViewPoint> views = stage.Views();
    views.erase(views.begin() + 1, views.end());
    OrbitCamera orbit(stage.city_->Center(), 440.0F * kScale);
    orbit.SetPitch(20.0F);
    views.push_back({.name = "line", .camera = orbit.MakeCamera(kWidth, kHeight), .focus = orbit.Target()});
    for (const bool beams : {false, true}) {
        BuildingTrial::SetBeams(*stage.city_, beams);
        for (const ViewPoint& view : views) {
            for (const double minute : {kNoon, kNight}) {
                const char* const what = beams ? "beams" : "spans";
                Print(what, view, minute, stage.Measure(Draw::Levels, view, minute), stage);
                stage.Shot(std::format("track-{}-{}-{}", view.name, minute == kNoon ? "noon" : "night", what));
            }
        }
    }
    stage.leave_ = {};
}

void MeasureDistricts(Stage& stage) {
    for (const float meters : {200.0F, 400.0F, 800.0F}) {
        stage.simple_->SetDistricts(meters);
        for (const TrialBuilding& building : stage.buildings_) {
            stage.simple_->Set(building.id, true);
        }
        const SimpleCity::Work work = stage.simple_->Update();
        std::println("districts of {:.0f} m: {}, {} draws and {:.2f} M triangles for the whole city; put together in {:.1f} ms, "
                     "{:.2f} ms each, {:.2f} ms the longest",
                     meters, stage.simple_->DistrictCount(), stage.simple_->Draws(), static_cast<double>(stage.simple_->Triangles()) / 1.0e6,
                     work.milliseconds, work.milliseconds / static_cast<double>(work.districts), work.longest);
        stage.simple_->SetDistricts(meters);
        MeasureViews(stage, std::format("levels-{:.0f}", meters).c_str(), Draw::Levels, false);
    }
}

void Run(const Options& options) {
    Stage stage(options.save, options.settings, options.out, options.samples);
    std::println("{} buildings, {} robots; {}", stage.buildings_.size(), stage.frame_->robots.size(),
                 reinterpret_cast<const char*>(glGetString(GL_RENDERER)));
    const auto wants = [&](char part) { return options.parts.contains(part); };
    if (wants('t')) {
        MeasureViews(stage, "today", Draw::Today, true);
        MeasureViews(stage, "medium", Draw::Medium, true);
    }
    const WindowPictures nudged(stage.renderer_->Assets(), WindowPicture::Game);
    std::vector<const TrialBuilding*> all;
    for (const auto* list : {&stage.buildings_, &stage.samples_}) {
        for (const TrialBuilding& building : *list) {
            all.push_back(&building);
        }
    }
    stage.tiles_ = LoadTiles();
    stage.renderer_->Resize(kWidth, kHeight);
    stage.simple_ = std::make_unique<SimpleCity>(*stage.renderer_, *stage.city_, stage.tiles_, all);
    std::println("{} tiles; {} window cells; forms made in {:.2f} s", stage.tiles_.catalogue.tiles.size(),
                 stage.simple_->Cells(), stage.simple_->FormSeconds());
    if (wants('w')) {
        CompareWindows(stage);
    }
    if (wants('s')) {
        CompareStyles(stage);
    }
    stage.simple_->SetDistricts(options.district);
    if (wants('d')) {
        MeasureDistricts(stage);
    }
    stage.simple_->SetDistricts(options.district);
    if (wants('t')) {
        MeasureViews(stage, "levels", Draw::Levels, true);
    }
    if (wants('n')) {
        CompareNights(stage);
    }
    if (wants('h')) {
        CompareShadows(stage);
    }
    if (wants('f')) {
        Fly(stage);
    }
    if (wants('c')) {
        MeasureCosts(stage, options.settings.empty() ? GameDefaultRenderSettings()
                                                     : LoadRenderSettings(options.settings, GameDefaultRenderSettings()).value_or(GameDefaultRenderSettings()));
    }
    if (wants('v')) {
        CompareTracks(stage);
    }
}

}  // namespace

int main(int argc, char** argv) {
    try {
        std::optional<Options> options = Parse(argc, argv);
        if (!options) {
            std::println(stderr, "usage: mechapunk-building-trial --save FILE [--settings FILE] [--out DIR] [--parts tdwsnhfvc] [--district METRES] [--samples SEED]");
            return 2;
        }
        // The paths given are the caller's; the game's files sit beside the exe.
        options->save = fs::absolute(options->save);
        options->out = fs::absolute(options->out);
        if (!options->settings.empty()) {
            options->settings = fs::absolute(options->settings);
        }
        fs::create_directories(options->out / "flight");
        fs::current_path(mechapunk::ExeFolder());
        if (glfwInit() == 0) {
            std::println(stderr, "cannot start GLFW");
            return 1;
        }
        glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
        glfwWindowHint(GLFW_DECORATED, GLFW_FALSE);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
        GLFWwindow* window = glfwCreateWindow(kWidth, kHeight, "building trial", nullptr, nullptr);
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
