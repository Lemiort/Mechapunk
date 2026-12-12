#pragma once

// Constants and helpers shared by the source files that implement CityView.
// Private to the City*.cpp files that implement CityView: never include it
// from anywhere else.

#include "CityView.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <numbers>
#include <optional>
#include <set>
#include <span>
#include <tuple>
#include <unordered_set>
#include <utility>
#include <vector>
#include <glm/common.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>
#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/Random.hpp"
#include "mechapunk/sim/Venues.hpp"

namespace mechapunk {
namespace cityview_detail {

using glm::vec2;

using glm::vec3;

constexpr float kS = CityView::kUnitsPerMeter;

constexpr float kStreetWidth = static_cast<float>(sim::kStreetWidthMeters) * kS;

constexpr float kStreetHeight = 0.08F * kS;

constexpr float kBuildingWidth = kFootprintWidthMeters * kS;

constexpr float kBuildingDepth = kFootprintDepthMeters * kS;

constexpr float kSlabMeters = 0.2F;

// Robots in apartments sleep in this part of the day, else sit on the sofa.
constexpr double kBedtime = (21.0 * 60.0) + 30.0;

constexpr double kWakeUp = 7.0 * 60.0;

constexpr float kSidingSpacing = 4.2F;

// Neon, bulbs and screens shine this many times their color: above 1, so
// they bloom, while lit windows stay below and don't.
constexpr float kGlow = 3.0F;

constexpr vec3 kConcrete{0.3F, 0.31F, 0.35F};

constexpr vec3 kSelected{1.0F, 1.0F, 1.0F};

constexpr std::array kRobotAccents{
    vec3{0.85F, 0.3F, 0.2F}, vec3{0.2F, 0.55F, 0.85F}, vec3{0.9F, 0.75F, 0.2F},
    vec3{0.3F, 0.7F, 0.4F},  vec3{0.7F, 0.35F, 0.8F},  vec3{0.25F, 0.75F, 0.75F},
    vec3{0.9F, 0.5F, 0.15F}, vec3{0.55F, 0.55F, 0.6F}};

inline vec3 StoreNeon(sim::RoomKind kind) {
    switch (kind) {
        case sim::RoomKind::Bar:
            return {1.0F, 0.15F, 0.6F};
        case sim::RoomKind::Diner:
            return {1.0F, 0.5F, 0.1F};
        case sim::RoomKind::ChargingBay:
            return {0.2F, 1.0F, 0.4F};
        case sim::RoomKind::RepairShop:
            return {0.25F, 0.5F, 1.0F};
        case sim::RoomKind::Arcade:
            return {0.7F, 0.2F, 1.0F};
        case sim::RoomKind::Shop:
            return {1.0F, 0.9F, 0.2F};
        case sim::RoomKind::Clinic:
            return {0.6F, 1.0F, 0.9F};
        case sim::RoomKind::BlackMarket:
            return {0.9F, 0.08F, 0.08F};
        case sim::RoomKind::PoliceStation:
            return {0.3F, 0.6F, 1.0F};
        default:
            return {1.0F, 1.0F, 1.0F};
    }
}

// A ground-floor sign that glows in its colour: every venue, plus the police
// station (not a venue, but not "to let" either).
inline bool KindHasNeonSign(sim::RoomKind kind) {
    return sim::IsVenue(kind) || kind == sim::RoomKind::PoliceStation;
}

// Room lamps: warm at home and in venues, cool at work. Lamps beyond the
// pool stay dark.
constexpr std::size_t kLampPool = 32;

// Sun height in [-1, 1]: rises at 06:00, highest at 13:00, sets at 20:00.
inline float SunHeight(double minuteOfDay) {
    constexpr double kSunrise = 6.0 * 60.0;
    constexpr double kDaylight = 14.0 * 60.0;
    const double phase = (minuteOfDay - kSunrise) / kDaylight;
    return static_cast<float>(std::sin(phase * std::numbers::pi));
}

// What a robot's body shows on its figure (task L, step L14): the parts and
// the held items the frame carries, instead of a guess from the room it left.
inline FigureBody FigureBodyOf(const RobotFrame& robot, const sim::BodySettings& settings) {
    const auto part = [&](sim::BodyPart which) -> const sim::PartState& {
        return sim::Part(robot.body, which);
    };
    FigureBody look;
    look.limp = !part(sim::BodyPart::Legs).lost &&
                part(sim::BodyPart::Legs).condition < settings.slowLegsCondition;
    look.leftHand = !part(sim::BodyPart::LeftHand).lost;
    look.rightHand = !part(sim::BodyPart::RightHand).lost;
    for (std::size_t index = 0; index < robot.body.parts.size(); ++index) {
        if (!robot.body.parts[index].lost && robot.body.parts[index].condition < kDentCondition) {
            look.dents = static_cast<std::uint8_t>(look.dents | (1U << index));
        }
    }
    for (const sim::HeldItem item : robot.held) {
        look.shopping = look.shopping || item == sim::HeldItem::Shopping;
        look.parcel = look.parcel || item == sim::HeldItem::Parcel;
        look.baton = look.baton || item == sim::HeldItem::Baton;
        look.tool = look.tool || item == sim::HeldItem::Tool;
    }
    return look;
}

inline vec3 Accent(sim::EntityId robot, std::uint32_t gangColor) {
    if (gangColor != 0) {
        return vec3{
            static_cast<float>((gangColor >> 16) & 0xFF) / 255.0F,
            static_cast<float>((gangColor >> 8) & 0xFF) / 255.0F,
            static_cast<float>(gangColor & 0xFF) / 255.0F};
    }
    return kRobotAccents.at(static_cast<std::size_t>(
        (robot.value * 2654435761ULL >> 9U) % kRobotAccents.size()));
}

// A building's plan metres to world units for its shape: `meters` turned by
// the facing's quarter turns about +y (task X, decision 6: a quarter turn
// maps +z to +x, so facing 0 keeps the plans, 1 turns the front to +x, 2 to
// -z and 3 to -x), scaled by kS and placed on the building's centre. Facing
// 2 is the old `turned` turn: (-x, y, -z).
inline vec3 ShapeToWorld(const CityView::BuildingShape& shape, vec3 meters) {
    vec3 turned = meters;
    switch (shape.facing) {
        case 1:
            turned = vec3{meters.z, meters.y, -meters.x};
            break;
        case 2:
            turned = vec3{-meters.x, meters.y, -meters.z};
            break;
        case 3:
            turned = vec3{-meters.z, meters.y, meters.x};
            break;
        default:
            break;
    }
    return shape.center + (turned * kS);
}

// The yaw of a building's front in degrees, a quarter turn per facing (task
// X, decision 6), for the calls that turn a model or a batch.
inline float ShapeYawDegrees(const CityView::BuildingShape& shape) {
    return 90.0F * static_cast<float>(shape.facing);
}

// The building's half sizes as the world's x and z extents: the lot's width
// runs along its street, so the two swap when the front faces +x or -x
// (facing 1 and 3).
inline vec2 ShapeHalfExtentsXZ(const CityView::BuildingShape& shape) {
    if (shape.facing == 1 || shape.facing == 3) {
        return vec2{shape.halfDepth, shape.halfWidth};
    }
    return vec2{shape.halfWidth, shape.halfDepth};
}

// Across a line, toward its left when facing up it: the -1 side is on the
// right, so trains keep right. (Right of a way is cross(way, up).)
inline vec3 AcrossOf(sim::LineAxis axis) {
    return axis == sim::LineAxis::Row ? vec3{0.0F, 0.0F, -1.0F} : vec3{1.0F, 0.0F, 0.0F};
}

// The up track is on the -1 side of a line, the down track on the +1 side:
// each on the right of the trains running on it.
inline float SideOf(sim::Direction direction) {
    return direction == sim::Direction::Up ? -1.0F : 1.0F;
}

// The two cars' middles, ahead of and behind the train's middle.
constexpr std::array<float, 2> kCarOffsets{-6.8F, 6.8F};

// Over the deck: the car's floor, and the platforms' level with it.
constexpr float kCarFloorMeters = 1.15F;
constexpr float kPlatformMeters = kCarFloorMeters;

// A door's inside and outside, across the car from its middle.
constexpr float kDoorInsideMeters = 1.1F;

constexpr float kDoorOutsideMeters = 2.0F;

inline vec3 RightOf(vec3 forward) {
    return glm::normalize(glm::cross(forward, vec3{0.0F, 1.0F, 0.0F}));
}

}  // namespace cityview_detail
using namespace cityview_detail;
}  // namespace mechapunk
