// REQ-260

#include "PlaceholderItems.hpp"

#include <array>
#include <cstddef>

namespace mechapunk {

namespace {

// In the order of ItemKind, up to BodyPart.
constexpr std::array<std::array<float, 3>, static_cast<std::size_t>(sim::ItemKind::BodyPart)> kSizes{{
    {0.26F, 0.03F, 0.26F},  // plate
    {0.08F, 0.10F, 0.08F},  // cup
    {0.08F, 0.30F, 0.08F},  // bottle
    {0.30F, 0.08F, 0.25F},  // meal
    {0.12F, 0.03F, 0.08F},  // snack
    {0.12F, 0.28F, 0.12F},  // coolant
    {0.15F, 0.10F, 0.08F},  // battery
    {0.30F, 0.03F, 0.07F},  // wrench
    {0.30F, 0.20F, 0.12F},  // welder
    {0.18F, 0.12F, 0.08F},  // scanner
    {0.60F, 0.05F, 0.05F},  // baton
    {0.25F, 0.02F, 0.04F},  // knife
    {0.80F, 0.05F, 0.05F},  // pipe
    {0.20F, 0.14F, 0.04F},  // pistol
    {0.40F, 0.35F, 0.20F},  // bag
    {0.40F, 0.30F, 0.30F},  // parcel
}};

}  // namespace

glm::vec3 PlaceholderSize(sim::ItemKind kind) {
    const auto index = static_cast<std::size_t>(kind);
    if (index >= kSizes.size()) {
        return glm::vec3(0.0F);
    }
    const auto [width, height, depth] = kSizes.at(index);
    return {width, height, depth};
}

std::vector<ObjectDraw> PlaceholderDraws(sim::ItemKind kind) {
    const glm::vec3 size = PlaceholderSize(kind);
    if (size.y <= 0.0F) {
        return {};
    }
    return {{.mesh = {},
             .transform = {.position = glm::vec3(0.0F), .rotationDegrees = glm::vec3(0.0F), .scale = size},
             .color = {0.55F, 0.55F, 0.58F}}};
}

}  // namespace mechapunk
