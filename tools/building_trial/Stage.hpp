#pragma once

// REQ-285
// The trial's city with its light and levels: what each part of it draws and times (specs/005-building-lod/quickstart.md "The trial").

#include <GLFW/glfw3.h>

#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "BootAssets.hpp"
#include "BuildingLevel.hpp"
#include "Buildings.hpp"
#include "Camera.hpp"
#include "RobotCast.hpp"
#include "Scene.hpp"
#include "SimulationHost.hpp"

namespace mechapunk::trial {

inline constexpr int kWidth = 1600;
inline constexpr int kHeight = 900;
inline constexpr double kNoon = 720.0;
inline constexpr double kNight = 1320.0;

enum class Draw : std::uint8_t {
    Today,   // every building with all its pieces
    Medium,  // full and medium
    Levels,  // all three
};

struct Times {
    double whole{};
    double processor{};
    double graphics{};
    std::size_t draws{};      // Of the camera's own pass.
    std::size_t triangles{};
};

struct ViewPoint {
    const char* name;
    Camera camera;
    glm::vec3 focus;
};

// What a picture leaves out, to see what it costs.
struct Leave {
    bool full{false};
    bool medium{false};
    bool simple{false};
    bool rest{false};  // Everything but buildings.
    bool robots{false};
    bool city{false};  // Everything but buildings and robots.
};

class Stage {
public:
    Stage(const std::filesystem::path& save, const std::filesystem::path& settings, std::filesystem::path out,
          std::uint64_t samples);

    void Light(double minute, glm::vec3 focus);
    // Queues the buildings.
    void SubmitBuildings(Draw draw, const Camera& camera);
    void Frame(Draw draw, const Camera& camera, double minute, glm::vec3 focus);
    [[nodiscard]] Times Measure(Draw draw, const ViewPoint& view, double minute);
    // One building alone on the ground, at one level.
    void Alone(const TrialBuilding& building, BuildingLevel level, const Camera& camera, double minute);
    void Shot(const std::string& name) const;
    [[nodiscard]] std::vector<ViewPoint> Views(int divide = 1) const;
    [[nodiscard]] std::map<BuildingLevel, std::size_t> CountLevels() const;
    [[nodiscard]] std::filesystem::path Out(const std::string& name) const { return out_ / name; }

    std::filesystem::path out_;
    BootAssets assets_;
    std::unique_ptr<GameRenderer> renderer_;
    std::unique_ptr<SimulationHost> host_;
    std::shared_ptr<const WorldFrame> frame_;
    std::unique_ptr<CityView> city_;
    std::unique_ptr<RobotCast> cast_;
    Scene scene_;
    std::vector<TrialBuilding> buildings_;  // The city's.
    std::vector<TrialBuilding> samples_;    // Made for the styles it lacks, or for all.
    BuildingBatches batches_;
    BuildingBatches sampleBatches_;
    std::map<std::uint64_t, BuildingLevel> levels_;
    RenderQueue queue_;
    Leave leave_;
    sim::EntityId open_;  // The building that is open.
    sim::EntityId room_;  // Its selected room, and its floor.
    std::uint32_t floor_{};
    std::uint32_t station_{UINT32_MAX};  // The metro station that is chosen.
    std::optional<BoxId> box_;  // A selected box of goods (REQ-357).
    Selection car_;  // A selected metro car (REQ-342).
    std::optional<double> tick_;  // The minute drawn, instead of the city's.
    float passing_{};  // Seconds from picture to picture; 0 in a city that stands still.
    std::function<void(Scene&)> tweak_;  // Runs before each picture is drawn.
};

// The parts of the trial that make pictures (Pictures.cpp).
void CompareStyles(Stage& stage);
void CompareWindows(Stage& stage);
void CompareNights(Stage& stage);
void CompareShadows(Stage& stage);
void CompareHours(Stage& stage);
void CompareOpened(Stage& stage);
// The fullest warehouse, open, and other rooms with their cartons (REQ-329).
void ShowWarehouse(Stage& stage);
// Homes of two and a shop, selected (REQ-331, REQ-332).
void ShowRooms(Stage& stage);
void Fly(Stage& stage);
// The civic centre with its station and train (Centre.cpp).
void ShowCentre(Stage& stage);
// Boxes of goods clicked along `way` on the open floor round `middle` (Boxes.cpp, REQ-357).
void ClickBoxes(Stage& stage, const char* name, glm::vec3 middle, glm::vec3 way);
// Metro cars clicked and selected (Trains.cpp, REQ-342).
void ShowTrains(Stage& stage);
// Robots that talk, over some seconds (Talks.cpp, REQ-365).
void ShowTalks(Stage& stage);
// Robots at work (Work.cpp, REQ-366).
void ShowWork(Stage& stage);
// What changes and flights cost (Changes.cpp).
void MeasureChanges(Stage& stage);
// The rush hour, its clock running (Rush.cpp, REQ-363).
void MeasureRush(Stage& stage, const RenderSettings& settings);
// What a picture's time is spent on (Costs.cpp).
void MeasureCosts(Stage& stage, const RenderSettings& settings);

}  // namespace mechapunk::trial
