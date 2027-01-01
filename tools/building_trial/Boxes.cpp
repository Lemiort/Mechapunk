// Boxes of goods clicked and selected, as the player does it.
// REQ-357

#include <cstdint>
#include <format>
#include <print>
#include <set>
#include <tuple>

#include "Stage.hpp"

namespace mechapunk::trial {

using glm::vec3;

// Clicks all over the open floor: how many meet a box of goods, and the last of
// them with its outline. REQ-357
void ClickBoxes(Stage& stage, const char* name, vec3 middle, vec3 way) {
    std::set<std::tuple<std::uint64_t, int, std::int64_t>> met;
    int rooms = 0;
    for (int x = -60; x <= 60; ++x) {
        for (int z = -60; z <= 60; ++z) {
            const vec3 at = middle + (vec3{static_cast<float>(x), 1.5F, static_cast<float>(z)} * kScale);
            const auto pick = stage.city_->PickAt({.origin = at - (way * 60.0F * kScale), .direction = way});
            if (pick && pick->box) {
                met.emplace(pick->box->place.value, static_cast<int>(pick->box->kind), pick->box->number);
                stage.box_ = pick->box;
            }
            rooms += pick && pick->room.IsValid() ? 1 : 0;
        }
    }
    std::println("{}: {} boxes met, {} clicks on rooms", name, met.size(), rooms);
    if (const SeenBox* box = stage.box_ ? stage.city_->FindBox(*stage.box_) : nullptr) {
        std::println("  {} things, from the {}th", box->units, box->first);
        const vec3 at = box->position;
        const Camera camera(kWidth, kHeight, 45.0F, 0.02F, 500.0F, at - (way * 6.0F * kScale), way, {0.0F, 1.0F, 0.0F});
        for (int frame = 0; frame < 4; ++frame) {
            stage.Frame(Draw::Levels, camera, kNoon, at);
        }
        stage.Shot(std::format("store-{}-box", name));
    }
    stage.box_ = {};
}

}  // namespace mechapunk::trial
