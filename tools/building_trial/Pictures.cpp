// REQ-285
// The parts of the building trial that compare pictures. See Stage.hpp.

#include <algorithm>
#include <cmath>
#include <format>
#include <print>
#include <set>
#include <vector>

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include "GBuffer.hpp"
#include "Stage.hpp"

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
            const Camera camera(kWidth, kHeight, 2.0F, distance - size, distance + size, middle + (out * distance), -out, {0.0F, 1.0F, 0.0F});
            Buffers real;
            {
                const WindowPictures light(stage.renderer_->Assets(), WindowPicture::Light);
                stage.Alone(*building, BuildingLevel::Full, camera, kNight);
                real = Read(*stage.renderer_);
            }
            stage.simple_->Compare(true);
            stage.Alone(*building, BuildingLevel::Simple, camera, kNight);
            const Buffers simple = Read(*stage.renderer_);
            stage.simple_->Compare(false);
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
                for (const int step : {0, 1, -1, 2, -2, kWidth, -kWidth, 2 * kWidth, -2 * kWidth}) {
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
