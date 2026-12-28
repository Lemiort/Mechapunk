// The parts of a robot's body: how to name one, the cap that ties the head
// and the torso to the robot's lasting damage, and the mend that follows the
// wear a clinic takes away.
#include "mechapunk/sim/Body.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "mechapunk/sim/World.hpp"

namespace mechapunk::sim {

namespace {

// The parts a robot can be capped in: the ones that cannot be replaced, so
// their condition follows its wear.
constexpr std::array<BodyPart, 2> kCappedParts{BodyPart::Head, BodyPart::Torso};

}  // namespace

PartState& Part(Body& body, BodyPart part) noexcept {
    // The enum has exactly the five parts, in the order of `parts`.
    return body.parts[static_cast<std::size_t>(part)];
}

const PartState& Part(const Body& body, BodyPart part) noexcept {
    return body.parts[static_cast<std::size_t>(part)];
}

// REQ-057
void CapBody(Robot& robot) noexcept {
    // A robot worn out completely has a destroyed head and torso: step L3b
    // scraps on those parts instead of on `wear`, which is the same moment as
    // long as the cap and the mend below keep the parts on the wear.
    const std::int32_t cap = std::max<std::int32_t>(0, kMaxWear - robot.wear);
    for (const BodyPart part : kCappedParts) {
        PartState& state = Part(robot.body, part);
        // Only ever a cap: a part repaired to a better condition than the
        // cap is held down, and a part already worse than it stays worse.
        state.condition = std::min(state.condition, cap);
    }
    robot.needs.condition = std::min(robot.needs.condition, cap);
}

void MendBody(Robot& robot, std::int32_t wearTaken) noexcept {
    // The cap the wear now allows, then as much of the taken wear back as
    // reaches it: a part damaged beyond what the wear explains is mended only
    // by the amount the clinic actually worked.
    const std::int32_t cap = std::max<std::int32_t>(0, kMaxWear - robot.wear);
    for (const BodyPart part : kCappedParts) {
        PartState& state = Part(robot.body, part);
        state.condition = std::min(cap, state.condition + std::max(0, wearTaken));
    }
}

// REQ-060
bool HurtBody(Robot& robot, std::int32_t amount, std::uint64_t tick) noexcept {
    const auto which = static_cast<BodyPart>((robot.id.value + tick) % 5);
    PartState& part = Part(robot.body, which);
    if (part.lost) {
        return false;
    }
    part.condition = std::max<std::int32_t>(0, part.condition - amount);
    // The head and the torso at 0 scrap the robot instead (step L3b); a hand
    // or the legs at 0 are gone, to be fitted again (step L12).
    if (part.condition == 0 && which != BodyPart::Head && which != BodyPart::Torso) {
        part.lost = true;
        return true;
    }
    return false;
}

// REQ-061
std::uint32_t WalkFactorPercent(const Body& body, const BodySettings& settings) noexcept {
    const PartState& legs = Part(body, BodyPart::Legs);
    if (legs.lost) {
        return static_cast<std::uint32_t>(settings.crawlFactor);
    }
    const std::int64_t slow = settings.slowLegsCondition;
    const std::int64_t broken = settings.brokenLegsCondition;
    if (legs.condition >= slow) {
        return 100;
    }
    if (legs.condition <= broken || slow <= broken) {
        return 300;
    }
    return static_cast<std::uint32_t>(100 + 200 * (slow - legs.condition) / (slow - broken));
}

std::uint32_t WorkingHands(const Robot& robot, const BodySettings& settings) noexcept {
    std::uint32_t working = 0;
    for (const BodyPart hand : {BodyPart::LeftHand, BodyPart::RightHand}) {
        const PartState& part = Part(robot.body, hand);
        working += !part.lost && part.condition > settings.brokenHandCondition ? 1 : 0;
    }
    return working;
}

std::uint32_t FreeHands(const Robot& robot, const BodySettings& settings) noexcept {
    const std::uint32_t working = WorkingHands(robot, settings);
    return working > robot.held.size() ? static_cast<std::uint32_t>(working - robot.held.size()) : 0;
}

// REQ-064
void PickUp(Robot& robot, HeldItem item, const BodySettings& settings) {
    if (FreeHands(robot, settings) > 0) {
        robot.held.push_back(item);
    }
}

void PutDown(Robot& robot, HeldItem first, HeldItem second) {
    std::erase_if(robot.held, [&](HeldItem item) { return item == first || item == second; });
}

void MendParts(Robot& robot, RoomKind venue, std::int32_t amount) noexcept {
    if (venue == RoomKind::RepairShop) {
        PartState* worst = nullptr;
        for (const BodyPart part : {BodyPart::LeftHand, BodyPart::RightHand, BodyPart::Legs}) {
            PartState& state = Part(robot.body, part);
            if (!state.lost && (worst == nullptr || state.condition < worst->condition)) {
                worst = &state;
            }
        }
        if (worst != nullptr) {
            worst->condition = std::min(kWholePart, worst->condition + amount);
        }
    } else if (venue == RoomKind::Clinic) {
        const std::int32_t cap = std::max<std::int32_t>(0, kMaxWear - robot.wear);
        for (const BodyPart part : kCappedParts) {
            PartState& state = Part(robot.body, part);
            state.condition = std::max(state.condition, std::min(cap, state.condition + amount));
        }
    }
}

}  // namespace mechapunk::sim
