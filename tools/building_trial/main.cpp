// REQ-285
// The building trial (specs/005-building-lod/quickstart.md "The trial"): draws a
// saved city in a hidden window with its buildings as today and with levels of
// detail, and writes times, pictures and the comparisons that decide whether
// the levels are good enough.

#include <glad/gl.h>

#include <GLFW/glfw3.h>

#include <cstdio>
#include <exception>
#include <filesystem>
#include <format>
#include <optional>
#include <print>
#include <set>
#include <string>
#include <string_view>
#include <vector>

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
    // Which parts to run, by their first letters: times, medium, districts,
    // windows, styles, night, shadows, flight, viaduct.
    std::string parts{"tmdwsnhfv"};
    float district{400.0F};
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
        } else {
            return std::nullopt;
        }
    }
    if (argc % 2 == 0 || options.save.empty()) {
        return std::nullopt;
    }
    return options;
}

// Clutter and masts stay: they are seen from further than the medium level
// begins.
bool IsTrim(const TrialBuilding& building, const KitPiece& piece) {
    return piece.kind == PieceKind::Frame && !StandsOnRoof(building, piece);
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
    for (const ViewPoint& view : stage.Views()) {
        for (const double minute : {kNoon, kNight}) {
            Print(what, view, minute, stage.Measure(draw, view, minute), stage);
            if (shots) {
                stage.Shot(std::format("view-{}-{}-{}", view.name, minute == kNoon ? "noon" : "night", what));
            }
        }
    }
}

// The medium level with more and more left out.
void MeasureTrim(Stage& stage) {
    struct Choice {
        const char* name;
        std::set<PieceKind> kinds;
    };
    using enum PieceKind;
    for (const Choice& choice : {Choice{"frames", {Frame}}, Choice{"+clutter", {Frame, Clutter}},
                                 Choice{"+fins", {Frame, Clutter, Fin, Louvre}}, Choice{"+rails", {Frame, Clutter, Fin, Louvre, Rail}},
                                 Choice{"+slabs", {Frame, Clutter, Fin, Louvre, Rail, Slab}}}) {
        stage.SetTrim([&](const TrialBuilding&, const KitPiece& piece) { return choice.kinds.contains(piece.kind); });
        MeasureViews(stage, choice.name, Draw::Medium, false);
        int shown = 0;
        std::set<LabStyle> styles;
        for (const TrialBuilding& building : stage.buildings_) {
            if (shown < 4 && building.params.floors > 5 && styles.insert(building.params.style).second) {
                const glm::vec3 middle = (building.low + building.high) * 0.5F;
                const glm::vec3 from = glm::normalize(glm::vec3{0.6F, 0.3F, 0.8F});
                const Camera camera(kWidth, kHeight, 45.0F, 0.05F, 500.0F, middle + (from * 100.0F * kScale), -from, {0.0F, 1.0F, 0.0F});
                stage.Alone(building, BuildingLevel::Medium, camera, kNoon);
                stage.Shot(std::format("trim-{}-{}", shown, choice.name));
                stage.Alone(building, BuildingLevel::Full, camera, kNoon);
                stage.Shot(std::format("trim-{}-none", shown));
                ++shown;
            }
        }
    }
    stage.SetTrim(IsTrim);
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
    Stage stage(options.save, options.settings, options.out);
    std::println("{} buildings, {} robots; {}", stage.buildings_.size(), stage.frame_->robots.size(),
                 reinterpret_cast<const char*>(glGetString(GL_RENDERER)));
    const auto wants = [&](char part) { return options.parts.contains(part); };
    if (wants('t')) {
        MeasureViews(stage, "today", Draw::Today, true);
    }
    const WindowPictures nudged(stage.renderer_->Assets(), WindowPicture::Game);
    stage.SetTrim(IsTrim);
    std::vector<const TrialBuilding*> all;
    for (const auto* list : {&stage.buildings_, &stage.samples_}) {
        for (const TrialBuilding& building : *list) {
            all.push_back(&building);
        }
    }
    stage.tiles_ = BakeTiles(*stage.renderer_, *stage.city_, all, options.out);
    stage.renderer_->Resize(kWidth, kHeight);
    stage.simple_ = std::make_unique<SimpleCity>(*stage.renderer_, *stage.city_, stage.tiles_, all);
    std::println("{} tiles baked in {:.1f} s; {} window cells; forms made in {:.2f} s", stage.tiles_.layers.size(), stage.tiles_.seconds,
                 stage.simple_->Cells(), stage.simple_->FormSeconds());
    if (wants('w')) {
        CompareWindows(stage);
    }
    if (wants('s')) {
        CompareStyles(stage);
    }
    stage.simple_->SetDistricts(options.district);
    if (wants('m')) {
        MeasureTrim(stage);
    }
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
    if (wants('v')) {
        std::println("without the metro's {} spans:", BuildingTrial::DropSpans(*stage.city_));
        MeasureViews(stage, "no-spans", Draw::Levels, false);
    }
}

}  // namespace

int main(int argc, char** argv) {
    try {
        std::optional<Options> options = Parse(argc, argv);
        if (!options) {
            std::println(stderr, "usage: mechapunk-building-trial --save FILE [--settings FILE] [--out DIR] [--parts tmdwsnhfv] [--district METRES]");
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
