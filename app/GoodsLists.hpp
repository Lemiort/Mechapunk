#pragma once

// What lies in a room or is carried by a robot, as rows for the inspector.
// REQ-322

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "mechapunk/sim/Items.hpp"

namespace mechapunk {

// Like things in one row.
struct GoodsRow {
    std::string name;          // "Plate", "Fine plate", a body part's design.
    std::int64_t count{};
    std::int32_t condition{};  // Of the most worn of them, 0 to 1000.
};

// The things in `items` a robot does not wear, by kind, then quality, then
// design; those of one row are counted together.
[[nodiscard]] std::vector<GoodsRow> GoodsRows(std::span<const sim::Item> items);

}  // namespace mechapunk
