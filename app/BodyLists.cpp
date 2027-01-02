// The rows and sentences of the body section on the robot page (task L, step
// L15), as plain functions so they can be tested without a window.
#include "BodyLists.hpp"

#include <array>
#include <cstddef>
#include <format>
#include <string_view>

#include "mechapunk/sim/Body.hpp"

namespace mechapunk {

namespace {
constexpr std::array<std::string_view, 5> kPartNames{"head", "torso", "left hand", "right hand", "legs"};

std::string ItemName(sim::HeldItem item) {
    switch (item) {
        case sim::HeldItem::Shopping:
            return "shopping";
        case sim::HeldItem::Parcel:
            return "a parcel";
        case sim::HeldItem::Baton:
            return "a baton";
        case sim::HeldItem::Tool:
            return "a tool";
        case sim::HeldItem::Load:
            return "a delivery";
    }
    return "something";
}
}  // namespace

std::vector<BodyRow> BodyRows(const RobotFrame& robot) {
    std::vector<BodyRow> rows;
    for (std::size_t index = 0; index < kPartNames.size(); ++index) {
        const sim::PartState& part = robot.body.parts[index];
        rows.push_back({.part = std::string{kPartNames[index]},
                        .condition = part.condition,
                        .lost = part.lost});
    }
    const sim::BodyPart dominant = robot.body.dominantHand;
    const sim::BodyPart other = dominant == sim::BodyPart::LeftHand ? sim::BodyPart::RightHand
                                                                    : sim::BodyPart::LeftHand;
    std::size_t next = 0;
    for (const sim::BodyPart hand : {dominant, other}) {
        if (next < robot.held.size() && !rows[static_cast<std::size_t>(hand)].lost) {
            rows[static_cast<std::size_t>(hand)].held = ItemName(robot.held[next++]);
        }
    }
    return rows;
}

std::vector<std::string> BodySentences(const RobotFrame& robot, const sim::BodySettings& body) {
    std::vector<std::string> said;
    const sim::PartState& legs = sim::Part(robot.body, sim::BodyPart::Legs);
    if (legs.lost) {
        said.emplace_back("has no legs: crawls, five times slower, and only to a hospital or a clinic");
    } else if (legs.condition <= body.brokenLegsCondition) {
        said.emplace_back("legs are broken: only the metro and short walks");
    }
    const std::uint32_t factor = sim::WalkFactorPercent(robot.body, body);
    if (factor > 100 && !legs.lost) {
        said.push_back(std::format("walks {}.{} times slower", factor / 100, (factor % 100) / 10));
    }
    sim::Robot probe;
    probe.body = robot.body;
    probe.held = robot.held;
    const std::uint32_t working = sim::WorkingHands(probe, body);
    if (working < 2) {
        said.push_back(working == 0 ? "no working hand: workshop jobs go badly"
                                    : "one working hand: workshop jobs go badly");
    }
    if (!robot.held.empty() || working < 2) {
        const std::uint32_t free = sim::FreeHands(probe, body);
        said.push_back(free == 0 ? "no hand free"
                                 : (free == 1 ? "one hand free" : "both hands free"));
    }
    const auto lack = [&](sim::BodyPart part) {
        return sim::kWholePart - sim::Part(robot.body, part).condition;
    };
    if (lack(sim::BodyPart::Head) / body.headTalkDivisor > 0) {
        said.push_back(std::format("talks go {} worse", lack(sim::BodyPart::Head) / body.headTalkDivisor));
    }
    if (lack(sim::BodyPart::Head) / body.headLateDivisor > 0) {
        said.push_back(std::format("comes in {} minutes late", lack(sim::BodyPart::Head) / body.headLateDivisor));
    }
    const std::int64_t drain = lack(sim::BodyPart::Torso) / body.torsoDrainDivisor;
    if (drain > 0) {
        said.push_back(std::format("battery drains {}% faster", drain));
    }
    if (robot.wear > body.surgeryWear) {
        said.emplace_back("a new torso would add life");
    }
    return said;
}

}  // namespace mechapunk
