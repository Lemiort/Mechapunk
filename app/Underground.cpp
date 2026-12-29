// REQ-315
#include "Underground.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include "CityMetroInternal.hpp"
#include "mechapunk/sim/Centre.hpp"
#include "mechapunk/sim/Guideway.hpp"

namespace mechapunk {
namespace {

constexpr float kBoxAcross = 6.7F;   // The station's walls from the middle of its tracks.
constexpr float kTunnelAcross = 4.05F;
constexpr float kWall = 0.3F;
constexpr float kHeadroom = 4.6F;    // From the rails to a tunnel's ceiling.
constexpr float kParapet = 1.0F;     // The wall round an opening, over the street.
constexpr float kStairsMiddle = kPlatformOuter - 0.6F;
constexpr float kStairsHalf = 0.9F;
constexpr float kPieceMeters = 2.0F;
constexpr float kFrontsReach = 40.0F;
constexpr float kCrossingHalf = static_cast<float>(sim::kStreetWidthMeters) * 0.5F;

constexpr vec3 kLining{0.22F, 0.23F, 0.26F};
constexpr float kStrip = 0.1F;       // A glowing strip on a wall's edge.
constexpr vec3 kTiles{0.25F, 0.27F, 0.31F};
constexpr vec3 kLamps{1.0F, 0.88F, 0.68F};

// A line through the interchange: the height of its track along the street, in
// meters from the interchange, one entry a meter.
struct Profile {
    bool alongX{};
    float x{}, z{};  // The interchange.
    float first{};
    std::vector<std::optional<float>> heights;

