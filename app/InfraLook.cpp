#include "InfraLook.hpp"

#include <cmath>

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include "CityMetroInternal.hpp"

namespace mechapunk {
namespace {

using glm::vec3;
using cityview_detail::kCanopy;
using cityview_detail::kConcrete;
using cityview_detail::kRail;
using cityview_detail::kBumper;
using cityview_detail::kTrackSteel;

constexpr float kViaductModelWidth = 3.6F;
constexpr float kViaductModelLength = 2.0F;
constexpr float kViaductModelHeight = 0.7F;
constexpr float kPierCapMeters = 1.2F;
constexpr float kPierFootMeters = 0.4F;
constexpr vec3 kCanopyLamp{1.0F, 0.85F, 0.6F};
// The benches' middles from the platform's edge (the model reaches 0.2 m in
// front of its middle), and their places along it.
constexpr float kBenchAcross = cityview_detail::kBenchRowMeters + 0.2F;
constexpr std::array<float, 2> kBenchesAlong{-7.0F, 7.0F};

// Turned so the model's +z runs along `direction` (level only).
float YawAlong(vec3 direction) {
    return glm::degrees(std::atan2(direction.x, direction.z));
}

// Turned so the model's +x runs along `direction`.
float YawAcross(vec3 direction) {
    return glm::degrees(std::atan2(-direction.z, direction.x));
}

// A model from `from` to `to` along its z, `modelMeters` long as
// modelled, tilted to the span's slope.
Transform Spanning(vec3 from, vec3 to, float modelMeters, float widthScale, float unit) {
    const vec3 span = to - from;
    const float length = glm::length(span);
    const float pitch = length > 0.0F ? -glm::degrees(std::asin(span.y / length)) : 0.0F;
    return {.position = (from + to) * 0.5F,
            .rotationDegrees = {pitch, glm::degrees(std::atan2(span.x, span.z)), 0.0F},
            .scale = {unit * widthScale, unit, length / modelMeters}};
}

}  // namespace

const char* InfraPieceName(InfraPiece piece) {
    using enum InfraPiece;
    switch (piece) {
        case Viaduct: return "metro_viaduct";
        case Rail: return "metro_rail";
        case PierCap: return "metro_pier_cap";
        case PierShaft: return "metro_pier_shaft";
        case PierFoot: return "metro_pier_foot";
        case Canopy: return "metro_canopy";
        case CanopyLights: return "metro_canopy_lights";
        case Bench: return "metro_bench";
        case SignPost: return "metro_sign_post";
        case BufferStop: return "metro_buffer_stop";
        case BufferHeads: return "metro_buffer_heads";
        case Count: break;
    }
    return "";
}

InfraItem ViaductBetween(vec3 from, vec3 to, float widthMeters, float unit) {
    return {.piece = InfraPiece::Viaduct,
            .transform = Spanning(from, to, kViaductModelLength, widthMeters / kViaductModelWidth, unit),
            .color = kConcrete,
            .pattern = Pattern::Concrete};
}

Transform BeamOf(const InfraItem& viaduct) {
    const Transform& span = viaduct.transform;
    const vec3 scale{span.scale.x * kViaductModelWidth, span.scale.y * kViaductModelHeight, span.scale.z * kViaductModelLength};
    // The model hangs from the track's height, the cube stands on its base.
    const float pitch = glm::radians(span.rotationDegrees.x);
    const float yaw = glm::radians(span.rotationDegrees.y);
    const vec3 up{std::sin(yaw) * std::sin(pitch), std::cos(pitch), std::cos(yaw) * std::sin(pitch)};
    return {.position = span.position - (up * scale.y), .rotationDegrees = span.rotationDegrees, .scale = scale};
}

InfraItem RailBetween(vec3 from, vec3 to, float unit) {
    return {.piece = InfraPiece::Rail,
            .transform = Spanning(from, to, 1.0F, 1.0F, unit),
            .color = kRail,
            .finish = Finish::Metal};
}

std::vector<InfraItem> PierUnder(vec3 top, vec3 along, float deckMeters, float unit) {
    const float yaw = YawAlong(along);
    const float capTop = top.y - (deckMeters * unit);
    const float shaftFrom = kPierFootMeters * unit;
    const float shaftTo = capTop - (kPierCapMeters * unit);
    const auto at = [&](InfraPiece piece, float y, vec3 scale) {
        return InfraItem{.piece = piece,
                         .transform = {.position = {top.x, y, top.z},
                                       .rotationDegrees = {0.0F, yaw, 0.0F},
                                       .scale = scale},
                         .color = kConcrete,
                         .pattern = Pattern::Concrete};
    };
    std::vector<InfraItem> pier{at(InfraPiece::PierFoot, 0.0F, vec3(unit)),
                                at(InfraPiece::PierCap, capTop, vec3(unit))};
    if (shaftTo > shaftFrom) {
        pier.push_back(at(InfraPiece::PierShaft, shaftFrom, {unit, shaftTo - shaftFrom, unit}));
    }
    return pier;
}

std::array<InfraItem, 2> BufferStopAt(vec3 at, vec3 toTrain, float unit) {
    const Transform transform{.position = at,
                              .rotationDegrees = {0.0F, YawAlong(toTrain), 0.0F},
                              .scale = vec3(unit)};
    return {InfraItem{.piece = InfraPiece::BufferStop,
                      .transform = transform,
                      .color = kTrackSteel,
                      .finish = Finish::Satin},
            InfraItem{.piece = InfraPiece::BufferHeads,
                      .transform = transform,
                      .color = kBumper,
                      .glows = true,
                      .finish = Finish::Gloss}};
}

std::vector<InfraItem> PlatformFurniture(vec3 edge, vec3 out, float unit) {
    const float yaw = YawAcross(out);
    const auto at = [&](InfraPiece piece, vec3 position, vec3 color, bool glows) {
        return InfraItem{.piece = piece,
                         .transform = {.position = position,
                                       .rotationDegrees = {0.0F, yaw, 0.0F},
                                       .scale = vec3(unit)},
                         .color = color,
                         .glows = glows,
                         .finish = glows || piece == InfraPiece::Bench ? Finish::Satin : Finish::Matte,
                         .pattern = piece == InfraPiece::Canopy ? Pattern::Concrete : Pattern::None};
    };
    std::vector<InfraItem> items{at(InfraPiece::Canopy, edge, kCanopy, false),
                                 at(InfraPiece::CanopyLights, edge, kCanopyLamp, true)};
    // Along the platform: the canopy's +z, turned with it.
    const vec3 along{out.z, 0.0F, -out.x};
    for (const float place : kBenchesAlong) {
        items.push_back(at(InfraPiece::Bench, edge + (out * (kBenchAcross * unit)) + (along * (place * unit)),
                           kTrackSteel, false));
    }
    return items;
}

InfraItem SignPostAt(vec3 foot, float unit) {
    return {.piece = InfraPiece::SignPost,
            .transform = {.position = foot, .scale = vec3(unit)},
            .color = kTrackSteel,
            .finish = Finish::Satin};
}

}  // namespace mechapunk
