#pragma once

// REQ-068
// The guideway: a saved graph of track nodes and track segments that any
// vehicle on a fixed way could use (for now, only metro trains). A segment is
// a cubic Bézier curve whose endpoints are attached to a node's side A or
// side B; its length is computed once when it is laid and saved, so timetables
// are built only from saved integers and never depend on how a machine
// samples a curve.
//
// Units: everything saved is whole millimetres (`std::int32_t`) on the city's
// axes (x east, z south, y up from the street): a city node at `(x, z)` meters
// is the point `(x * 1000, 0, z * 1000)`.
//
// Sides: a vehicle arriving at a node through one side leaves through the
// other side, on any segment attached there; two segments on one side are a
// switch, and it never leaves through the side it came in, except at a reversal
// stop where the driver changes ends. This is exact and integer: no angle test
// decides where a train may go.
//
// A move is a segment and a direction: forward means from the segment's
// `from` end to its `to` end.

#include <array>
#include <cstdint>
#include <limits>
#include <optional>
#include <vector>

#include "mechapunk/sim/Ids.hpp"

namespace mechapunk::sim {

// A point of the guideway in whole millimetres, city axes.
struct TrackPoint {
    std::int32_t x{}, y{}, z{};

    bool operator==(const TrackPoint&) const = default;
};

// The two attachment sides of a node (see the header comment).
enum class NodeSide : std::uint8_t { A, B };

// One end of a segment: a node and the side of that node it attaches to.
struct TrackEnd {
    std::uint32_t node{};
    NodeSide side{NodeSide::A};

    bool operator==(const TrackEnd&) const = default;
};

// A cubic Bézier from `from` to `to` with the given control points.
// `lengthMm` is laid when the segment is built and saved; `metersPerMinute`
// is the speed a vehicle may take on it (500 on straight track, slower on
// curves).
struct TrackSegment {
    TrackEnd from, to;
    TrackPoint control1, control2;
    std::uint32_t lengthMm{};
    std::uint32_t metersPerMinute{500};

    bool operator==(const TrackSegment&) const = default;
};

// Two tracks of one level that cross in plan without sharing a node, as
// segment indices; the timetable treats both as one block.
struct TrackCrossing {
    std::uint32_t first{}, second{};

    bool operator==(const TrackCrossing&) const = default;
};

// A station's platform: `kPlatformMeters` long, centred `centerMm` along
// `segment`, on its right (`side` +1) or left (-1) of the segment's forward
// direction. Track never turns at a station. Laid track puts a platform outside
// its track, on the right of the train that stops there (trains keep right),
// centred on the station's node.
struct Platform {
    std::uint32_t station{};
    std::uint32_t segment{};
    std::uint32_t centerMm{};
    std::int8_t side{1};

    bool operator==(const Platform&) const = default;
};

// A step along a segment in the direction of travel.
struct TrackMove {
    std::uint32_t segment{};
    bool forward{true};

    bool operator==(const TrackMove&) const = default;
};

// The guideway as saved in the city.
struct Guideway {
    std::vector<TrackPoint> nodes;
    std::vector<TrackSegment> segments;
    std::vector<TrackCrossing> crossings;
    std::vector<Platform> platforms;

    bool operator==(const Guideway&) const = default;
};

// No platform: what `LineStop::platform` holds at a reversal stop, where the
// driver changes ends. Larger than any platform index.
inline constexpr std::uint32_t kNoPlatform =
    std::numeric_limits<std::uint32_t>::max();

// A stop on a line's cycle: `move` indexes the cycle (the move the train
// arrives on) and `atMm` is where along that move, measured in its direction of
// travel. `platform` is the platform the train stops at, or `kNoPlatform` for a
// **reversal stop** in a tail, where the driver changes ends and no rider is
// there.
struct LineStop {
    std::uint32_t move{};
    std::uint32_t atMm{};
    std::uint32_t platform{kNoPlatform};

    bool operator==(const LineStop&) const = default;
};

// A metro line as saved in the city: the stations it serves in order along
// itself, the level its deck stands on (`kLevelDeckMm`'s index), and its
// **cycle**: the moves of one round trip, which end where they began, with the
// stops on them in cycle order. The first stop is the first station's platform
// at the cycle's start, so a train's first arrival there is minute 0 of its
// round trip; the cycle turns in both tails, reversing in each (nothing on a
// loop line, which is why a ride can run on into the same train's next run).
struct TransitLine {
    std::vector<std::uint32_t> stations;
    std::uint8_t level{};
    std::vector<TrackMove> cycle;
    std::vector<LineStop> stops;
    // The building whose crew room runs the line and whose roof shed keeps its
    // trains (task N, step N8a); none until one is raised. Saved, so a line
    // keeps its depot when lines open and are numbered anew.
    EntityId depot;
    // For each train, the moves from the end of its siding in the depot's
    // shed to the line's first platform (task N, step N8b): out of the shed,
    // round the curve onto the up track and along it. Empty while the line
    // has no depot track (no depot yet, or one its spur cannot reach).
    std::vector<std::vector<TrackMove>> fromDepot;
    // How many trains run the line; 0 means as many as the headway rule gives
    // (task O, step O10: the Metro Authority adds one to a crowded line at 03:00,
    // when no train runs). Robots left on the line's platforms by full trains
    // today and yesterday: yesterday's decide the night's review.
    std::uint32_t trains{};
    std::uint32_t crowdedToday{};
    std::uint32_t crowdedYesterday{};

