#pragma once

// The boxes of a store one by one, so that a click can mean one of them: which
// of the things in store each stands for, and how a ray meets it. The boxes are
// laid from counts (CartonShelves.hpp, ShelfGoods.hpp); a box keeps its number
// while the stock changes, and is gone when there are fewer.
// REQ-357

#include <cstdint>
#include <optional>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "BuildingKit.hpp"
#include "CartonShelves.hpp"
#include "LotBox.hpp"
#include "Selection.hpp"

namespace mechapunk {

// Shares `stock`, which is what `place` has, among the boxes laid for it: each
// closed carton is full and an open one has what is in it; where the boxes are
// fewer than the stock fills, each stands for as many as the others. A bottle
// on a back bar is one thing. Every thing in store is in just one box.
void NumberBoxes(CartonLoad& load, sim::EntityId place, const sim::StockCounts& stock);

// A box as it stands in the view. REQ-357
struct SeenBox {
    BoxId id;
    std::int64_t first{};
    std::int64_t units{};
    glm::vec3 position{0.0F};  // The middle of its bottom.
    float yawDegrees{};
    Ornament ornament{Ornament::Carton};  // Closed, open, or a bottle.
};

// The boxes of a load on `floor` that can be selected, where the load has them.
// Those in a hall below are seen, but the open floor is before them.
[[nodiscard]] std::vector<SeenBox> SeenBoxesOf(const CartonLoad& load, std::uint32_t floor);

// How far along the ray the box is met, in the ray's units, `unit` of them to
// the metre; none when it is missed. The box is in the ray's space.
[[nodiscard]] std::optional<float> EntryOfBox(const Ray& ray, const SeenBox& box, float unit);

}  // namespace mechapunk
