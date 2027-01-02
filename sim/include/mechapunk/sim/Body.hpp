// A robot's body: five parts, each with a condition and a flag saying it is
// gone. The parts decide what the robot can do: the head talking and being
// punctual, the torso the power it carries, the hands holding and working,
// the legs walking. See task L (body parts; its file is in git history) for the rules that wear
// them and repair them.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace mechapunk::sim {

// The robot itself; `CapBody` needs it and World.hpp defines it.
struct Robot;
struct BodySettings;
enum class RoomKind : std::uint8_t;

// REQ-056
enum class BodyPart : std::uint8_t { Head, Torso, LeftHand, RightHand, Legs };

// The parts that can be lost and replaced, the most wanted first.
inline constexpr std::array kLimbs{BodyPart::Legs, BodyPart::LeftHand, BodyPart::RightHand};

// What a robot can carry in a hand: one item per working hand. A courier's
// load takes them all.
enum class HeldItem : std::uint8_t { Shopping, Parcel, Baton, Tool, Load };

// The condition of a part in perfect order.
inline constexpr std::int32_t kWholePart = 1000;

// A part's condition: 1000 whole and 0 destroyed. Nothing else: a part is
// neither replaced nor reshaped by the rules that wear it, and only repairs
// give condition back.
struct PartState {
    std::int32_t condition{1000};
    bool lost{false};

    bool operator==(const PartState&) const = default;
};

// The body of one robot: its five parts and the hand it works with, the one
// that wears faster and does the fine work. The head and the torso are never
// lost: at condition 0 the robot is scrapped instead.
struct Body {
    std::array<PartState, 5> parts;
    BodyPart dominantHand{BodyPart::RightHand};

    bool operator==(const Body&) const = default;
};

// The part of a body, by which part it is.
[[nodiscard]] PartState& Part(Body& body, BodyPart part) noexcept;
[[nodiscard]] const PartState& Part(const Body& body, BodyPart part) noexcept;

// The head and the torso of a robot, and its own condition (`Needs`), can
// never be in better condition than
// its lasting damage allows: `kMaxWear` minus its `wear` (World.hpp). Hands
// and legs are not capped, because they can be lost and replaced. Call this
// wherever a robot's wear grows; it only ever lowers a condition, so a part
// already worse than the cap stays worse.
void CapBody(Robot& robot) noexcept;

// A ward that takes lasting damage away gives the head and the torso back
// the same amount of condition, never more than the cap allows: the basic
// parts follow wear in both directions, while damage the ward has not reached
// stays. Without this the head would remember the worst wear a robot ever
// reached, and a robot whose dodgy part pushed wear to `kMaxWear` one morning
// would die the night a ward had already repaired that wear - the day the
// wear rule let it live (task L, step L3a). Repairing a hand or a leg is
// step L12's rule and gives nothing back here.
void MendBody(Robot& robot, std::int32_t wearTaken) noexcept;

// An injury: takes `amount` condition from one part of the body, never below
// 0. The part is picked by `(robot.id + tick) % 5`, not drawn, so the
// simulation's random stream does not move. A lost part has nothing to hurt.
// A head or a torso hurt down to 0 is destroyed and the robot is scrapped at
// the next midnight (step L3b).
// A hand or the legs hurt to 0 are lost; true when that happened.
bool HurtBody(Robot& robot, std::int32_t amount, std::uint64_t tick) noexcept;

// The hands a robot can hold something in: not lost, and in condition above
// `body.brokenHandCondition`, minus the items it holds (step L9).
[[nodiscard]] std::uint32_t FreeHands(const Robot& robot, const BodySettings& settings) noexcept;

// The hands that work, whatever they hold (step L11: a job needs some).
[[nodiscard]] std::uint32_t WorkingHands(const Robot& robot, const BodySettings& settings) noexcept;

// Takes `item` in a free hand, and does nothing when no hand is free.
void PickUp(Robot& robot, HeldItem item, const BodySettings& settings);

// Puts down everything the robot holds of these two kinds.
void PutDown(Robot& robot, HeldItem first, HeldItem second);

// What a stay of ten minutes at a venue of this kind mends (step L12): in
// either ward of a hospital the worst of the hands and legs, in a treatment
// ward the head and the torso too, up to what the robot's wear allows.
void MendParts(Robot& robot, RoomKind venue, std::int32_t amount) noexcept;

// What a walk costs for these legs, in percent of the minutes a healthy robot
// needs: 100 at or above `body.slowLegsCondition`, rising linearly to 300 at
// `body.brokenLegsCondition`, and `body.crawlFactor` when the legs are lost
// (step L7).
[[nodiscard]] std::uint32_t WalkFactorPercent(const Body& body, const BodySettings& settings) noexcept;

// What `World::TravelMinutesFor` returns for a trip the robot cannot make.
inline constexpr std::uint32_t kCannotTravel = UINT32_MAX;

}  // namespace mechapunk::sim
