// REQ-366 REQ-367 REQ-368
// Robots at work at ten in the morning, and guests at eight in the evening
// (Stage.hpp): how many make each movement, and some pictures of each.

#include "RobotStore.hpp"
#include "Stage.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <format>
#include <map>
#include <print>
#include <string>
#include <thread>

#include <glm/trigonometric.hpp>

namespace mechapunk::trial {

namespace {

void ShowHour(Stage& stage, double from, bool guests) {
    using glm::vec3;
    SimulationHost& host = *stage.host_;
    host.SetSpeed(20000.0);
    host.SetPaused(false);
    for (;;) {
        stage.frame_ = host.LatestFrame();
        const double hour = std::fmod(static_cast<double>(stage.frame_->tick), 1440.0) / 60.0;
        if (hour > from && hour < from + 1.0) {
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    host.SetPaused(true);
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    stage.frame_ = host.LatestFrame();
    const WorldFrame& frame = *stage.frame_;
    stage.city_->UpdateCity(*frame.city, frame.projects);

    constexpr float kPassing = 0.1F;
    constexpr int kShots = 4;
    const RobotStore& store = *stage.assets_.robots;
    std::map<std::string, int> made;
    std::map<std::string, int> shots;
    stage.passing_ = kPassing;
    for (const sim::Building& building : host.City().buildings) {
        const auto place = std::ranges::find(stage.buildings_, building.id.value, &TrialBuilding::id);
        const auto work = std::ranges::find_if(building.rooms, [&](const sim::Room& room) {
            return std::ranges::any_of(frame.robots, [&](const RobotFrame& robot) {
                return robot.location == room.id && (guests ? robot.activity == sim::RobotActivity::Visiting && room.kind != sim::RoomKind::Workspace
                                                           : robot.workspace == room.id && robot.activity == sim::RobotActivity::Working);
            });
        });
        if (place == stage.buildings_.end() || work == building.rooms.end()) {
            continue;
        }
        stage.open_ = building.id;
        stage.floor_ = work->floor;
        double tick = static_cast<double>(frame.tick);
        for (int picture = 0; picture < 45; ++picture) {
            tick += kPassing / SimulationHost::kSecondsPerMinute;
            stage.tick_ = tick;
            stage.queue_.Clear();
            stage.cast_->Begin(kPassing, false, frame.directory, frame.talks, tick);
            stage.city_->robotReach.reset();
            stage.city_->Submit(stage.queue_, frame, tick, {.building = building.id, .floor = work->floor}, 1.0F, place->low);
        }
        std::map<std::string, RobotToDraw> examples;
        const float floor = place->low.y + (static_cast<float>(work->floor) * CityView::kFloorHeight);
        for (const RobotToDraw& robot : stage.cast_->Drawn()) {
            const bool inside = robot.place.x > place->low.x && robot.place.x < place->high.x && robot.place.z > place->low.z &&
                                robot.place.z < place->high.z && std::abs(robot.place.y - floor) < 0.5F * CityView::kFloorHeight;
            if (!inside) {
                continue;
            }
            for (const char* name : {"Stand", "Sit", "Use", "Reach", "Fix", "Type", "Play", "Drink", "Dance", "Fold", "Phone", "Look"}) {
                if (store.ClipIndex(name) == robot.clip) {
                    ++made[name];
                    // About the middle of the movement.
                    if (std::abs(robot.clipSeconds - (store.ClipSeconds()[robot.clip] * 0.5F)) < 0.5F) {
                        examples.emplace(name, robot);
                    }
                }
            }
        }
        for (const auto& [name, robot] : examples) {
            if (name == "Stand" || name == "Sit" || shots[name] >= kShots) {
                continue;
            }
            const float yaw = robot.heading + glm::radians(70.0F);
            const vec3 from{std::sin(yaw) * 0.8F, 0.6F, std::cos(yaw) * 0.8F};
            const vec3 target = robot.place + vec3{0.0F, 0.9F * kScale, 0.0F};
            const Camera camera(kWidth, kHeight, 45.0F, 0.02F, 500.0F, target + (from * 3.6F * kScale), -from, {0.0F, 1.0F, 0.0F});
            stage.passing_ = 0.0F;
            for (int picture = 0; picture < 6; ++picture) {
                stage.Frame(Draw::Levels, camera, kNoon, target);
            }
            stage.passing_ = kPassing;
            stage.Shot(std::format("{}-{}-{}", guests ? "guest" : "work", name, shots[name]++));
        }
    }
    std::println("{}:", guests ? "evening" : "morning");
    for (const auto& [name, count] : made) {
        std::println("{:>6}: {} robots", name, count);
    }
    stage.open_ = {};
    stage.floor_ = 0;
    stage.tick_.reset();
    stage.passing_ = 0.0F;
}

}  // namespace

void ShowWork(Stage& stage) {
    ShowHour(stage, 10.0, false);
    ShowHour(stage, 20.0, true);
}

}  // namespace mechapunk::trial
