// REQ-261
// The depots' and stations' pieces, moved out of the city view.

#include "MetroDraws.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include "CityMetroInternal.hpp"
#include "RouteWalks.hpp"
#include "mechapunk/sim/Guideway.hpp"

namespace mechapunk {
namespace {

using glm::vec3;
using namespace cityview_detail;

// Beyond the edge: the gap to the shed.
constexpr float kEdgeGap = 4.0F;

// On a roof: the curve off the up track and the shed over the sidings.
constexpr float kCurveRadius = 8.5F;
constexpr float kShedFrom = 18.0F;
// Short of the building across the block, which starts 47.4 m out beside a
// column line (51.4 m beside a row line).
constexpr float kShedTo = 47.0F;
constexpr float kShedHeight = 5.5F;

// The glass lies just over the canopy frame's own shape
// (assets/forma/metro_canopy.forma), in meters from the platform's track edge
// on its floor: the fascia at 0.17, the gutter at 3.31, the purlins' tops at
// 3.53, the frame's ends at +-12.15.
// REQ-210
constexpr float kRoofFrom = 0.17F;
constexpr float kRoofTo = 3.31F;
constexpr float kRoofBottom = 3.55F;
constexpr float kRoofThickness = 0.05F;
constexpr float kRoofHalfLength = 12.15F;
// A pale blue-grey glass, brighter and denser than the trains' window tint, so
// that the roof reads as glass from above at night too.
constexpr vec3 kRoofGlass{0.58F, 0.68F, 0.75F};
// REQ-211
constexpr float kRoofOpacity = 0.5F;
// The curb round the glass, in the canopy's own colour.
constexpr float kFrameWidth = 0.12F;
constexpr float kFrameBottom = 3.5F;
constexpr float kFrameTop = 3.64F;

void Box(MetroPieces& pieces, vec3 minimum, vec3 maximum, vec3 color, bool glows = false) {
    pieces.boxes.push_back({.minimum = minimum, .maximum = maximum, .color = color, .glows = glows});
}

void Beam(MetroPieces& pieces, vec3 from, vec3 to, float width, float height, vec3 color) {
    pieces.beams.push_back({.from = from, .to = to, .width = width, .height = height, .color = color});
}

// Track pieces in a line's frame: meters along it, across it to its side.
void Slab(MetroPieces& pieces, const LineFrame& frame, float from, float to, float acrossFrom, float acrossTo,
          float bottom, float top, vec3 color, bool glows = false) {
    const vec3 a = LinePoint(frame, from, acrossFrom);
    const vec3 b = LinePoint(frame, to, acrossTo);
    Box(pieces, vec3{std::min(a.x, b.x), bottom, std::min(a.z, b.z)},
        vec3{std::max(a.x, b.x), top, std::max(a.z, b.z)}, color, glows);
}

void Rails(MetroPieces& pieces, const LineFrame& frame, float from, float to, float across) {
    LayRails(pieces, LinePoint(frame, from, across), LinePoint(frame, to, across));
}

void SwitchRails(MetroPieces& pieces, const LineFrame& frame, float fromMeters, float fromAcross, float toMeters,
                 float toAcross) {
    LayRails(pieces, LinePoint(frame, fromMeters, fromAcross), LinePoint(frame, toMeters, toAcross));
}

// A deck between two points at its height, a little longer than the piece so
// that the pieces of a curve leave no gaps, with rails when asked.
void Track(MetroPieces& pieces, vec3 from, vec3 to, bool rails = true) {
    const vec3 overlap = glm::normalize(to - from) * (0.4F * kS);
    pieces.infra.push_back(ViaductBetween(from - overlap, to + overlap, 2.0F * kDeckHalf * 0.9F, kS));
    if (rails) {
        LayRails(pieces, from, to);
    }
}

// A buffer stop: its plates at `meters`, its frame beyond, `facing` the way
// out, on a metre more of deck.
void Bumper(MetroPieces& pieces, const LineFrame& frame, float meters, float across, float facing) {
    const float height = frame.origin.y;
    Slab(pieces, frame, meters, meters + facing, across - kTrackOffset, across + kTrackOffset,
         height - (kDeckThickness * kS), height, kConcrete);
    const vec3 at = LinePoint(frame, meters + (facing * 0.55F), across);
    for (const InfraItem& item : BufferStopAt(at, LinePoint(frame, meters - facing, across) - at, kS)) {
        pieces.infra.push_back(item);
    }
}

void Column(MetroPieces& pieces, const LineFrame& frame, float meters, float across) {
    for (const InfraItem& item : PierUnder(LinePoint(frame, meters, across), frame.along, kDeckThickness, kS)) {
        pieces.infra.push_back(item);
    }
}

float SidingAcross(std::uint32_t trains, std::uint32_t train) {
    return (static_cast<float>(train) - (static_cast<float>(trains - 1) * 0.5F)) * kSidingSpacing;
}

}  // namespace

vec3 LinePoint(const LineFrame& frame, float meters, float across) {
    return frame.origin + (frame.along * (meters * kS)) + (frame.across * (across * kS));
}

// Beyond the city's edge, and beyond the down track's tail and its crossover
// too, so the shed never stands across a track.
float EdgeDepotStart(float edge) {
    return std::min(edge, -TrackEndMeters() - kEdgeThroat) - kEdgeGap;
}

float DepotJunction(const DepotPlace& depot) {
    return depot.lead - (depot.alongSign * kCurveRadius);
}

vec3 DepotCurvePoint(const LineFrame& frame, const DepotPlace& depot, float t, float outward) {
    // A quarter circle from the up track, heading along the line toward the
    // lead track, to the lead track, heading straight out across it.
    const float angle = t * std::numbers::pi_v<float> * 0.5F;
    const float radius = kCurveRadius + outward;
    const float centerAlong = depot.lead - (depot.alongSign * kCurveRadius);
    const float centerAcross = -kTrackOffset + (depot.acrossSign * kCurveRadius);
    return LinePoint(frame, centerAlong + (depot.alongSign * radius * std::sin(angle)),
                     centerAcross - (depot.acrossSign * radius * std::cos(angle)));
}

void LayRails(MetroPieces& pieces, vec3 from, vec3 to) {
    const vec3 aside = glm::normalize(glm::cross(to - from, vec3{0.0F, 1.0F, 0.0F}));
    for (const float rail : {-kRailGauge, kRailGauge}) {
        const vec3 offset = aside * (rail * kS);
        pieces.infra.push_back(RailBetween(from + offset, to + offset, kS));
    }
}

MetroPieces EdgeDepotPieces(const LineFrame& frame, std::uint32_t trains) {
    MetroPieces pieces;
    const float deck = kDeckThickness * kS;
    const float height = frame.origin.y;
    const float tail = TrackEndMeters();
    // Beyond the edge: the up track runs on past its tail to the throat,
    // and a shed stands over a siding for each train.
    const float depotStart = EdgeDepotStart(frame.edge);
    const float depotEnd = depotStart - kEdgeLength;
    const float sidingHalf =
        (static_cast<float>(trains - 1) * 0.5F * kSidingSpacing) + 2.5F;
    Slab(pieces, frame, depotStart, -tail, -kDeckHalf, kDeckHalf, height - deck, height,
                 kTrackSteel);
    Slab(pieces, frame, depotStart, depotStart + kEdgeThroat, -sidingHalf, sidingHalf,
                 height - deck, height, kTrackSteel);
    Rails(pieces, frame, depotStart + kEdgeThroat, -tail, -kTrackOffset);
    Slab(pieces, frame, depotEnd, depotStart, -sidingHalf, sidingHalf, height - deck, height,
                 kTrackSteel);
    for (std::uint32_t train = 0; train < trains; ++train) {
        const float across = SidingAcross(trains, train);
        SwitchRails(pieces, frame, depotStart + kEdgeThroat, -kTrackOffset, depotStart, across);
        Rails(pieces, frame, depotEnd + 0.5F, depotStart, across);
        Bumper(pieces, frame, depotEnd + 0.5F, across, -1.0F);
    }
    const float roof = height + (kShedHeight * kS);
    Slab(pieces, frame, depotEnd, depotStart, -sidingHalf, sidingHalf, roof,
                 roof + (0.3F * kS), kCanopy);
    for (const float side : {-1.0F, 1.0F}) {
        Slab(pieces, frame, depotEnd, depotStart, side * (sidingHalf - 0.3F),
                     side * sidingHalf, height, roof, kConcrete);
    }
    Slab(pieces, frame, depotEnd, depotEnd + 0.3F, -sidingHalf, sidingHalf, height, roof,
                 kConcrete);
    Slab(pieces, frame, depotStart - 0.2F, depotStart, -sidingHalf, sidingHalf,
                 roof - (0.4F * kS), roof, kStationSign, true);
    for (const float meters : {depotEnd + 1.0F, depotStart - 1.0F, depotStart + kEdgeThroat}) {
        for (const float side : {-1.0F, 1.0F}) {
            Column(pieces, frame, meters, side * (sidingHalf - 1.0F));
        }
    }
    return pieces;
}

MetroPieces RoofDepotPieces(const LineFrame& frame, const DepotPlace& depot, float lengthMeters, bool laid,
                             bool lineEnds) {
    MetroPieces pieces;
    const float deck = kDeckThickness * kS;
    const float height = frame.origin.y;
    const float tail = TrackEndMeters();
    // On the roof. The up track ends at its tail like the down track, or runs
    // on beyond either tail to the curve.
    const float out = depot.acrossSign;
    const float junction = DepotJunction(depot);
    const float length = lengthMeters;
    const auto extend = [&](float from, float to, float end, float facing) {
        Slab(pieces, frame, from, to, -kDeckHalf, kDeckHalf, height - deck, height, kTrackSteel);
        Rails(pieces, frame, from, to, -kTrackOffset);
        Bumper(pieces, frame, end, -kTrackOffset, facing);
        for (float meters = from + 2.0F; meters < to; meters += 20.0F) {
            Column(pieces, frame, meters, 0.0F);
        }
    };
    if (laid || !lineEnds) {
    } else if (junction < -tail) {
        extend(junction - 4.0F, -tail, junction - 4.0F, -1.0F);
    } else {
        Bumper(pieces, frame, -tail, -kTrackOffset, -1.0F);
    }
    if (!laid && lineEnds && junction > length + tail) {
        extend(length + tail, junction + 4.0F, junction + 4.0F, 1.0F);
    }
    // The curve off the up track, in short straight pieces: the deck along
    // the track's circle, each rail along its own, so the pieces of the outer
    // rail meet as those of the inner one do. Then the lead track on to the
    // throat.
    for (int step = 0; step < kCurveSteps && !laid; ++step) {
        const float from = static_cast<float>(step) / static_cast<float>(kCurveSteps);
        const float to = static_cast<float>(step + 1) / static_cast<float>(kCurveSteps);
        Track(pieces, DepotCurvePoint(frame, depot, from), DepotCurvePoint(frame, depot, to),
                        false);
        for (const float rail : {-kRailGauge, kRailGauge}) {
            const vec3 a = DepotCurvePoint(frame, depot, from, rail);
            const vec3 b = DepotCurvePoint(frame, depot, to, rail);
            // A hair longer, to close the joint's wedge on the outside.
            const vec3 overlap = glm::normalize(b - a) * (0.05F * kS);
            pieces.infra.push_back(RailBetween(a - overlap, b + overlap, kS));
        }
    }
    if (!laid) {
        Track(pieces, DepotCurvePoint(frame, depot, 1.0F),
                        LinePoint(frame, depot.lead, out * kThroatFrom));
    }
    // The throat and the sidings on one deck from end to end of the building,
    // a switch out to each siding, and a buffer at its end.
    const auto [lowest, highest] = std::ranges::minmax(depot.sidings);
    const float low = lowest - kSidingInset;
    const float high = highest + kSidingInset;
    Slab(pieces, frame, low, high, out * kThroatFrom, out * kShedTo, height - deck, height,
                 kTrackSteel);
    for (const float siding : depot.sidings) {
        if (laid) {
            continue;
        }
        SwitchRails(pieces, frame, depot.lead, out * kThroatFrom, siding, out * kSidingsFrom);
        LayRails(pieces, LinePoint(frame, siding, out * kSidingsFrom),
                        LinePoint(frame, siding, out * kSidingsTo));
        const vec3 stop = LinePoint(frame, siding, out * (kSidingsTo + 0.55F));
        for (const InfraItem& item : BufferStopAt(stop, LinePoint(frame, siding, out * kSidingsFrom) - stop, kS)) {
            pieces.infra.push_back(item);
        }
    }
    // The shed: side and back walls, a roof, and a glowing strip over its mouth.
    const float roof = height + (kShedHeight * kS);
    Slab(pieces, frame, low, high, out * kShedFrom, out * kShedTo, roof, roof + (0.3F * kS),
                 kCanopy);
    Slab(pieces, frame, low, low + 0.3F, out * kShedFrom, out * kShedTo, height, roof, kConcrete);
    Slab(pieces, frame, high - 0.3F, high, out * kShedFrom, out * kShedTo, height, roof, kConcrete);
    Slab(pieces, frame, low, high, out * (kShedTo - 0.3F), out * kShedTo, height, roof, kConcrete);
    Slab(pieces, frame, low, high, out * kShedFrom, out * (kShedFrom + 0.2F), roof - (0.4F * kS),
                 roof, kStationSign, true);
    // Columns from the ground: through the building under the throat, and
    // in the yard behind it under the shed.
    for (const float meters : {low + 1.0F, high - 1.0F}) {
        for (const float across : {kThroatFrom + 1.0F, (kSidingsFrom + kSidingsTo) * 0.5F,
                                   kShedTo - 1.0F}) {
            Column(pieces, frame, meters, out * across);
        }
    }
    return pieces;
}

Stairs StairsBeside(const PlatformFrame& frame, float end) {
    // The top beside the platform's edge, the bottom on the pavement past its
    // end, a step of 1.5 m for each meter they climb, kStairsAcross out from
    // the track. From a platform below ground they lead up (REQ-315).
    const float height = frame.middle.y;
    const vec3 base = vec3{frame.middle.x, 0.0F, frame.middle.z} + (frame.out * (kStairsAcross - (kTrackOffset * kS)));
    const vec3 top = base + (frame.along * (end * kPlatformHalfLength * kS)) + vec3{0.0F, height, 0.0F};
    const vec3 bottom = base + (frame.along * (end * ((kPlatformHalfLength * kS) + (1.5F * std::abs(height))))) +
                        vec3{0.0F, kStreetHeight, 0.0F};
    // Steps a robot can climb. REQ-352
    constexpr float kRise = 0.2F * kS;
    return {.top = top, .bottom = bottom, .steps = std::max(1, static_cast<int>(std::ceil(std::abs(top.y - bottom.y) / kRise)))};
}

MetroPieces StationPieces(const PlatformFrame& frame) {
    MetroPieces pieces;
    const float deck = kDeckThickness * kS;
    // Across from the track's middle to the platform's two edges.
    const float inner = kPlatformInner - kTrackOffset;
    const float outer = kPlatformOuter - kTrackOffset;
    const vec3 ground{frame.middle.x, 0.0F, frame.middle.z};
    const vec3 along = frame.along;
    const vec3 across = frame.out;
    const float top = frame.middle.y;
    // A box between two points along and two across; platforms stand on
    // straight track along a street, so the box stays upright to the axes.
    const auto box = [&](float alongFrom, float alongTo, float acrossFrom, float acrossTo,
                         float bottom, float height, vec3 color, bool glows = false) {
        const vec3 a = ground + (along * (alongFrom * kS)) + (across * (acrossFrom * kS));
        const vec3 b = ground + (along * (alongTo * kS)) + (across * (acrossTo * kS));
        Box(pieces, vec3{std::min(a.x, b.x), bottom, std::min(a.z, b.z)},
                     vec3{std::max(a.x, b.x), height, std::max(a.z, b.z)}, color, glows);
    };
    const float middle = (inner + outer) * 0.5F;
    // The platform, its glowing edge, and a canopy on posts. Its floor is
    // kPlatformMeters over the track's deck, level with the cars'.
    box(-kPlatformHalfLength, kPlatformHalfLength, inner, outer, top - (kPlatformMeters * kS) - deck,
        top, kConcrete);
    box(-kPlatformHalfLength, kPlatformHalfLength, inner, inner + 0.25F, top, top + (0.03F * kS),
        kStationSign, true);
    // The canopy is an open steel frame with a glass panel lying over it
    // (SubmitStationRoofs, CityStationRoofs.cpp), so the riders waiting
    // under it still show from above; lamps under it and benches by its
    // posts.
    const vec3 edge = vec3{ground.x, top, ground.z} + (across * (inner * kS));
    for (const InfraItem& item : PlatformFurniture(edge, across, kS)) {
        pieces.infra.push_back(item);
    }
    for (const float column : {-11.0F, 11.0F}) {
        const vec3 under = ground + (along * (column * kS)) + (across * (middle * kS));
        for (const InfraItem& item : PierUnder(vec3{under.x, top - (kPlatformMeters * kS), under.z}, along,
                                               kDeckThickness, kS)) {
            pieces.infra.push_back(item);
        }
    }
    // Stairs down to the pavement at each end, and the M sign at their foot.
    for (const float end : {-1.0F, 1.0F}) {
        const Stairs stairs = StairsBeside(frame, end);
        const vec3 run = vec3{stairs.top.x - stairs.bottom.x, 0.0F, stairs.top.z - stairs.bottom.z};
        const vec3 width = across * (0.8F * kS);
        // A stringer and a handrail on posts at each side.
        for (const float side : {-0.85F, 0.85F}) {
            const vec3 aside = across * (side * kS);
            Beam(pieces, stairs.bottom + aside - vec3{0.0F, 0.3F * kS, 0.0F}, stairs.top + aside,
                          0.08F * kS, 0.3F * kS, kTrackSteel);
            const vec3 rail{0.0F, 0.9F * kS, 0.0F};
            Beam(pieces, stairs.bottom + aside + rail, stairs.top + aside + rail, 0.05F * kS, 0.05F * kS,
                          kRail);
            for (int post = 0; post <= 4; ++post) {
                const vec3 foot = glm::mix(stairs.bottom, stairs.top, static_cast<float>(post) / 4.0F) + aside;
                Box(pieces, foot - vec3{0.025F * kS, 0.0F, 0.025F * kS},
                             foot + vec3{0.025F * kS, 0.9F * kS, 0.025F * kS}, kRail);
            }
        }
        for (int step = 0; step < stairs.steps; ++step) {
            const float t = static_cast<float>(step + 1) / static_cast<float>(stairs.steps);
            const vec3 at = glm::mix(stairs.bottom, stairs.top, t);
            const vec3 a = at - width;
            const vec3 b = at + (run / static_cast<float>(stairs.steps)) + width;
            Box(pieces, vec3{std::min(a.x, b.x), stairs.bottom.y, std::min(a.z, b.z)},
                         vec3{std::max(a.x, b.x), at.y, std::max(a.z, b.z)}, kTrackSteel);
        }
        const vec3 sign = stairs.bottom + (along * (end * 1.1F * kS));
        pieces.infra.push_back(SignPostAt(sign, kS));
        Box(pieces, sign + vec3{-0.28F * kS, kSignPostMeters * kS, -0.28F * kS},
                     sign + vec3{0.28F * kS, (kSignPostMeters + 0.6F) * kS, 0.28F * kS}, kStationSign, true);
    }
    return pieces;
}

// REQ-212
MetroPieces StationRoofPieces(const PlatformFrame& frame) {
    MetroPieces pieces;
    const vec3 ground{frame.middle.x, 0.0F, frame.middle.z};
    // The platform's track edge, where the canopy stands.
    const vec3 edge = vec3{ground.x, frame.middle.y, ground.z} + (frame.out * ((kPlatformInner - kTrackOffset) * kS));
    // The platform stands on straight track along a street, so the box stays
    // upright to the axes.
    const vec3 a = edge + (frame.out * (kRoofFrom * kS)) - (frame.along * (kRoofHalfLength * kS));
    const vec3 b = edge + (frame.out * (kRoofTo * kS)) + (frame.along * (kRoofHalfLength * kS));
    const vec3 minimum{std::min(a.x, b.x), frame.middle.y + (kRoofBottom * kS), std::min(a.z, b.z)};
    const vec3 maximum{std::max(a.x, b.x), frame.middle.y + ((kRoofBottom + kRoofThickness) * kS),
                       std::max(a.z, b.z)};
    pieces.boxes.push_back({.minimum = minimum, .maximum = maximum, .color = kRoofGlass, .finish = Finish::Gloss,
                            .opacity = kRoofOpacity});
    // A curb along the glass's four edges, a little over it on both sides, so
    // the panel reads as a roof from every angle.
    const float fw = kFrameWidth * kS;
    const float y0 = frame.middle.y + (kFrameBottom * kS);
    const float y1 = frame.middle.y + (kFrameTop * kS);
    const auto curb = [&](float x0, float x1, float z0, float z1) {
        Box(pieces, {x0, y0, z0}, {x1, y1, z1}, kCanopy);
    };
    const float x0 = minimum.x - fw;
    const float x1 = maximum.x + fw;
    const float z0 = minimum.z - fw;
    const float z1 = maximum.z + fw;
    curb(x0, x1, z0, minimum.z);
    curb(x0, x1, maximum.z, z1);
    curb(x0, minimum.x, minimum.z, maximum.z);
    curb(maximum.x, x1, minimum.z, maximum.z);
    return pieces;
}

namespace {

// Each car's middle from the train's, the one ahead last (kCarOffsets); one
// car stands alone at the middle.
std::vector<float> CarMiddles(int cars) {
    if (cars < 2) {
        return {0.0F};
    }
    return {kCarOffsets.begin(), kCarOffsets.end()};
}

vec3 CarAt(float middle) {
    return {middle * kS, kCarFloorMeters * kS, 0.0F};
}

LineFrame SampleFrame(float deckMeters) {
    return {.origin = {0.0F, deckMeters * kS, 0.0F}, .along = {1.0F, 0.0F, 0.0F}, .across = {0.0F, 0.0F, 1.0F}};
}

}  // namespace

MetroPieces PlatformSample() {
    const PlatformFrame frame{.middle = {0.0F, (kRowDeck + kPlatformMeters) * kS, 0.0F},
                              .along = {1.0F, 0.0F, 0.0F},
                              .out = {0.0F, 0.0F, 1.0F}};
    MetroPieces pieces = StationPieces(frame);
    const MetroPieces roof = StationRoofPieces(frame);
    pieces.boxes.insert(pieces.boxes.end(), roof.boxes.begin(), roof.boxes.end());
    return pieces;
}

MetroPieces ViaductSample() {
    MetroPieces pieces;
    const LineFrame frame = SampleFrame(kRowDeck);
    for (const float across : {-kTrackOffset, kTrackOffset}) {
        Track(pieces, LinePoint(frame, -10.0F, across), LinePoint(frame, 10.0F, across));
    }
    for (const float meters : {-9.0F, 9.0F}) {
        Column(pieces, frame, meters, 0.0F);
    }
    return pieces;
}

MetroPieces BufferStopSample() {
    MetroPieces pieces;
    const LineFrame frame = SampleFrame(kDeckThickness);
    Slab(pieces, frame, -4.0F, 0.0F, -kTrackOffset, kTrackOffset, 0.0F, frame.origin.y, kTrackSteel);
    Rails(pieces, frame, -4.0F, 0.0F, 0.0F);
    Bumper(pieces, frame, 0.0F, 0.0F, 1.0F);
    return pieces;
}

MetroPieces DepotSample(bool roof, std::uint32_t sidings) {
    const LineFrame frame = SampleFrame(kRowDeck);
    if (!roof) {
        return EdgeDepotPieces(frame, sidings);
    }
    DepotPlace depot;
    for (std::uint32_t train = 0; train < sidings; ++train) {
        depot.sidings.push_back(-kSidingSpacing * static_cast<float>(train));
    }
    // The line itself is not there, so neither are its ends.
    return RoofDepotPieces(frame, depot, 0.0F, false, false);
}

std::vector<ObjectDraw> TrainObjectDraws(const TrainChoice& choice) {
    std::vector<ObjectDraw> draws;
    const float slide = choice.doors * kDoorSlideMeters;
    const std::vector<float> middles = CarMiddles(choice.cars);
    for (std::size_t index = 0; index < middles.size(); ++index) {
        const bool ahead = index + 1 == middles.size();
        for (const TrainDraw& made :
             CarDraws(CarAt(middles[index]), {1.0F, 0.0F, 0.0F}, !ahead, choice.side == 1 ? slide : 0.0F,
                      choice.side == 0 ? slide : 0.0F, LampsOfCar(choice.lamps, ahead), route_detail::kDrawnSeats,
                      route_detail::kDrawnStanding, kS, choice.rolled)) {
            const TrainPieceLook look = TrainPieceLookOf(made.piece);
            Transform placed = made.transform;
            placed.position /= kS;
            placed.scale /= kS;
            draws.push_back({.mesh = std::string("models/metro/") + TrainPieceName(made.piece),
                             .transform = placed,
                             .color = look.color,
                             .glow = look.glow,
                             .finish = look.finish,
                             .pattern = look.pattern,
                             .glass = look.glass,
                             .opacity = look.glass ? kTrainGlassOpacity : 1.0F});
        }
    }
    return draws;
}

TrainLamps TrainLampsOf(const TrainChoice& choice) {
    TrainLamps lamps;
    if (choice.lamps == CarLamps::None) {
        return lamps;
    }
    const std::vector<float> middles = CarMiddles(choice.cars);
    for (std::size_t index = 0; index < middles.size(); ++index) {
        const bool ahead = index + 1 == middles.size();
        CarLights lights = CarLightsOf(CarAt(middles[index]), {1.0F, 0.0F, 0.0F}, !ahead, kS);
        lights.headlamp /= kS;
        lights.beamTarget /= kS;
        lights.saloon /= kS;
        lamps.saloons.push_back(lights.saloon);
        if (LampsOfCar(choice.lamps, ahead) == CarLamps::Head) {
            lamps.beams.push_back(lights);
        }
    }
    return lamps;
}

std::vector<ObjectDraw> MetroObjectDraws(const MetroPieces& pieces) {
    std::vector<ObjectDraw> draws;
    const auto box = [&](const vec3& position, const vec3& rotation, const vec3& size, vec3 color) -> ObjectDraw& {
        return draws.emplace_back(ObjectDraw{.mesh = {},
                                             .transform = {.position = position / kS,
                                                           .rotationDegrees = rotation,
                                                           .scale = size / kS},
                                             .color = color});
    };
    for (const MetroBox& made : pieces.boxes) {
        ObjectDraw& draw = box({(made.minimum.x + made.maximum.x) * 0.5F, made.minimum.y,
                                (made.minimum.z + made.maximum.z) * 0.5F},
                               vec3(0.0F), made.maximum - made.minimum, made.color);
        draw.glow = made.glows ? made.color * kGlow : vec3(0.0F);
        draw.finish = made.finish;
        draw.glass = made.opacity < 1.0F;
        draw.opacity = made.opacity;
    }
    for (const MetroBeam& beam : pieces.beams) {
        const vec3 span = beam.to - beam.from;
        const float length = glm::length(span);
        const float pitch = length > 0.0F ? -glm::degrees(std::asin(span.y / length)) : 0.0F;
        box((beam.from + beam.to) * 0.5F, {pitch, glm::degrees(std::atan2(span.x, span.z)), 0.0F},
            {beam.width, beam.height, length}, beam.color);
    }
    for (const InfraItem& item : pieces.infra) {
        // The models are in meters; their scale is in world units.
        ObjectDraw& draw = box(item.transform.position, item.transform.rotationDegrees, item.transform.scale,
                               item.color);
        draw.mesh = std::string("models/metro/") + InfraPieceName(item.piece);
        draw.glow = item.glows ? item.color * kGlow : vec3(0.0F);
        draw.finish = item.finish;
        draw.pattern = item.pattern;
    }
    return draws;
}

}  // namespace mechapunk