    [[nodiscard]] float Last() const { return first + static_cast<float>(heights.size()) - 1.0F; }
    [[nodiscard]] std::optional<float> At(float along) const {
        const auto index = static_cast<std::int64_t>(std::lround(along - first));
        if (index < 0 || index >= static_cast<std::int64_t>(heights.size())) {
            return std::nullopt;
        }
        return heights[static_cast<std::size_t>(index)];
    }
    [[nodiscard]] GroundRect Rect(float from, float to, float acrossFrom, float acrossTo) const {
        return alongX ? GroundRect{x + from, z + acrossFrom, x + to, z + acrossTo}
                      : GroundRect{x + acrossFrom, z + from, x + acrossTo, z + to};
    }
};

std::vector<Profile> ProfilesOf(const sim::City& city) {
    std::vector<Profile> profiles;
    if (!city.centre) {
        return profiles;
    }
    const sim::CityNode& middle = city.nodes[city.centre->interchange.value];
    for (const bool alongX : {true, false}) {
        std::vector<std::pair<float, float>> points;
        for (std::uint32_t index = 0; index < city.guideway.segments.size(); ++index) {
            const sim::TrackSegment& segment = city.guideway.segments[index];
            const sim::TrackPoint& a = city.guideway.nodes[segment.from.node];
            const sim::TrackPoint& b = city.guideway.nodes[segment.to.node];
            const auto near = [&](const sim::TrackPoint& p) {
                return std::abs((alongX ? p.z : p.x) - ((alongX ? middle.z : middle.x) * 1000)) <= 2500;
            };
            const bool sameWay = std::abs(alongX ? b.x - a.x : b.z - a.z) > std::abs(alongX ? b.z - a.z : b.x - a.x);
            if (!near(a) || !near(b) || !sameWay) {
                continue;
            }
            const double length = static_cast<double>(segment.lengthMm);
            const int steps = std::max(1, static_cast<int>(std::ceil(length / 500.0)));
            for (int step = 0; step <= steps; ++step) {
                const sim::TrackPose pose = sim::PoseAt(city.guideway, {.segment = index, .forward = true}, length * step / steps);
                points.emplace_back(static_cast<float>(alongX ? pose.x - middle.x : pose.z - middle.z), static_cast<float>(pose.y));
            }
        }
        if (std::ranges::none_of(points, [](const auto& point) { return point.second < 0.0F; })) {
            continue;
        }
        const auto [low, high] = std::ranges::minmax(points, {}, &std::pair<float, float>::first);
        Profile profile{.alongX = alongX, .x = static_cast<float>(middle.x), .z = static_cast<float>(middle.z),
                        .first = std::floor(low.first), .heights = {}};
        profile.heights.resize(static_cast<std::size_t>(std::ceil(high.first) - profile.first) + 1);
        for (const auto& [along, height] : points) {
            std::optional<float>& at = profile.heights[static_cast<std::size_t>(std::lround(along - profile.first))];
            at = at ? std::min(*at, height) : height;
        }
        profiles.push_back(std::move(profile));
    }
    return profiles;
}

// The stretches of a line whose track lies between two heights.
std::vector<Stretch> Between(const Profile& profile, float low, float high) {
    std::vector<Stretch> found;
    bool inside = false;
    for (std::size_t index = 0; index < profile.heights.size(); ++index) {
        const std::optional<float>& height = profile.heights[index];
        const bool in = height && *height > low && *height < high;
        const float along = profile.first + static_cast<float>(index);
        if (in && !inside) {
            found.push_back({along, along});
        }
        if (in) {
            found.back().to = along;
        }
        inside = in;
    }
    return found;
}

// How far from the interchange the stairs of a platform at `deck` come up.
float StairsReach(float deck) {
    return kPlatformHalfLength + (1.5F * std::abs(deck + kPlatformMeters));
}

bool HasStation(const sim::City& city, const Profile& profile) {
    return std::ranges::any_of(city.guideway.platforms, [&](const sim::Platform& platform) {
        const sim::TrackPose pose = sim::PoseAt(city.guideway, {.segment = platform.segment, .forward = true},
                                                static_cast<double>(platform.centerMm));
        const bool alongX = std::abs(pose.dx) > std::abs(pose.dz);
        return pose.y < 0.0 && alongX == profile.alongX;
    });
}

}  // namespace

bool MayBeDug(const sim::City& city, const sim::CityEdge& street) {
    if (!city.centre) {
        return false;
    }
    const sim::CityNode& a = city.nodes[street.from.value];
    const sim::CityNode& b = city.nodes[street.to.value];
    const sim::CityNode& middle = city.nodes[city.centre->interchange.value];
    const bool alongX = a.z == b.z;
    if (alongX ? a.z != middle.z : a.x != middle.x) {
        return false;
    }
    return sim::DeckAt(city, a, alongX) < 0 || sim::DeckAt(city, b, alongX) < 0;
}

Underground UndergroundOf(const sim::City& city) {
    Underground found;
    const std::vector<Profile> profiles = ProfilesOf(city);
    for (const Profile& profile : profiles) {
        for (const Stretch& stretch : Between(profile, kCoveredMeters, kOpenAboveMeters)) {
            found.cuts.push_back(profile.Rect(stretch.from, stretch.to, -kTunnelAcross, kTunnelAcross));
        }
        const std::optional<float> deck = profile.At(0.0F);
        if (!deck || !HasStation(city, profile)) {
            continue;
        }
        const float reach = StairsReach(*deck);
        for (const float side : {-1.0F, 1.0F}) {
            const float inner = side * (kStairsMiddle - kStairsHalf);
            const float outer = side * (kStairsMiddle + kStairsHalf);
            found.cuts.push_back(profile.Rect(-reach, -kPlatformHalfLength, std::min(inner, outer), std::max(inner, outer)));
            found.cuts.push_back(profile.Rect(kPlatformHalfLength, reach, std::min(inner, outer), std::max(inner, outer)));
        }
        const GroundRect box = profile.Rect(-kPlatformHalfLength, kPlatformHalfLength, -kBoxAcross, kBoxAcross);
        for (const GroundRect& part : Without(box, found.station)) {
            found.station.push_back(part);
        }
    }
    if (!found.cuts.empty()) {
        for (const sim::CityEdge& street : city.edges) {
            if (!MayBeDug(city, street)) {
                continue;
            }
            const sim::CityNode& a = city.nodes[street.from.value];
            const sim::CityNode& b = city.nodes[street.to.value];
            const bool alongX = a.z == b.z;
            const DugBlock block{.alongX = alongX,
                                 .line = static_cast<float>(alongX ? a.z : a.x),
                                 .from = static_cast<float>(alongX ? std::min(a.x, b.x) : std::min(a.z, b.z)),
                                 .to = static_cast<float>(alongX ? std::max(a.x, b.x) : std::max(a.z, b.z))};
            const GroundRect strip = alongX ? GroundRect{block.from, block.line - kCrossingHalf, block.to, block.line + kCrossingHalf}
                                            : GroundRect{block.line - kCrossingHalf, block.from, block.line + kCrossingHalf, block.to};
            if (std::ranges::any_of(found.cuts, [&](const GroundRect& cut) {
                    return strip.Holds((cut.x0 + cut.x1) * 0.5F, (cut.z0 + cut.z1) * 0.5F);
                })) {
                found.blocks.push_back(block);
            }
        }
    }
    return found;
}

std::vector<GroundRect> Without(const GroundRect& whole, std::span<const GroundRect> holes) {
    std::vector<GroundRect> parts{whole};
    for (const GroundRect& hole : holes) {
        std::vector<GroundRect> left;
        for (const GroundRect& part : parts) {
            const GroundRect cut{std::max(part.x0, hole.x0), std::max(part.z0, hole.z0),
                                 std::min(part.x1, hole.x1), std::min(part.z1, hole.z1)};
            if (cut.x0 >= cut.x1 || cut.z0 >= cut.z1) {
                left.push_back(part);
                continue;
            }
            for (const GroundRect& rest : {GroundRect{part.x0, part.z0, part.x1, cut.z0},
                                           GroundRect{part.x0, cut.z1, part.x1, part.z1},
                                           GroundRect{part.x0, cut.z0, cut.x0, cut.z1},
                                           GroundRect{cut.x1, cut.z0, part.x1, cut.z1}}) {
                if (rest.x0 < rest.x1 && rest.z0 < rest.z1) {
                    left.push_back(rest);
                }
            }
        }
        parts = std::move(left);
    }
    return parts;
}

MetroPieces UndergroundPieces(const sim::City& city) {
    MetroPieces pieces;
    const std::vector<Profile> profiles = ProfilesOf(city);
    for (const Profile& profile : profiles) {
        const auto box = [&](Stretch along, Stretch across, float bottom, float top, vec3 color, bool glows = false) {
            if (top <= bottom || along.to <= along.from) {
                return;
            }
            const GroundRect rect = profile.Rect(along.from, along.to, across.from, across.to);
            pieces.boxes.push_back({.minimum = vec3{rect.x0, bottom, rect.z0} * kS,
                                    .maximum = vec3{rect.x1, top, rect.z1} * kS,
                                    .color = color,
                                    .glows = glows});
        };
        const bool station = HasStation(city, profile);
        const float street = kStreetHeight / kS;
        const auto bothWalls = [&](Stretch along, float across, float bottom, float top, vec3 color, bool glows = false) {
            box(along, {-across - (kWall * 0.5F), -across + (kWall * 0.5F)}, bottom, top, color, glows);
            box(along, {across - (kWall * 0.5F), across + (kWall * 0.5F)}, bottom, top, color, glows);
        };
        // The way of the track, two meters at a time; the station's box apart.
        for (float along = profile.first; along < profile.Last(); along += kPieceMeters) {
            const Stretch piece{along, std::min(along + kPieceMeters, profile.Last())};
            const std::optional<float> a = profile.At(piece.from);
            const std::optional<float> b = profile.At(piece.to);
            if (!a || !b || std::min(*a, *b) >= kClearDeckMeters) {
                continue;
            }
            if (station && piece.from < kPlatformHalfLength && piece.to > -kPlatformHalfLength) {
                continue;
            }
            const float low = std::min(*a, *b);
            const float high = std::max(*a, *b);
            if (low >= kOpenAboveMeters) {
                // Too low to walk under: solid down to the street.
                // Its top lies inside the viaduct, so its steps do not show.
                box(piece, {-kDeckHalf + 0.1F, kDeckHalf - 0.1F}, 0.0F, low - (kDeckThickness * 0.4F), kLining);
                continue;
            }
            box(piece, {-kTunnelAcross, kTunnelAcross}, low - kDeckThickness - 0.6F, low - kDeckThickness, kLining);
            if (low > kCoveredMeters) {
                bothWalls(piece, kTunnelAcross, low - kDeckThickness - 0.6F, street + kParapet, kLining);
                for (const float side : {-kTunnelAcross, kTunnelAcross}) {
                    box(piece, {side - (kStrip * 0.5F), side + (kStrip * 0.5F)}, street + kParapet, street + kParapet + 0.06F, kStationSign, true);
                }
            } else {
                bothWalls(piece, kTunnelAcross, low - kDeckThickness - 0.6F, high + kHeadroom + 0.2F, kLining);
                box(piece, {-kTunnelAcross, kTunnelAcross}, high + kHeadroom, high + kHeadroom + 0.2F, kLining);
                // A lamp on both walls every other piece.
                if (static_cast<std::int64_t>(std::lround((along - profile.first) / kPieceMeters)) % 4 == 0) {
                    bothWalls({along + 0.4F, along + 1.6F}, kTunnelAcross - (kWall * 0.6F), low + 3.0F, low + 3.2F, kLamps, true);
                }
            }
        }
        // Over the mouths of the tunnels, a wall from the ceiling to the parapet.
        for (const Stretch& open : Between(profile, kCoveredMeters, kOpenAboveMeters)) {
            const std::optional<float> before = profile.At(open.from - 1.0F);
            const bool mouthFirst = before && *before <= kCoveredMeters;
            const float mouth = mouthFirst ? open.from : open.to;
            const Stretch lintel{mouth - (kWall * 0.5F), mouth + (kWall * 0.5F)};
            box(lintel, {-kTunnelAcross, kTunnelAcross}, kCoveredMeters + kHeadroom, street + kParapet, kLining);
            box(lintel, {-kTunnelAcross, kTunnelAcross}, street + kParapet, street + kParapet + 0.08F, kStationSign, true);
        }
        const std::optional<float> deck = profile.At(0.0F);
        if (!station || !deck) {
            continue;
        }
        // The station's box. Where the two lines' boxes meet, the upper one has a
        // low wall one can look over, and the lower one goes under its floor.
        const Stretch whole{-kPlatformHalfLength, kPlatformHalfLength};
        const float floor = *deck - kDeckThickness - 0.6F;
        box(whole, {-kBoxAcross, kBoxAcross}, floor, *deck - kDeckThickness, kLining);
        const auto other = std::ranges::find_if(profiles, [&](const Profile& p) { return p.alongX != profile.alongX; });
        const std::optional<float> crossing = other != profiles.end() && HasStation(city, *other) ? other->At(0.0F) : std::nullopt;
        const float ceiling = -0.05F;
        for (const Stretch part : {Stretch{-kPlatformHalfLength, -kBoxAcross}, Stretch{-kBoxAcross, kBoxAcross},
                                   Stretch{kBoxAcross, kPlatformHalfLength}}) {
            float top = ceiling;
            if (crossing && part.from < 0.0F && part.to > 0.0F) {
                top = *crossing > *deck ? *crossing - kDeckThickness - 0.6F : *deck + kPlatformMeters + 1.1F;
            }
            bothWalls(part, kBoxAcross, floor, top, kTiles);
            if (top > *deck + 4.0F) {
                bothWalls({part.from + 0.3F, part.to - 0.3F}, kBoxAcross - (kWall * 0.6F), *deck + 3.6F, *deck + 3.8F, kLamps, true);
                bothWalls({part.from, part.to}, kBoxAcross - (kWall * 0.6F), *deck + 2.7F, *deck + 3.0F, kStationSign);
            }
        }
        // Its ends over the tunnels, and the shafts of its stairs.
        const float reach = StairsReach(*deck);
        for (const float end : {-1.0F, 1.0F}) {
            const float edge = end * kPlatformHalfLength;
            box({edge - (kWall * 0.5F), edge + (kWall * 0.5F)}, {-kTunnelAcross, kTunnelAcross}, *deck + kHeadroom, ceiling, kTiles);
            for (const float side : {-1.0F, 1.0F}) {
                const auto wall = [&](float across, Stretch along) {
                    const float at = side * across;
                    box(along, {at - (kWall * 0.5F), at + (kWall * 0.5F)}, floor, street + kParapet, kTiles);
                    box(along, {at - (kStrip * 0.5F), at + (kStrip * 0.5F)}, street + kParapet, street + kParapet + 0.06F, kStationSign, true);
                };
                const Stretch shaft{std::min(edge, end * reach), std::max(edge, end * reach)};
                wall(kStairsMiddle - kStairsHalf - (kWall * 0.5F), shaft);
                wall(kStairsMiddle + kStairsHalf + (kWall * 0.5F), shaft);
                // Across the head of the shaft over the platform's end.
                const float inner = side * (kStairsMiddle - kStairsHalf);
                const float outer = side * (kStairsMiddle + kStairsHalf);
                box({edge - (kWall * 0.5F), edge + (kWall * 0.5F)}, {std::min(inner, outer), std::max(inner, outer)},
                    std::max(*deck + kHeadroom, -1.0F), street + kParapet, kTiles);
            }
        }
    }
    return pieces;
}

MetroPieces BelowPlatformPieces(const PlatformFrame& frame) {
    MetroPieces pieces;
    const float inner = kPlatformInner - kTrackOffset;
    const float outer = kBoxAcross - kTrackOffset;
    const vec3 ground{frame.middle.x, 0.0F, frame.middle.z};
    const float top = frame.middle.y;
    const auto box = [&](Stretch along, Stretch across, float bottom, float height, vec3 color, bool glows = false) {
        const vec3 a = ground + (frame.along * (along.from * kS)) + (frame.out * (across.from * kS));
        const vec3 b = ground + (frame.along * (along.to * kS)) + (frame.out * (across.to * kS));
        pieces.boxes.push_back({.minimum = {std::min(a.x, b.x), bottom, std::min(a.z, b.z)},
                                .maximum = {std::max(a.x, b.x), height, std::max(a.z, b.z)},
                                .color = color,
                                .glows = glows});
    };
    const Stretch whole{-kPlatformHalfLength, kPlatformHalfLength};
    box(whole, {inner, outer}, top - ((kPlatformMeters + kDeckThickness) * kS), top, kTiles);
    box(whole, {inner, inner + 0.25F}, top, top + (0.03F * kS), kStationSign, true);
    for (const InfraItem& item : PlatformFurniture(vec3{ground.x, top, ground.z} + (frame.out * (inner * kS)), frame.out, kS)) {
        if (item.piece == InfraPiece::Bench) {
            pieces.infra.push_back(item);
        }
    }
    for (const float end : {-1.0F, 1.0F}) {
        const Stairs stairs = StairsBeside(frame, end);
        // From the platform (`top`, though here it is below) up to the street.
        const vec3 rise = stairs.bottom - stairs.top;
        const int steps = std::max(1, static_cast<int>(std::ceil(rise.y / (0.22F * kS))));
        const vec3 width = frame.out * ((kStairsHalf - 0.05F) * kS);
        for (int step = 0; step < steps; ++step) {
            const vec3 from = stairs.top + (rise * (static_cast<float>(step) / static_cast<float>(steps))) - width;
            const vec3 to = stairs.top + (rise * (static_cast<float>(step + 1) / static_cast<float>(steps))) + width;
            pieces.boxes.push_back({.minimum = {std::min(from.x, to.x), to.y - (0.6F * kS), std::min(from.z, to.z)},
                                    .maximum = {std::max(from.x, to.x), to.y, std::max(from.z, to.z)},
                                    .color = kTrackSteel});
        }
        for (const float side : {-0.8F, 0.8F}) {
            const vec3 rail = (frame.out * (side * kS)) + vec3{0.0F, 0.9F * kS, 0.0F};
            pieces.beams.push_back({.from = stairs.top + rail, .to = stairs.bottom + rail, .width = 0.05F * kS,
                                    .height = 0.05F * kS, .color = kRail});
        }
        const vec3 sign = stairs.bottom + (frame.along * (end * 1.1F * kS)) - (frame.out * (1.2F * kS));
        pieces.infra.push_back(SignPostAt(sign, kS));
        pieces.boxes.push_back({.minimum = sign + vec3{-0.28F * kS, kSignPostMeters * kS, -0.28F * kS},
                                .maximum = sign + vec3{0.28F * kS, (kSignPostMeters + 0.6F) * kS, 0.28F * kS},
                                .color = kStationSign,
                                .glows = true});
    }
    return pieces;
}

bool SeenBelow(const Underground& underground, vec3 point, bool open, float near) {
    if (open || point.y >= -0.3F * kS) {
        return true;
    }
    const vec3 meters = point / kS;
    return std::ranges::any_of(underground.cuts, [&](const GroundRect& cut) {
        return GroundRect{cut.x0 - near, cut.z0 - near, cut.x1 + near, cut.z1 + near}.Holds(meters.x, meters.z);
    });
}

void KeepToPavements(const Underground& underground, std::vector<WalkPoint>& walk) {
    if (underground.blocks.empty() || walk.size() < 2) {
        return;
    }
    // Most walks go nowhere near.
    vec3 low = walk.front().position;
    vec3 high = low;
    for (const WalkPoint& point : walk) {
        low = glm::min(low, point.position);
        high = glm::max(high, point.position);
    }
    if (std::ranges::none_of(underground.blocks, [&](const DugBlock& block) {
            const Stretch x = block.alongX ? Stretch{block.from, block.to} : Stretch{block.line - kCrossingHalf, block.line + kCrossingHalf};
            const Stretch z = block.alongX ? Stretch{block.line - kCrossingHalf, block.line + kCrossingHalf} : Stretch{block.from, block.to};
            return low.x <= x.to * kS && high.x >= x.from * kS && low.z <= z.to * kS && high.z >= z.from * kS;
        })) {
        return;
    }
    // Where a point stands: along and across a block, when it is in its street
    // between the crossings.
    struct Place {
        const DugBlock* block{};
        float along{};
        float across{};
    };
    const auto onStreet = [](const WalkPoint& point) {
        return !point.building.IsValid() && std::abs(point.position.y) < 0.5F * kS;
    };
    const auto placeOf = [&](const WalkPoint& point) {
        const vec3 meters = point.position / kS;
        for (const DugBlock& block : underground.blocks) {
            const float along = block.alongX ? meters.x : meters.z;
            const float across = (block.alongX ? meters.z : meters.x) - block.line;
            // A front may stand back from the street, its door up to kFrontsReach
            // from the middle: it is on this street, not round the corner, when it
            // is nearer to it than to the crossing.
            const float corner = std::min(along - block.from, block.to - along);
            const bool front = std::abs(across) <= kFrontsReach && corner >= std::abs(across);
            if (corner > kCrossingHalf && (std::abs(across) <= kCrossingHalf + 0.5F || front)) {
                return Place{&block, along, across};
            }
        }
        return Place{};
    };
    const auto atEnd = [](const DugBlock& block, const WalkPoint& point) -> std::optional<float> {
        const vec3 meters = point.position / kS;
        const float along = block.alongX ? meters.x : meters.z;
        const float across = (block.alongX ? meters.z : meters.x) - block.line;
        if (std::abs(across) > kCrossingHalf + 0.5F) {
            return std::nullopt;
        }
        for (const float end : {block.from, block.to}) {
            if (std::abs(along - end) <= kCrossingHalf) {
                return end;
            }
        }
        return std::nullopt;
    };
    const auto lane = [](const DugBlock& block, float along, float side) {
        const float inside = std::clamp(along, block.from + kCrossingHalf + 1.0F, block.to - kCrossingHalf - 1.0F);
        const float across = block.line + (side * kPastRampMeters);
        return WalkPoint{.position = vec3{block.alongX ? inside : across, kStreetHeight / kS, block.alongX ? across : inside} * kS,
                         .spread = 1.0F,
                         .building = {},
                         .floor = 0};
    };
    // From where a point stands onto the pavement beside it. The head of stairs
    // is in the street: first two meters clear of their opening.
    const auto offStreet = [&](const Place& place) {
        std::vector<WalkPoint> way;
        const DugBlock& block = *place.block;
        const float side = place.across < 0.0F ? -1.0F : 1.0F;
        float along = place.along;
        if (std::abs(place.across) < kBoxAcross) {
            along += along - block.from < block.to - along ? 2.0F : -2.0F;
            const float across = block.line + place.across;
            way.push_back({.position = vec3{block.alongX ? along : across, kStreetHeight / kS, block.alongX ? across : along} * kS,
                           .spread = 0.0F,
                           .building = {},
                           .floor = 0});
        }
        way.push_back(lane(block, along, side));
        return way;
    };
    const auto leave = [&](std::vector<WalkPoint>& into, const Place& place) {
        const std::vector<WalkPoint> way = offStreet(place);
        into.insert(into.end(), way.begin(), way.end());
    };
    const auto enter = [&](std::vector<WalkPoint>& into, const Place& place) {
        const std::vector<WalkPoint> way = offStreet(place);
        into.insert(into.end(), way.rbegin(), way.rend());
    };
    const auto sideOf = [](float across) { return across < 0.0F ? -1.0F : 1.0F; };
    // The end of a block that makes the way from one point past it to another shorter.
    const auto endToward = [](const DugBlock& block, float along, const WalkPoint& other) {
        const vec3 meters = other.position / kS;
        const auto way = [&](float end) {
            const vec3 at = block.alongX ? vec3{end, 0.0F, block.line} : vec3{block.line, 0.0F, end};
            return std::abs(along - end) + glm::distance(at, vec3{meters.x, 0.0F, meters.z});
        };
        return way(block.from) <= way(block.to) ? block.from : block.to;
    };
    std::vector<WalkPoint> kept;
    kept.reserve(walk.size() + 4);
    kept.push_back(walk.front());
    for (std::size_t index = 1; index < walk.size(); ++index) {
        const WalkPoint& a = walk[index - 1];
        const WalkPoint& b = walk[index];
        if (onStreet(a) && onStreet(b)) {
            const Place from = placeOf(a);
            const Place to = placeOf(b);
            if (from.block != nullptr && from.block == to.block) {
                const DugBlock& block = *from.block;
                const float side = sideOf(from.across);
                leave(kept, from);
                if (side != sideOf(to.across)) {
                    // Over the street at the crossing that is less of a detour.
                    const float end = from.along + to.along - (2.0F * block.from) <= (2.0F * block.to) - from.along - to.along
                                          ? block.from
                                          : block.to;
                    kept.push_back(lane(block, end, side));
                    kept.push_back(lane(block, end, -side));
                }
                enter(kept, to);
            } else if (from.block != nullptr || to.block != nullptr) {
                if (from.block != nullptr) {
                    const float side = sideOf(from.across);
                    leave(kept, from);
                    kept.push_back(lane(*from.block, endToward(*from.block, from.along, b), side));
                }
                if (to.block != nullptr) {
                    const float side = sideOf(to.across);
                    kept.push_back(lane(*to.block, endToward(*to.block, to.along, a), side));
                    enter(kept, to);
                }
            } else {
                // Right through a block, from crossing to crossing.
                for (const DugBlock& block : underground.blocks) {
                    const std::optional<float> first = atEnd(block, a);
                    const std::optional<float> last = atEnd(block, b);
                    if (first && last && *first != *last) {
                        // On the right hand of the way walked.
                        const float side = (*last > *first) == block.alongX ? 1.0F : -1.0F;
                        kept.push_back(lane(block, *first, side));
                        kept.push_back(lane(block, *last, side));
                    }
                }
            }
        }
        kept.push_back(b);
    }
    walk = std::move(kept);
}

}  // namespace mechapunk