    bool operator==(const TransitLine&) const = default;
};

// A platform is 28 m long: today's 2 * kPlatformHalfLength in the view.
inline constexpr int kPlatformMeters = 28;
// A turning intersection curves on a radius of 15 m; a track offset o to the
// right of the direction of travel has radius 15 m - o on a right turn.
inline constexpr std::int32_t kCurveRadiusMm = 15000;
// Trains run curves at 200 m a minute against 500 on the straight.
inline constexpr std::uint32_t kCurveMetersPerMinute = 200;
// A quarter arc is a cubic Bézier whose handles are 4/3 * tan(22.5 degrees)
// times its radius long.
inline constexpr double kHandleFraction = 0.5523;
// Deck height of level 0 (today's rows) and level 1 (today's columns) in mm
// above the street; lines on different levels cross freely.
inline constexpr std::array<std::int32_t, 2> kLevelDeckMm{8000, 14000};
// On a straight double-track block the up track lies 1800 mm to the right of
// the direction of travel and the down track 1800 mm to the left.
inline constexpr std::int32_t kTrackOffsetMm = 1800;

// The length of a cubic Bézier: 64 straight pieces of the curve summed in
// double precision and rounded to the millimetre. Called once when a segment
// is laid, never while the simulation runs.
std::uint32_t LayLength(TrackPoint a, TrackPoint c1, TrackPoint c2,
                        TrackPoint b);

// A straight segment between two existing nodes: handles at a third and two
// thirds, length laid, 500 m a minute.
TrackSegment Straight(const Guideway& guideway, TrackEnd from, TrackEnd to);

// A quarter-circle arc between two existing nodes that are its tangent
// points, given the radius it turns on. The caller passes the incoming
// and outgoing directions as unit steps in x and z (one of the four street
// directions each) so the function never guesses which way the arc bends;
// the handles point along them, each kHandleFraction * radiusMm long.
// 200 m a minute.
TrackSegment QuarterArc(const Guideway& guideway, TrackEnd from, TrackEnd to,
                        std::int32_t radiusMm,
                        std::array<std::int32_t, 2> incoming,
                        std::array<std::int32_t, 2> outgoing);

// A point on the guideway in meters with the unit tangent of the move's
// direction there. Only the view and tests call PoseAt; the simulation never
// does.
struct TrackPose {
    double x{}, y{}, z{};
    double dx{}, dy{}, dz{};
};

// The pose `mm` along a move by arc length (a 64-sample table of the curve,
// linear between samples; clamped to the move's ends).
TrackPose PoseAt(const Guideway& guideway, TrackMove move, double mm);

// The pose `offsetMm` ahead of (negative: behind) a point `alongMm` along
// move `move` of a cycle, walking into the next or the previous move when the
// offset passes a move's end. Where the cycle reverses there (a train changes
// ends), the track runs on past that node, so the pose goes on straight along
// the arriving move's tangent there instead, into the tail: ahead of a train
// arriving, and behind one that has turned (facing back toward the node). Only the view calls it, to pose each car.
// With `wrap` false the moves are a way with two ends (a train's way out of its
// depot), and the pose goes on straight past either end.
TrackPose PoseOnCycle(const Guideway& guideway, const std::vector<TrackMove>& cycle,
                      std::uint32_t move, double alongMm, double offsetMm, bool wrap = true);

// The moves that leave the node `move` ends at through the other side than
// the one it arrived by, in segment order; empty at a bumper.
std::vector<TrackMove> NextMoves(const Guideway& guideway, TrackMove move);

// The same segment with the direction of travel flipped. Used at a reversal
// stop, where a train changes ends; NextMoves never offers it.
TrackMove Reversed(TrackMove move);

// The shortest chain of moves (by the saved lengthMm) from the end of `start`
// until a move runs along `targetSegment`, either direction, never reversing;
// Dijkstra over moves, ties broken by segment index. The chain includes the
// move along the target segment (when `start` itself runs along it, the chain
// is just `start`) and is empty-optional when no path exists.
std::optional<std::vector<TrackMove>> FindPath(const Guideway& guideway,
                                               TrackMove start,
                                               std::uint32_t targetSegment);

}  // namespace mechapunk::sim
