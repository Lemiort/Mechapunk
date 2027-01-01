// REQ-285
// See Stage.hpp.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <format>
#include <numeric>
#include <print>
#include <set>
#include <vector>

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include "GBuffer.hpp"
#include "Stage.hpp"
#include "Tiles.hpp"

namespace mechapunk::trial {
namespace {

using glm::vec3;
using glm::vec4;

constexpr float kFar = 500.0F;
constexpr float kFieldOfView = 45.0F;

vec3 Direction(float yawDegrees, float pitchDegrees) {
    const float yaw = glm::radians(yawDegrees);
    const float pitch = glm::radians(pitchDegrees);
    return {std::sin(yaw) * std::cos(pitch), std::sin(pitch), std::cos(yaw) * std::cos(pitch)};
}

// One building of each style: the tallest that is not too tall to fit.
std::vector<const TrialBuilding*> OneOfEachStyle(const Stage& stage) {
    std::map<LabStyle, const TrialBuilding*> found;
    const bool samplesOnly = stage.samples_.size() == static_cast<std::size_t>(kLabStyles);
    for (const auto* list : {&stage.buildings_, &stage.samples_}) {
        for (const TrialBuilding& building : *list) {
            if (samplesOnly && list == &stage.buildings_) {
                continue;
            }
            const TrialBuilding*& best = found[building.params.style];
            if (best == nullptr || (building.params.floors > best->params.floors && building.shape.height < 120.0F * kScale)) {
                best = &building;
            }
        }
    }
    std::vector<const TrialBuilding*> all;
    for (const auto& [style, building] : found) {
        all.push_back(building);
    }
    return all;
}

struct Buffers {
    std::vector<vec4> position = std::vector<vec4>(static_cast<std::size_t>(kWidth) * kHeight);
    std::vector<vec4> surface = position;
    std::vector<vec4> light = position;
};

Buffers Read(GameRenderer& renderer) {
    Buffers buffers;
    const auto read = [&](unsigned index, std::vector<vec4>& to) {
        glGetTextureImage(BuildingTrial::Buffer(renderer).GetTexture(index), 0, GL_RGBA, GL_FLOAT,
                          static_cast<GLsizei>(to.size() * sizeof(vec4)), to.data());
    };
    read(0, buffers.position);
    read(3, buffers.surface);
    read(4, buffers.light);
    return buffers;
}

}  // namespace

void CompareStyles(Stage& stage) {
    for (const TrialBuilding* building : OneOfEachStyle(stage)) {
        const vec3 middle = (building->low + building->high) * 0.5F;
        const vec3 from = Direction((90.0F * static_cast<float>(building->shape.facing)) + 35.0F, 18.0F);
        for (const float distance : {100.0F, 400.0F}) {
            const Camera camera(kWidth, kHeight, kFieldOfView, 0.1F, kFar, middle + (from * distance * kScale), -from, {0.0F, 1.0F, 0.0F});
            for (const bool night : {false, true}) {
                for (const auto& [level, name] : {std::pair{BuildingLevel::Full, "full"}, std::pair{BuildingLevel::Medium, "medium"},
                                                  std::pair{BuildingLevel::Simple, "simple"}}) {
                    stage.Alone(*building, level, camera, night ? kNight : 780.0);
                    stage.Shot(std::format("style{:02}-{:.0f}-{}-{}", static_cast<int>(building->params.style), distance, night ? "night" : "noon", name));
                }
            }
        }
    }
}

void CompareWindows(Stage& stage) {
    std::size_t allSeen = 0;
    std::size_t allDifferent = 0;
    std::println("windows: style | panes seen | lit is dark or dark is lit | another colour | no pane there");
    for (const TrialBuilding* building : OneOfEachStyle(stage)) {
        std::size_t seen = 0;
        std::size_t lit = 0;
        std::size_t colour = 0;
        std::size_t missing = 0;
        const vec3 middle = (building->low + building->high) * 0.5F;
        const float size = glm::length(building->high - building->low);
        for (const vec3 side : {vec3{0.0F, 0.0F, 1.0F}, vec3{1.0F, 0.0F, 0.0F}, vec3{0.0F, 0.0F, -1.0F}, vec3{-1.0F, 0.0F, 0.0F}}) {
            const vec3 out = Turned(*building, side);
            const float distance = size * 0.55F / std::tan(glm::radians(1.0F));
            // In nine parts: a slit's glass is 13 cm wide, and coarser pixels
            // would miss it now and then.
            const float reach = 2.0F * distance * std::tan(glm::radians(0.3F));
            const vec3 across = glm::cross(vec3{0.0F, 1.0F, 0.0F}, out);
            for (int part = 0; part < 9; ++part) {
                const vec3 aim = middle + (across * static_cast<float>((part % 3) - 1) * reach * (static_cast<float>(kWidth) / kHeight)) +
                                 (vec3{0.0F, 1.0F, 0.0F} * static_cast<float>((part / 3) - 1) * reach);
                const Camera camera(kWidth, kHeight, 0.6F, distance - size, distance + size, aim + (out * distance), -out, {0.0F, 1.0F, 0.0F});
                Buffers real;
                {
                    const WindowPictures light(stage.renderer_->Assets());
                    stage.Alone(*building, BuildingLevel::Full, camera, kNight);
                    real = Read(*stage.renderer_);
                }
                stage.renderer_->Assets().facades->Compare(true);
                stage.Alone(*building, BuildingLevel::Simple, camera, kNight);
                const Buffers simple = Read(*stage.renderer_);
                stage.renderer_->Assets().facades->Compare(false);
                const float pixel = reach / static_cast<float>(kHeight) / kScale;
                std::vector<int> steps{0};
                for (int step = 1; static_cast<float>(step) * pixel <= 0.2F || step <= 2; ++step) {
                    steps.insert(steps.end(), {step, -step, step * kWidth, -step * kWidth});
                }
                for (const WallPane& pane : building->facades.panes) {
                    if (glm::dot(building->facades.walls[pane.wall].outward, side) < 0.5F) {
                        continue;
                    }
                    const vec3 center = ToWorld(*building, CenterOf(building->pieces[pane.piece]));
                    const vec4 clip = camera.GetViewProjectionMatrix() * vec4(center, 1.0F);
                    const int x = static_cast<int>(((clip.x / clip.w * 0.5F) + 0.5F) * kWidth);
                    const int y = static_cast<int>(((clip.y / clip.w * 0.5F) + 0.5F) * kHeight);
                    if (x < 0 || y < 0 || x >= kWidth || y >= kHeight) {
                        continue;
                    }
                    const auto at = static_cast<std::size_t>((y * kWidth) + x);
                    if (!IsPane(real.surface[at].x, real.surface[at].y) || glm::distance(vec3(real.position[at]), center) > 0.5F * kScale) {
                        continue;  // Something stands before it.
                    }
                    ++seen;
                    // Its middle may be a bar of the tile's window: look around it.
                    std::size_t near = at;
                    for (const int step : steps) {
                        const auto beside = static_cast<std::size_t>(std::clamp(static_cast<int>(at) + step, 0, (kWidth * kHeight) - 1));
                        if (IsPane(simple.surface[beside].x, simple.surface[beside].y)) {
                            near = beside;
                            break;
                        }
                    }
                    if (!IsPane(simple.surface[near].x, simple.surface[near].y)) {
                        ++missing;
                        continue;
                    }
                    const vec3 a(real.light[at]);
                    const vec3 b(simple.light[near]);
                    if ((glm::length(a) > 0.01F) != (glm::length(b) > 0.01F)) {
                        ++lit;
                    } else if (glm::length(a - b) > 0.02F) {
                        ++colour;
                    }
                }
            }
        }
        std::println("  {:>14} | {:5} | {:4} | {:4} | {:4}", RulesOf(building->params.style).name, seen, lit, colour, missing);
        allSeen += seen;
        allDifferent += lit + colour + missing;
    }
    std::println("  all: {} panes seen, {} differ", allSeen, allDifferent);
}

void CompareNights(Stage& stage) {
    // Each view and the same a step to the side, to see the points twinkle.
    for (const ViewPoint& view : stage.Views()) {
        for (const float step : {0.0F, 1.0F}) {
            const Camera& old = view.camera;
            const vec3 forward = glm::normalize(view.focus - old.GetPos());
            const vec3 right = glm::normalize(glm::cross(forward, vec3{0.0F, 1.0F, 0.0F}));
            const float distance = glm::distance(view.focus, old.GetPos());
            const Camera camera(kWidth, kHeight, kFieldOfView, distance * 0.01F, kFar, old.GetPos() + (right * step * distance * 0.002F), forward, {0.0F, 1.0F, 0.0F});
            for (const Draw draw : {Draw::Today, Draw::Levels}) {
                stage.levels_.clear();
                stage.Frame(draw, camera, kNight, view.focus);
                stage.Frame(draw, camera, kNight, view.focus);
                stage.Shot(std::format("night-{}-{}-{}", view.name, step > 0.0F ? "step" : "still", draw == Draw::Today ? "today" : "levels"));
            }
        }
    }
}

void CompareShadows(Stage& stage) {
    for (const ViewPoint& view : stage.Views()) {
        for (const auto& [hour, minute] : {std::pair{"morning", 450.0}, std::pair{"noon", kNoon}, std::pair{"evening", 1050.0}}) {
            for (const Draw draw : {Draw::Today, Draw::Levels}) {
                stage.levels_.clear();
                stage.Frame(draw, view.camera, minute, view.focus);
                stage.Frame(draw, view.camera, minute, view.focus);
                stage.Shot(std::format("shadow-{}-{}-{}", view.name, hour, draw == Draw::Today ? "today" : "levels"));
            }
        }
    }
}

// The sun a little further in each picture, and the light around dawn and dusk.
void CompareHours(Stage& stage) {
    const ViewPoint view = stage.Views()[1];
    for (const Draw draw : {Draw::Today, Draw::Levels}) {
        const char* const what = draw == Draw::Today ? "today" : "levels";
        stage.Frame(draw, view.camera, 480.0, view.focus);
        for (int step = 0; step < 6; ++step) {
            stage.Frame(draw, view.camera, 480.0 + (0.5 * step), view.focus);
            stage.Shot(std::format("sun-{}-{}", step, what));
        }
        for (const double from : {300.0, 1080.0}) {
            for (int step = 0; step <= 8; ++step) {
                const double minute = from + (15.0 * step);
                stage.Frame(draw, view.camera, minute, view.focus);
                stage.Frame(draw, view.camera, minute, view.focus);
                stage.Shot(std::format("hour-{:04.0f}-{}", minute, what));
            }
        }
    }
}

// A building opened from 600 m, closed again, for each picture of them.
void CompareOpened(Stage& stage) {
    const auto building = std::ranges::max_element(stage.buildings_, {}, [](const TrialBuilding& one) { return one.shape.height; });
    const vec3 target = (building->low + building->high) * 0.5F;
    const vec3 from = Direction(35.0F, 25.0F);
    // A narrow view, to see it large and yet from far away.
    const Camera camera(kWidth, kHeight, 12.0F, 1.0F, kFar, target + (from * 600.0F * kScale), -from, {0.0F, 1.0F, 0.0F});
    for (const Draw draw : {Draw::Today, Draw::Levels}) {
        const char* const what = draw == Draw::Today ? "today" : "levels";
        stage.Frame(draw, camera, kNoon, target);
        stage.Shot(std::format("opened-before-{}", what));
        stage.open_ = sim::EntityId{building->id};
        stage.Frame(draw, camera, kNoon, target);
        stage.Shot(std::format("opened-open-{}", what));
        stage.open_ = {};
        stage.Frame(draw, camera, kNoon, target);
        stage.Shot(std::format("opened-after-{}", what));
    }
}

// The open ground floor of the building the first room of a kind stands in.
void ShowStore(Stage& stage, const char* name, const auto& isKind) {
    for (const sim::Building& each : stage.host_->City().buildings) {
        const auto room = std::ranges::find_if(each.rooms, [&](const sim::Room& one) { return one.floor == 0 && isKind(one); });
        const auto building = std::ranges::find(stage.buildings_, each.id.value, &TrialBuilding::id);
        if (room == each.rooms.end() || building == stage.buildings_.end()) {
            continue;
        }
        const vec3 middle{(building->low.x + building->high.x) * 0.5F, building->low.y, (building->low.z + building->high.z) * 0.5F};
        stage.open_ = each.id;
        const float facing = 90.0F * static_cast<float>(building->shape.facing);
        for (const auto& [view, yaw, pitch, distance] : {std::tuple{"above", facing + 20.0F, 60.0F, 80.0F}, std::tuple{"near", facing + 30.0F, 40.0F, 40.0F}}) {
            const vec3 from = Direction(yaw, pitch);
            const Camera camera(kWidth, kHeight, kFieldOfView, 0.02F, kFar, middle + (from * distance * kScale), -from, {0.0F, 1.0F, 0.0F});
            for (int frame = 0; frame < 8; ++frame) {
                stage.Frame(Draw::Levels, camera, kNoon, middle);
            }
            stage.Shot(std::format("store-{}-{}", name, view));
        }
        ClickBoxes(stage, name, middle, -Direction(facing + 30.0F, 40.0F));
        stage.open_ = {};
        return;
    }
    std::println("no {}", name);
}

void ShowRooms(Stage& stage) {
    int homes = 0;
    int shops = 0;
    for (const sim::Building& each : stage.host_->City().buildings) {
        const auto building = std::ranges::find(stage.buildings_, each.id.value, &TrialBuilding::id);
        const auto room = std::ranges::find_if(each.rooms, [&](const sim::Room& one) {
            const auto in = std::ranges::count(stage.frame_->robots, one.id, &RobotFrame::location);
            return one.kind == sim::RoomKind::Apartment ? homes < 3 && one.capacity > 1 && in > 1 : one.kind == sim::RoomKind::Shop && shops < 1;
        });
        if (room == each.rooms.end() || building == stage.buildings_.end()) {
            continue;
        }
        const bool home = room->kind == sim::RoomKind::Apartment;
        stage.open_ = each.id;
        stage.room_ = room->id;
        stage.floor_ = room->floor;
        const vec3 middle = (building->low + building->high) * 0.5F;
        const float facing = 90.0F * static_cast<float>(building->shape.facing);
        vec3 target{middle.x, building->low.y + (static_cast<float>(room->floor) * CityView::kFloorHeight), middle.z};
        for (const auto& [view, pitch, distance] : {std::tuple{"above", 60.0F, 60.0F}, std::tuple{"near", 55.0F, 16.0F}, std::tuple{"night", 70.0F, 20.0F}}) {
            // Whoever is in goes to bed for the night picture.
            const double tick = stage.host_->RenderTick();
            if (std::string_view{view} == "night") {
                stage.tick_ = tick - std::fmod(tick, 1440.0) + 1380.0;
            }
            const vec3 from = Direction(facing + 20.0F, pitch);
            const Camera camera(kWidth, kHeight, kFieldOfView, 0.02F, kFar, target + (from * distance * kScale), -from, {0.0F, 1.0F, 0.0F});
            for (int frame = 0; frame < 8; ++frame) {
                stage.Frame(Draw::Levels, camera, kNoon, target);
            }
            stage.Shot(std::format("room-{}{}-{}", home ? "home" : "shop", home ? homes : shops, view));
            // Closer, over somebody who is in.
            const auto who = std::ranges::find(stage.frame_->robots, room->id, &RobotFrame::location);
            if (who != stage.frame_->robots.end()) {
                target = stage.city_->DrawnRobotPosition(who->id).value_or(target);
            }
        }
        stage.tick_.reset();
        (home ? homes : shops) += 1;
    }
    stage.open_ = stage.room_ = {};
    stage.floor_ = 0;
}

void ShowWarehouse(Stage& stage) {
    for (const char* name : {"Production Line", "Smelting Bay", "Office Floor", "Works Office"}) {
        ShowStore(stage, name, [name](const sim::Room& room) { return room.name.starts_with(name); });
    }
    ShowStore(stage, "mall", [](const sim::Room& room) { return room.name.ends_with("Supermarket"); });
    using enum sim::RoomKind;
    for (const auto& [name, kind] : {std::pair{"customs", Customs}, {"shop", Shop}, {"bar", Bar}, {"depot", CourierDepot}, {"arcade", Arcade},
                                     {"repairs", RepairShop}, {"clinic", Clinic}, {"charging", ChargingBay}}) {
        ShowStore(stage, name, [kind](const sim::Room& room) { return room.kind == kind; });
    }
    const auto& stocks = *stage.frame_->warehouses;
    const auto units = [](const auto& entry) { return std::accumulate(entry.second.begin(), entry.second.end(), std::int64_t{0}); };
    const auto most = std::ranges::max_element(stocks, {}, units);
    if (most == stocks.end()) {
        std::println("no warehouse");
        return;
    }
    const auto building = std::ranges::find(stage.buildings_, most->first, &TrialBuilding::id);
    const vec3 middle{(building->low.x + building->high.x) * 0.5F, building->low.y, (building->low.z + building->high.z) * 0.5F};
    std::println("warehouse {}: {} units", most->first, units(*most));
    stage.open_ = sim::EntityId{building->id};
    // The first racks stand behind the loading side, at the street.
    const float facing = 90.0F * static_cast<float>(building->shape.facing);
    const vec3 racks = middle + (Direction(facing, 0.0F) * (building->shape.halfDepth - (20.0F * kScale)));
    struct Look {
        const char* name;
        float yaw;
        float pitch;
        float distance;
    };
    for (const Look& look : {Look{"above", 30.0F, 50.0F, 75.0F}, Look{"aisles", facing + 40.0F, 30.0F, 22.0F}, Look{"near", facing + 25.0F, 25.0F, 7.0F}}) {
        const vec3 from = Direction(look.yaw, look.pitch);
        const vec3 target = look.distance > 50.0F ? middle : racks;
        const Camera camera(kWidth, kHeight, kFieldOfView, 0.02F, kFar, target + (from * look.distance * kScale), -from, {0.0F, 1.0F, 0.0F});
        for (int frame = 0; frame < 8; ++frame) {
            stage.Frame(Draw::Levels, camera, kNoon, middle);
        }
        stage.Shot(std::format("warehouse-{}", look.name));
    }
    stage.open_ = {};
}

void Fly(Stage& stage) {
    // Toward the middle of the city, 60 m over the ground, across both switches
    // of the buildings there.
    const vec3 target = stage.city_->Center() + vec3{0.0F, 30.0F * kScale, 0.0F};
    const vec3 from = Direction(35.0F, 8.0F);
    for (const bool night : {false, true}) {
        for (const Draw draw : {Draw::Today, Draw::Levels}) {
            stage.levels_.clear();
            int number = 0;
            for (float distance = 520.0F; distance > 40.0F; distance -= 2.0F) {
                const Camera camera(kWidth, kHeight, kFieldOfView, 0.05F, kFar, target + (from * distance * kScale), -from, {0.0F, 1.0F, 0.0F});
                stage.Frame(draw, camera, night ? kNight : kNoon, target);
                if (number == 0) {
                    stage.Frame(draw, camera, night ? kNight : kNoon, target);
                }
                stage.Shot(std::format("flight/{}-{}-{:03}", night ? "night" : "noon", draw == Draw::Today ? "today" : "levels", number++));
            }
        }
    }
}

}  // namespace mechapunk::trial
