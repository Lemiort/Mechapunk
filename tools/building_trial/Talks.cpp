// REQ-365
// Robots that talk (Stage.hpp): the city runs until a round of talks, then the
// bar, workspace, arcade and diner with the most talking robots are drawn over
// some seconds.

#include "RobotStore.hpp"
#include "Stage.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <format>
#include <functional>
#include <map>
#include <print>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

namespace mechapunk::trial {
namespace {

using glm::vec3;

constexpr double kPicture = 1.0 / 30.0;
constexpr int kSeconds = 14;

vec3 Direction(float yawDegrees, float pitchDegrees) {
    const float yaw = glm::radians(yawDegrees);
    const float pitch = glm::radians(pitchDegrees);
    return {std::sin(yaw) * std::cos(pitch), std::sin(pitch), std::cos(yaw) * std::cos(pitch)};
}

// How far apart those that talk are drawn, by the kind of their room.
void CountPairs(Stage& stage) {
    const WorldFrame& frame = *stage.frame_;
    std::unordered_map<std::uint64_t, const RobotFrame*> robots;
    for (const RobotFrame& robot : frame.robots) {
        robots.emplace(robot.id.value, &robot);
    }
    std::map<std::uint64_t, std::vector<std::uint64_t>> pairs;  // By room, who began.
    for (const auto& [robot, talk] : *frame.talks) {
        if (talk.first && robots.contains(robot)) {
            pairs[robots.at(robot)->location.value].push_back(robot);
        }
    }
    std::map<int, std::vector<float>> apart;
    std::map<int, int> rooms;
    // Of the pairs near enough to be seen: by how they sit and whether each has
    // the other before it.
    std::map<std::string, int> ways;
    const Camera camera(kWidth, kHeight, 45.0F, 0.02F, 500.0F, stage.city_->Center() + vec3{0.0F, 50.0F, 0.0F}, {0.0F, -1.0F, 0.0F}, {0.0F, 0.0F, 1.0F});
    for (const sim::Building& building : stage.host_->City().buildings) {
        for (const sim::Room& room : building.rooms) {
            const auto here = pairs.find(room.id.value);
            if (here == pairs.end() || ++rooms[static_cast<int>(room.kind)] > 40) {
                continue;
            }
            stage.queue_.Clear();
            stage.cast_->Begin(1.0F, true, frame.directory);
            stage.city_->robotReach.reset();
            stage.city_->Submit(stage.queue_, frame, static_cast<double>(frame.tick), {.building = building.id, .floor = room.floor}, 1.0F, camera.GetPos());
            std::unordered_map<std::uint64_t, const RobotToDraw*> drawn;
            for (const RobotToDraw& each : stage.cast_->Drawn()) {
                drawn.emplace(each.id, &each);
            }
            const auto sits = [&](std::uint64_t id) {
                const auto clip = stage.assets_.robots->ClipIndex("Sit");
                const auto talk = stage.assets_.robots->ClipIndex("SitTalk");
                return drawn.at(id)->clip == clip || drawn.at(id)->clip == talk;
            };
            const auto sees = [&](std::uint64_t id, std::uint64_t whom) {
                const vec3 way = drawn.at(whom)->place - drawn.at(id)->place;
                const vec3 ahead{std::sin(drawn.at(id)->heading), 0.0F, std::cos(drawn.at(id)->heading)};
                return glm::dot(way, ahead) > 0.34F * glm::length(way);  // Within 70 degrees.
            };
            for (const std::uint64_t robot : here->second) {
                const std::uint64_t other = frame.talks->at(robot).other;
                if (drawn.contains(robot) && drawn.contains(other)) {
                    const float far = glm::distance(drawn.at(robot)->place, drawn.at(other)->place) / kScale;
                    if (far <= 5.0F) {
                        const int seated = (sits(robot) ? 1 : 0) + (sits(other) ? 1 : 0);
                        // One that stands turns to the other.
                        const int blind = (sits(robot) && !sees(robot, other) ? 1 : 0) + (sits(other) && !sees(other, robot) ? 1 : 0);
                        ++ways[std::format("{} seated, {} of them facing away, {}", seated, blind, far <= RobotTalks::kNear ? "near enough" : "within 5 m")];
                    }
                }
                const auto one = stage.city_->DrawnRobotPosition(sim::EntityId{robot});
                const auto two = stage.city_->DrawnRobotPosition(sim::EntityId{frame.talks->at(robot).other});
                if (one && two) {
                    apart[static_cast<int>(room.kind)].push_back(glm::distance(*one, *two) / kScale);
                }
            }
        }
    }
    for (const auto& [way, count] : ways) {
        std::println("{:>5} pairs: {}", count, way);
    }
    for (auto& [kind, far] : apart) {
        const auto within = [&](float metres) { return std::ranges::count_if(far, [&](float each) { return each <= metres; }); };
        std::ranges::sort(far);
        std::println("room kind {:>2}: {:>4} rooms, {:>5} pairs; within 1.5 m {}, 3 m {}, 5 m {}, 8 m {}; half within {:.1f} m", kind, rooms[kind], far.size(),
                     within(1.5F), within(3.0F), within(5.0F), within(8.0F), far[far.size() / 2]);
    }
}

}  // namespace

void ShowTalks(Stage& stage) {
    // To the next round of talks in the evening, when the bars are full.
    SimulationHost& host = *stage.host_;
    host.SetSpeed(20000.0);
    host.SetPaused(false);
    for (;;) {
        stage.frame_ = host.LatestFrame();
        const double hour = std::fmod(static_cast<double>(stage.frame_->tick), 1440.0) / 60.0;
        if (stage.frame_->talks != nullptr && stage.frame_->talks->size() > 20 && hour > 19.0 && hour < 21.0) {
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    host.SetPaused(true);
    std::this_thread::sleep_for(std::chrono::milliseconds(300));
    stage.frame_ = host.LatestFrame();
    stage.city_->UpdateCity(*stage.frame_->city, stage.frame_->projects);
    const WorldFrame& frame = *stage.frame_;
    const double start = frame.talks->begin()->second.since;
    std::println("minute {} of talks at {}: {} robots talk", frame.tick, start, frame.talks->size());

    CountPairs(stage);

    struct Room {
        sim::EntityId building;
        const sim::Room* room{};
        int talking{};
    };
    std::vector<Room> rooms;
    for (const sim::Building& building : host.City().buildings) {
        for (const sim::Room& room : building.rooms) {
            const auto talking = std::ranges::count_if(frame.robots, [&](const RobotFrame& robot) {
                return robot.location == room.id && frame.talks->contains(robot.id.value);
            });
            if (talking > 0) {
                rooms.push_back({.building = building.id, .room = &room, .talking = static_cast<int>(talking)});
            }
        }
    }
    std::ranges::sort(rooms, std::greater{}, &Room::talking);
    // The fullest room of each of these kinds.
    std::vector<Room> chosen;
    for (const sim::RoomKind kind : {sim::RoomKind::Bar, sim::RoomKind::Workspace, sim::RoomKind::Arcade, sim::RoomKind::Diner}) {
        if (const auto room = std::ranges::find_if(rooms, [&](const Room& each) { return each.room->kind == kind; }); room != rooms.end()) {
            chosen.push_back(*room);
        }
    }
    rooms = std::move(chosen);
    for (int number = 0; number < static_cast<int>(rooms.size()); ++number) {
        const Room& here = rooms[static_cast<std::size_t>(number)];
        const auto building = std::ranges::find(stage.buildings_, here.building.value, &TrialBuilding::id);
        if (building == stage.buildings_.end()) {
            continue;
        }
        stage.open_ = here.building;
        stage.floor_ = here.room->floor;
        vec3 target = (building->low + building->high) * 0.5F;
        target.y = building->low.y + (static_cast<float>(here.room->floor) * CityView::kFloorHeight);
        const vec3 from = Direction((90.0F * static_cast<float>(building->shape.facing)) + 25.0F, 45.0F);
        float distance = 30.0F;
        int near = 0;
        int shown = 0;
        for (int picture = 0; picture < static_cast<int>(kSeconds / kPicture); ++picture) {
            const Camera camera(kWidth, kHeight, 45.0F, 0.02F, 500.0F, target + (from * distance * kScale), -from, {0.0F, 1.0F, 0.0F});
            stage.tick_ = start + (picture * kPicture / SimulationHost::kSecondsPerMinute);
            stage.passing_ = static_cast<float>(kPicture);
            stage.Frame(Draw::Levels, camera, kNoon, target);
            if (picture == 1) {
                // Over the first pair that is near each other.
                for (const RobotFrame& robot : frame.robots) {
                    const auto talk = frame.talks->find(robot.id.value);
                    if (robot.location != here.room->id || talk == frame.talks->end() || !talk->second.first) {
                        continue;
                    }
                    const auto one = stage.city_->DrawnRobotPosition(robot.id);
                    const auto two = stage.city_->DrawnRobotPosition(sim::EntityId{talk->second.other});
                    if (!one || !two) {
                        continue;
                    }
                    const float apart = glm::distance(*one, *two) / kScale;
                    ++shown;
                    if (apart <= RobotTalks::kNear) {
                        if (near++ == 0) {
                            target = (*one + *two) * 0.5F + vec3{0.0F, 1.0F * kScale, 0.0F};
                            distance = 7.0F;
                        }
                    }
                }
            }
            if (picture % 45 == 44) {
                stage.Shot(std::format("talk-{}-{:02}", number, picture / 45));
            }
        }
        std::println("{} ({}): {} talk, {} pairs drawn, {} near each other", here.room->name, here.building.value, here.talking, shown, near);
    }
    stage.open_ = {};
    stage.floor_ = 0;
    stage.tick_.reset();
    stage.passing_ = 0.0F;
}

}  // namespace mechapunk::trial
