// Body parts as goods: a hospital or clinic fits one it has or the robot
// carries, in the robot's own style, the black market sells them to take away, and a scrapped robot's hands and legs are sold on
// (specs/012-goods-and-customs/, FR-023).

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <vector>

#include "TradeRules.hpp"
#include "mechapunk/sim/Wardrobe.hpp"

namespace mechapunk::sim {
namespace {

WardrobeSlot SlotOf(BodyPart part) {
    switch (part) {
        case BodyPart::Torso: return WardrobeSlot::Torso;
        case BodyPart::LeftHand: return WardrobeSlot::LeftHand;
        case BodyPart::RightHand: return WardrobeSlot::RightHand;
        case BodyPart::Legs: return WardrobeSlot::Legs;
        case BodyPart::Head: break;  // Never replaced.
    }
    return WardrobeSlot::Face;
}

const Design* FindDesign(std::string_view name) {
    const auto found = std::ranges::find(Designs(), name, &Design::name);
    return found != Designs().end() ? &*found : nullptr;
}

}  // namespace

// The part it wears names the one it needs: same slot, same style.
Good TradeRules::PartFor(const Robot& robot, BodyPart part) {
    for (const std::uint32_t at : At(robot.id)) {
        const Item& item = state_.items[at];
        if (item.place == ItemPlace::Worn && item.kind == ItemKind::BodyPart) {
            const Design* design = FindDesign(item.design);
            if (design != nullptr && design->slot == SlotOf(part)) {
                return {ItemKind::BodyPart, design->name};
            }
        }
    }
    return {ItemKind::BodyPart};
}

bool TradeRules::HasPart(const Room& venue, const Robot& robot, BodyPart part) {
    return First(venue.id, PartFor(robot, part)) != nullptr;
}

std::optional<std::int32_t> TradeRules::FitPart(const Room& venue, const Robot& robot, BodyPart part) {
    const Good good = PartFor(robot, part);
    Item* fresh = First(venue.id, good);
    if (fresh == nullptr) {
        return std::nullopt;
    }
    ++Today(ItemKind::BodyPart).sold;
    SetAside(venue.owner, good);
    return PutOn(*fresh, robot);
}

Item* TradeRules::Kept(const Robot& robot, BodyPart part) {
    const Good good = PartFor(robot, part);
    for (const std::uint32_t at : At(robot.id)) {
        Item& item = state_.items[at];
        if (item.count > 0 && item.place == ItemPlace::Kept && item.design == good.design) {
            return &item;
        }
    }
    return nullptr;
}

bool TradeRules::BuyPart(const Room& market, const Robot& robot, BodyPart part) {
    Item* used = First(market.id, PartFor(robot, part));
    if (used == nullptr) {
        return false;
    }
    ++Today(ItemKind::BodyPart).sold;
    Move(*used, ItemPlace::Kept, robot.id, robot.id);
    return true;
}

std::optional<std::int32_t> TradeRules::FitKept(const Robot& robot, BodyPart part) {
    Item* brought = Kept(robot, part);
    return brought != nullptr ? std::optional{PutOn(*brought, robot)} : std::nullopt;
}

std::optional<BodyPart> TradeRules::ClinicPart(const Room& clinic, const Robot& robot, std::int64_t means) {
    for (const bool brought : {true, false}) {
        for (const BodyPart part : kLimbs) {
            if (Part(robot.body, part).lost &&
                (brought ? Keeps(robot, part) : means >= state_.settings.body.reservePartPrice && HasPart(clinic, robot, part))) {
                return part;
            }
        }
    }
    return std::nullopt;
}

std::int32_t TradeRules::PutOn(Item& fresh, const Robot& robot) {
    for (const std::uint32_t at : At(robot.id)) {
        Item& old = state_.items[at];
        if (old.place == ItemPlace::Worn && old.kind == ItemKind::BodyPart && old.design == fresh.design) {
            ++Today(ItemKind::BodyPart).broken;
            Remove(old);
            break;
        }
    }
    Move(fresh, ItemPlace::Worn, robot.id, robot.id);
    return fresh.condition;
}

void TradeRules::Salvage(const Robot& robot) {
    // The black market with the fewest parts, the first of equals.
    const Room* market = nullptr;
    std::int64_t fewest = 0;
    for (const RoomRef& each : world_.rooms_.RoomsOfKind(RoomKind::BlackMarket)) {
        std::int64_t parts = 0;
        for (const std::uint32_t at : At(each.room->id)) {
            parts += state_.items[at].kind == ItemKind::BodyPart ? 1 : 0;
        }
        if (market == nullptr || parts < fewest) {
            market = each.room;
            fewest = parts;
        }
    }
    const std::int32_t most = std::max<std::int32_t>(
        1, kWholePart - static_cast<std::int32_t>(state_.settings.body.usedPartWear));
    const std::vector<std::uint32_t> all = At(robot.id);  // A copy: the list changes.
    for (const std::uint32_t at : all) {
        Item& item = state_.items[at];
        const Design* design = item.kind == ItemKind::BodyPart ? FindDesign(item.design) : nullptr;
        bool sold = market != nullptr && item.place == ItemPlace::Kept;
        if (sold) {
            Move(item, ItemPlace::Room, market->id, market->owner);  // Never fitted.
            continue;
        }
        for (const BodyPart part : {BodyPart::LeftHand, BodyPart::RightHand, BodyPart::Legs}) {
            const PartState& state = Part(robot.body, part);
            if (market != nullptr && design != nullptr && design->slot == SlotOf(part) && !state.lost &&
                state.condition > 0) {
                item.condition = std::min(state.condition, most);
                Move(item, ItemPlace::Room, market->id, market->owner);
                sold = true;
                break;
            }
        }
        if (!sold) {
            Today(item.kind).scrapped += item.count;
            Remove(item);
        }
    }
}

}  // namespace mechapunk::sim
