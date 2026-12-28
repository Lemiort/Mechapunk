// Dressing: a robot's body parts and clothes as items of the city (REQ-279).
// The look comes from the robot's own generator (Wardrobe's ChooseLook), so
// dressing moves no other draw.

#include <algorithm>
#include <cstdint>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

#include "mechapunk/sim/Wardrobe.hpp"
#include "mechapunk/sim/World.hpp"

namespace mechapunk::sim {

std::vector<WornDesign> LookItems(std::uint64_t seed, EntityId robot) {
    const Look look = ChooseLook(seed, robot.value);
    std::vector<WornDesign> worn{{ItemKind::BodyPart, look.face}, {ItemKind::BodyPart, look.jaw}, {ItemKind::BodyPart, look.ears}};
    if (look.hasHair) {
        worn.push_back({ItemKind::BodyPart, look.hair});
    }
    // The body slots have one design per style; the head slots have none.
    for (const Design& design : Designs()) {
        if (design.style == look.outfit->style) {
            worn.push_back({design.kind, design.name});
        }
    }
    for (const std::string_view garment : look.outfit->suit->garments) {
        worn.push_back({ItemKind::Garment, garment});
    }
    return worn;
}

void DressRobot(WorldState& state, EntityId robot) {
    for (const WornDesign& worn : LookItems(state.seed, robot)) {
        // Item ids only grow, so the items stay sorted.
        Item item;
        item.id = state.itemIds.Allocate();
        item.kind = worn.kind;
        item.material = RulesOf(worn.kind).materials[0];
        item.condition = 1000;
        item.owner = robot;
        item.place = ItemPlace::Worn;
        item.where = robot;
        item.design = worn.design;
        state.items.push_back(std::move(item));
    }
}

void DressUndressed(WorldState& state) {
    std::unordered_set<std::uint64_t> dressed;
    for (const Item& item : state.items) {
        if (item.place == ItemPlace::Worn) {
            dressed.insert(item.where.value);
        }
    }
    for (const Robot& robot : state.robots) {
        if (!dressed.contains(robot.id.value)) {
            DressRobot(state, robot.id);
        }
    }
}

void UndressRobot(WorldState& state, EntityId robot) {
    std::erase_if(state.items, [&](const Item& item) {
        return item.place == ItemPlace::Worn && item.where == robot;
    });
}

}  // namespace mechapunk::sim
