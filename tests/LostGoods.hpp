#pragma once

// For tests that take rooms out of a generated city: the goods that lay in
// them go too, or the city does not load.
// REQ-322

#include <unordered_set>
#include <vector>

#include "mechapunk/sim/World.hpp"

inline void DropGoodsOfLostRooms(mechapunk::sim::WorldState& state) {
    std::unordered_set<std::uint64_t> rooms;
    for (const mechapunk::sim::Building& building : state.city.buildings) {
        for (const mechapunk::sim::Room& room : building.rooms) {
            rooms.insert(room.id.value);
        }
    }
    std::erase_if(state.items, [&](const mechapunk::sim::Item& item) {
        return item.place == mechapunk::sim::ItemPlace::Room && !rooms.contains(item.where.value);
    });
}
