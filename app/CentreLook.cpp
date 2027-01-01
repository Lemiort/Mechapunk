// REQ-303
// See CentreLook.hpp.

#include "CentreLook.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <numbers>
#include <string>

#include <glm/trigonometric.hpp>

#include "mechapunk/sim/Centre.hpp"
#include "mechapunk/sim/Land.hpp"

namespace mechapunk {

namespace {

using glm::vec3;

constexpr vec3 kStone{0.27F, 0.26F, 0.25F};
constexpr vec3 kDarkStone{0.16F, 0.16F, 0.18F};
constexpr vec3 kLawn{0.16F, 0.32F, 0.17F};
constexpr vec3 kBronze{0.42F, 0.27F, 0.13F};
constexpr vec3 kClockFace{0.92F, 0.84F, 0.62F};
constexpr vec3 kClockHand{0.03F, 0.03F, 0.035F};

// The sides of the tower as the clock's faces look: south, east, north, west.
constexpr std::array<vec3, 4> kClockSides{
    {{0.0F, 0.0F, 1.0F}, {1.0F, 0.0F, 0.0F}, {0.0F, 0.0F, -1.0F}, {-1.0F, 0.0F, 0.0F}}};

constexpr float kLot = static_cast<float>(sim::kSquareLotMeters);
// The base paves the margin round the lot too, up to the pavements.
constexpr float kPaved = kLot + (2.0F * static_cast<float>(sim::kLotMarginMeters));

// The beds: six meters wide, 24 long, their middles 42 m from the square's.
constexpr float kBedOut = 42.0F;
constexpr float kBedAlong = 24.0F;
constexpr float kBedWidth = 6.0F;
constexpr float kBedLength = 24.0F;
constexpr float kBedHeight = 0.4F;

SquareShape MakeSquare() {
    SquareShape square;
    const auto slab = [&](vec3 middle, vec3 size, vec3 color, Pattern pattern) {
        square.slabs.push_back({.middle = middle, .size = size, .color = color, .pattern = pattern});
    };
    // On top of the highest slab under it; every slab is laid before the
    // props that stand on it.
    const auto prop = [&](PropKind kind, vec3 offset, float yaw) {
        for (const SquareSlab& under : square.slabs) {
            if (std::abs(offset.x - under.middle.x) <= under.size.x * 0.5F &&
                std::abs(offset.z - under.middle.z) <= under.size.z * 0.5F) {
                offset.y = std::max(offset.y, under.size.y);
            }
        }
        square.props.push_back({.kind = kind, .offset = offset, .yawDegrees = yaw});
    };
    // Each layer a little higher than the one below, so none fight for depth.
    slab(vec3(0.0F), {kPaved, 0.15F, kPaved}, kStone, Pattern::Paving);
    slab(vec3(0.0F), {8.0F, 0.17F, kLot}, kDarkStone, Pattern::Paving);
    slab(vec3(0.0F), {kLot, 0.18F, 8.0F}, kDarkStone, Pattern::Paving);
    slab(vec3(0.0F), {36.0F, 0.2F, 36.0F}, kDarkStone, Pattern::Paving);
    slab(vec3(0.0F), {33.0F, 0.22F, 33.0F}, kStone, Pattern::Paving);

    // Beds along the west, east and north sides; the south side is open to
    // the station. Benches stand on their inner sides and look at the middle.
    struct Bed {
        vec3 middle;
        bool alongX;
        vec3 inward;
    };
    constexpr std::array<Bed, 6> kBeds{{
        {{-kBedOut, 0.0F, -kBedAlong}, false, {1.0F, 0.0F, 0.0F}},
        {{-kBedOut, 0.0F, kBedAlong}, false, {1.0F, 0.0F, 0.0F}},
        {{kBedOut, 0.0F, -kBedAlong}, false, {-1.0F, 0.0F, 0.0F}},
        {{kBedOut, 0.0F, kBedAlong}, false, {-1.0F, 0.0F, 0.0F}},
        {{-kBedAlong, 0.0F, -kBedOut}, true, {0.0F, 0.0F, 1.0F}},
        {{kBedAlong, 0.0F, -kBedOut}, true, {0.0F, 0.0F, 1.0F}},
    }};
    int turned = 0;
    for (const Bed& bed : kBeds) {
        const vec3 along = bed.alongX ? vec3{1.0F, 0.0F, 0.0F} : vec3{0.0F, 0.0F, 1.0F};
        const auto size = [&](float less, float height) {
            const float length = kBedLength - less;
            const float width = kBedWidth - less;
            return bed.alongX ? vec3{length, height, width} : vec3{width, height, length};
        };
        slab(bed.middle, size(0.0F, kBedHeight), kDarkStone, Pattern::Concrete);
        slab(bed.middle, size(0.6F, kBedHeight + 0.05F), kLawn, Pattern::Grass);
        for (const float at : {-9.0F, -3.0F, 3.0F, 9.0F}) {
            prop(PropKind::Tree, bed.middle + (along * at), static_cast<float>((turned++ * 37) % 360));
        }
        const float yaw = glm::degrees(std::atan2(bed.inward.x, bed.inward.z));
        for (const float at : {-6.0F, 6.0F}) {
            prop(PropKind::Bench, bed.middle + (bed.inward * ((kBedWidth * 0.5F) + 0.8F)) + (along * at), yaw);
        }
    }
    // A ring of benches with their backs to the monument.
    constexpr int kRing = 8;
    for (int bench = 0; bench < kRing; ++bench) {
        const float angle = (static_cast<float>(bench) + 0.5F) * 2.0F * std::numbers::pi_v<float> / kRing;
        const vec3 out{std::sin(angle), 0.0F, std::cos(angle)};
        prop(PropKind::Bench, out * 13.0F, glm::degrees(angle));
    }
    // Lamps at the corners of the middle and either side of the avenues'
    // ends, their heads over the paving toward the middle.
    for (const vec3 at : {vec3{-20.0F, 0.0F, -20.0F}, vec3{20.0F, 0.0F, -20.0F}, vec3{-20.0F, 0.0F, 20.0F},
                          vec3{20.0F, 0.0F, 20.0F}, vec3{-6.0F, 0.0F, -48.0F}, vec3{6.0F, 0.0F, -48.0F},
                          vec3{-6.0F, 0.0F, 48.0F}, vec3{6.0F, 0.0F, 48.0F}, vec3{-48.0F, 0.0F, -6.0F},
                          vec3{48.0F, 0.0F, -6.0F}}) {
        prop(PropKind::StreetLamp, at, glm::degrees(std::atan2(-at.x, -at.z)));
    }
    // Two over the music, which plays in the evening. REQ-313
    for (const float side : {-1.0F, 1.0F}) {
        prop(PropKind::StreetLamp, kPerformerSpot + vec3{side * 8.0F, 0.0F, -2.4F}, -90.0F * side);
    }
    return square;
}

}  // namespace

const char* CentrePieceName(CentrePiece piece) {
    switch (piece) {
        case CentrePiece::MonumentPlinth: return "centre_monument_plinth";
        case CentrePiece::MonumentFigure: return "centre_monument_figure";
        case CentrePiece::ClockFace: return "centre_clock_face";
        case CentrePiece::ClockRim: return "centre_clock_rim";
        case CentrePiece::Emblem: return "centre_emblem";
        case CentrePiece::Count: break;
    }
    return "";
}

sim::EntityId OpenedUp(const sim::City& city, sim::EntityId chosen) {
    return city.centre && chosen == city.centre->square ? sim::EntityId{} : chosen;
}

const SquareShape& ShapeOfSquare() {
    static const SquareShape square = MakeSquare();
    return square;
}

const std::vector<SquareSeat>& SquareSeats() {
    static const std::vector<SquareSeat> seats = [] {
        std::vector<SquareSeat> made;
        for (const ParkProp& prop : ShapeOfSquare().props) {
            if (prop.kind != PropKind::Bench) {
                continue;
            }
            const float yaw = glm::radians(prop.yawDegrees);
            const vec3 right{std::cos(yaw), 0.0F, -std::sin(yaw)};
            for (const float side : {-0.4F, 0.4F}) {
                made.push_back({.position = prop.offset + (right * side), .yawDegrees = prop.yawDegrees});
            }
        }
        return made;
    }();
    return seats;
}

std::vector<ObjectDraw> MonumentDraws() {
    const auto piece = [](CentrePiece which, vec3 color, Finish finish, Pattern pattern) {
        return ObjectDraw{.mesh = std::string{"models/centre/"} + CentrePieceName(which),
                          .transform = {.position = vec3(0.0F), .rotationDegrees = vec3(0.0F), .scale = vec3(1.0F)},
                          .color = color,
                          .finish = finish,
                          .pattern = pattern};
    };
    return {piece(CentrePiece::MonumentPlinth, kDarkStone, Finish::Matte, Pattern::Concrete),
            piece(CentrePiece::MonumentFigure, kBronze, Finish::Satin, Pattern::None)};
}

// REQ-313
std::vector<ObjectDraw> FloodDraws() {
    std::vector<ObjectDraw> draws;
    for (const FloodLamp& flood : kMonumentFloods) {
        draws.push_back({.mesh = {},
                         .transform = {.position = flood.lens - vec3{0.0F, 0.19F, 0.0F}, .rotationDegrees = {0.0F, 45.0F, 0.0F}, .scale = {0.6F, 0.32F, 0.4F}},
                         .color = {0.08F, 0.08F, 0.1F},
                         .finish = Finish::Metal});
        draws.push_back({.mesh = {},
                         .transform = {.position = flood.lens, .rotationDegrees = {0.0F, 45.0F, 0.0F}, .scale = {0.5F, 0.06F, 0.3F}},
                         .color = glm::min(flood.color, vec3(1.0F)),
                         .glow = flood.color});
    }
    return draws;
}

// REQ-306
ClockHands HandsAt(double minuteOfDay) {
    return {.hourDegrees = static_cast<float>(std::fmod(minuteOfDay, 720.0) * 0.5),
            .minuteDegrees = static_cast<float>(std::fmod(minuteOfDay, 60.0) * 6.0)};
}

float ClockWallMeters(vec3 out) {
    // The heads stand back from the lot's front and rear; the panels on the
    // sides stand out of it.
    return out.x != 0.0F ? (static_cast<float>(sim::kCityHallWidthMeters) * 0.5F) + kCityHallPanelMeters
                         : (static_cast<float>(sim::kCityHallDepthMeters) * 0.5F) - kCityHallHeadMeters;
}

ObjectDraw EmblemDraw() {
    constexpr float kWall = (static_cast<float>(sim::kCityHallDepthMeters) * 0.5F) + 0.6F;
    return {.mesh = std::string{"models/centre/"} + CentrePieceName(CentrePiece::Emblem),
            .transform = {.position = {0.0F, 17.6F, kWall}, .rotationDegrees = vec3(0.0F), .scale = vec3(1.0F)},
            .color = {0.62F, 0.42F, 0.12F},
            .glow = {0.5F, 0.32F, 0.08F},
            .finish = Finish::Metal};
}

std::vector<ObjectDraw> ClockFaceDraws() {
    std::vector<ObjectDraw> draws;
    for (const vec3 out : kClockSides) {
        const Transform at{.position = (out * ClockWallMeters(out)) + vec3{0.0F, kClockHeightMeters, 0.0F},
                           .rotationDegrees = {0.0F, glm::degrees(std::atan2(out.x, out.z)), 0.0F},
                           .scale = vec3(1.0F)};
        // The face glows at any hour; by day the sun outshines it.
        draws.push_back({.mesh = std::string{"models/centre/"} + CentrePieceName(CentrePiece::ClockFace),
                         .transform = at,
                         .color = kClockFace,
                         .glow = kClockFace * 1.2F});
        draws.push_back({.mesh = std::string{"models/centre/"} + CentrePieceName(CentrePiece::ClockRim),
                         .transform = at,
                         .color = kClockHand,
                         .finish = Finish::Metal});
    }
    return draws;
}

std::vector<ObjectDraw> ClockHandDraws(double minuteOfDay) {
    const ClockHands hands = HandsAt(minuteOfDay);
    std::vector<ObjectDraw> draws;
    for (const vec3 out : kClockSides) {
        // A box that stands on the middle of the face and leans clockwise as
        // one sees it from outside: about z on the south and north faces,
        // about x on the other two.
        const auto hand = [&](float degrees, float length, float width, float away) {
            const bool alongX = out.x != 0.0F;
            draws.push_back({.mesh = {},
                             .transform = {.position = (out * (ClockWallMeters(out) + away)) +
                                                       vec3{0.0F, kClockHeightMeters, 0.0F},
                                           .rotationDegrees = {-degrees * out.x, 0.0F, -degrees * out.z},
                                           .scale = {alongX ? 0.12F : width, length, alongX ? width : 0.12F}},
                             .color = kClockHand});
        };
        hand(hands.hourDegrees, 3.8F, 0.8F, 0.58F);
        hand(hands.minuteDegrees, 5.9F, 0.5F, 0.76F);
    }
    return draws;
}

std::vector<ObjectDraw> SquareDraws() {
    std::vector<ObjectDraw> draws;
    const SquareShape& square = ShapeOfSquare();
    for (const SquareSlab& slab : square.slabs) {
        draws.push_back({.mesh = {},
                         .transform = {.position = slab.middle, .rotationDegrees = vec3(0.0F), .scale = slab.size},
                         .color = slab.color,
                         .pattern = slab.pattern});
    }
    for (const ParkProp& prop : square.props) {
        for (ObjectDraw& draw : PropDrawsAt(prop.kind, prop.offset, prop.yawDegrees)) {
            draws.push_back(std::move(draw));
        }
    }
    for (ObjectDraw& draw : MonumentDraws()) {
        draws.push_back(std::move(draw));
    }
    for (ObjectDraw& draw : FloodDraws()) {
        draws.push_back(std::move(draw));
    }
    return draws;
}

}  // namespace mechapunk
