#pragma once

// REQ-292, REQ-342
// Which of the things under the cursor a click means, by how far along the
// ray each is met.

#include <cstdint>
#include <limits>
#include <optional>

namespace mechapunk {

enum class PickKind : std::uint8_t { None, Robot, Train, Box, Room, Building };

// A robot wins over the rooms of the open floor: a room is picked by a box up to
// its ceiling, which is not drawn, so the ray always meets the box first. A
// robot behind a building, by more than `slack`, is hidden,
// and so is one behind a train or a box of goods. A box wins over its room for
// the same reason a robot does. REQ-357
[[nodiscard]] constexpr PickKind ChoosePick(std::optional<float> robot, std::optional<float> train,
                                            std::optional<float> box, std::optional<float> room,
                                            std::optional<float> building, float slack) {
    constexpr float kFar = std::numeric_limits<float>::max();
    if (robot && *robot - slack < building.value_or(kFar) && *robot < train.value_or(kFar) && *robot < box.value_or(kFar)) {
        return PickKind::Robot;
    }
    if (box && *box < building.value_or(kFar) && *box < train.value_or(kFar)) {
        return PickKind::Box;
    }
    if (train && *train < room.value_or(kFar) && *train < building.value_or(kFar)) {
        return PickKind::Train;
    }
    if (room && *room < building.value_or(kFar)) {
        return PickKind::Room;
    }
    return building ? PickKind::Building : PickKind::None;
}

}  // namespace mechapunk
