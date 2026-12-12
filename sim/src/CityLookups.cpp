// Finding things in a city: a building by its id, and the room index that
// finds a room by its id and lists the rooms of a kind. It moved out of
// City.cpp unchanged to keep the generation module small.

#include "mechapunk/sim/City.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <vector>

namespace mechapunk::sim {

const Building* City::FindBuilding(EntityId id) const noexcept {
    const auto found = std::ranges::lower_bound(buildings, id, std::less{},
                                                &Building::id);
    return found != buildings.end() && found->id == id ? &*found : nullptr;
}

RoomIndex::RoomIndex(const City& city) {
    for (const Building& building : city.buildings) {
        for (const Room& room : building.rooms) {
            const RoomRef ref{.building = &building, .room = &room};
            rooms_.emplace(room.id.value, ref);
            byKind_[static_cast<std::uint8_t>(room.kind)].push_back(ref);
        }
    }
}

std::optional<RoomRef> RoomIndex::Find(EntityId room) const {
    const auto found = rooms_.find(room.value);
    if (found == rooms_.end()) {
        return std::nullopt;
    }
    return found->second;
}

const std::vector<RoomRef>& RoomIndex::RoomsOfKind(RoomKind kind) const {
    static const std::vector<RoomRef> kNone;
    const auto found = byKind_.find(static_cast<std::uint8_t>(kind));
    return found != byKind_.end() ? found->second : kNone;
}

}  // namespace mechapunk::sim