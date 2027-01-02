// What robots wear, checked on load (REQ-279): the five rules of
// specs/004-animated-robots/data-model.md "Rules checked on load".

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "mechapunk/sim/Wardrobe.hpp"
#include "mechapunk/sim/World.hpp"

#include "WorldInternal.hpp"

namespace mechapunk::sim {

namespace {

// The body slots, in `WardrobeSlot` order; every one but hair is needed.
constexpr std::array<std::string_view, 9> kSlotNames{
    "face",      "jaw",        "ears", "torso", "arms",
    "left hand", "right hand", "legs", "hair"};

// What one robot wears, garments and body parts alike, in item order.
std::expected<void, std::string> CheckOutfit(
    const Robot& robot, const std::vector<const Design*>& worn) {
    const auto fail = [](std::string message) {
        return std::unexpected(std::move(message));
    };
    std::array<int, kSlotNames.size()> slots{};
    std::vector<std::string_view> names;
    std::vector<std::string_view> garments;
    const Design* styled = nullptr;
    for (const Design* design : worn) {
        names.push_back(design->name);
        if (!design->slot) {
            garments.push_back(design->name);
            continue;
        }
        ++slots[static_cast<std::size_t>(*design->slot)];
        if (!design->style) {
            continue;
        }
        if (styled != nullptr && styled->style != design->style) {
            return fail(std::format("Robot '{}' wears body parts of two "
                                    "styles, {} and {}",
                                    robot.name, styled->name, design->name));
        }
        styled = design;
    }
    for (std::size_t slot = 0; slot < slots.size(); ++slot) {
        const bool hair =
            slot == static_cast<std::size_t>(WardrobeSlot::Hair);
        if (slots[slot] > 1 || (slots[slot] == 0 && !hair)) {
            return fail(std::format("Robot '{}' has {} parts for its {}",
                                    robot.name, slots[slot], kSlotNames[slot]));
        }
    }
    const auto outfit = FindOutfit(names);
    // The outfit's garments and no others, each once.
    if (!outfit ||
        !std::ranges::is_permutation(garments, outfit->suit->garments)) {
        return fail(std::format("Robot '{}' wears garments that are no "
                                "outfit of its style",
                                robot.name));
    }
    if (!outfit->suit->hairAllowed &&
        slots[static_cast<std::size_t>(WardrobeSlot::Hair)] != 0) {
        return fail(std::format("Robot '{}' wears hair with the suit {}, "
                                "which hides it",
                                robot.name, outfit->suit->name));
    }
    return {};
}

}  // namespace

std::expected<void, std::string> ValidateItems(const WorldState& state) {
    const auto fail = [](std::string message) {
        return std::unexpected(std::move(message));
    };
    std::unordered_map<std::string_view, const Design*> designs;
    for (const Design& design : Designs()) {
        designs.emplace(design.name, &design);
    }
    // The robots are sorted by id (checked before this).
    std::vector<std::vector<const Design*>> worn(state.robots.size());
    EntityId previous;
    for (const Item& item : state.items) {
        if (!item.id.IsValid() || item.id <= previous) {
            return fail(std::format("Item {} has a repeated or out-of-order id",
                                    item.id.value));
        }
        previous = item.id;
        if (item.count == 0) {
            continue;  // Gone, until midnight sweeps it out.
        }
        const bool dress = item.kind == ItemKind::BodyPart ||
                           item.kind == ItemKind::Garment;
        const auto design = designs.find(item.design);
        if (dress ? design == designs.end() || design->second->kind != item.kind
                  : !item.design.empty()) {
            return fail(std::format("Item {}, a {}, has the design '{}', which "
                                    "is not one of its kind",
                                    item.id.value, ItemKindName(item.kind),
                                    item.design));
        }
        if (item.place != ItemPlace::Worn && item.place != ItemPlace::Kept) {
            continue;
        }
        if (!dress) {
            return fail(std::format("Item {}, a {}, is worn or kept, which only body "
                                    "parts and garments are",
                                    item.id.value, ItemKindName(item.kind)));
        }
        const auto robot = std::ranges::lower_bound(state.robots, item.where,
                                                    {}, &Robot::id);
        if (robot == state.robots.end() || robot->id != item.where) {
            return fail(std::format("Item {} is worn by {}, which is no robot",
                                    item.id.value, item.where.value));
        }
        if (item.place == ItemPlace::Kept) {
            continue;  // REQ-370
        }
        worn[static_cast<std::size_t>(robot - state.robots.begin())].push_back(
            design->second);
    }
    for (std::size_t index = 0; index < state.robots.size(); ++index) {
        if (auto outfit = CheckOutfit(state.robots[index], worn[index]);
            !outfit) {
            return outfit;
        }
    }
    return {};
}

}  // namespace mechapunk::sim
