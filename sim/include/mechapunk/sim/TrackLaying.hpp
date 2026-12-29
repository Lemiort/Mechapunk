#pragma once

// The track of the elevated metro, laid from today's grid. Metro derives
// its lines from the city (rows and columns of stations); laying them as
// track turns each line into a saved guideway graph and a saved `TransitLine`
// whose cycle is one round trip, so timetables are built only from saved
// integers and never depend on how a machine samples a curve (N2c).
//
// A line's track, as Metro's rules already picture it: the up track from its
// first station to its last, one 40 m tail (`kTailMeters`) beyond each end
// station on the track's own side, a crossover there to the other track and
// 20 m back, then the down track back through the stations. The cycle of
// `TransitLine` is exactly this loop of moves; the driver changes ends at
// both crossover nodes, which is where the cycle stands a reversal stop
// (`kNoPlatform`) and where a down train meets its up train.

#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <vector>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Guideway.hpp"
#include "mechapunk/sim/Land.hpp"

namespace mechapunk::sim {

// A straight line of stations of the grid, found from the city alone: the
// stations on one row of intersections (level 0) or one column (level 1),
// two or more of them. `Metro` and the laying of track both start from these.
struct GridLine {
    std::uint8_t level{0};  // 0 a row, 1 a column, as TransitLine::level.
    // Indices into City::stations, in order along the line (west to east for
    // rows, north to south for columns).
    std::vector<std::uint32_t> stations;
    // Meters along the line from its first station.
    std::vector<double> meters;
};

// Rows by z, then columns by x, in order; only lines of two or more stations.
// No random numbers.
[[nodiscard]] std::vector<GridLine> DeriveGridLines(const City& city);

// The metro laid as a guideway: its nodes, segments, crossings and
// platforms, and its lines, in the same order as `Metro::Lines`.
struct LaidNetwork {
    Guideway guideway;
    std::vector<TransitLine> lines;
};

// Track is level this far either side of every crossing: past the crossing
// street, along half a platform, and to where a curve begins.
inline constexpr std::int32_t kLevelAtCrossingMm = 15000;
// A ramp rises out of the level and falls back into it over this length.
inline constexpr std::int32_t kRampEaseMm = 20000;
// The steepest track laid, in thousandths.
inline constexpr std::int32_t kSteepestPerMille = 120;

// Lays straight track along a street from one guideway node to another, both
// on the same track, and returns its segments in order, each forward. Where
// the crossings between lie at different heights (`DeckAt`) it slopes between
// their level stretches: a ramp of three pieces, eased at both ends. One
// segment when all is level.
// REQ-314
std::vector<std::uint32_t> LayRun(const City& city, Guideway& guideway, std::uint32_t from,
                                  std::uint32_t to);

// The street nodes a new stretch of track runs over, from `from` (a line's
// end station, or a new line's first) to `to`: leaving `from` away from
// `before` (the station before it on the line; an invalid id for a new line),
// by the shortest way in meters plus 200 for each turn, ties by node id. It
// never turns back and turns only at a node with no station. Track crossing
// its way is no obstacle: east-west track runs on level 0 and north-south
// track on level 1, so crossing tracks pass one over the other. Both ends are
// included; empty when no path exists (task N, step N7a).
// With `shareTrack` false it keeps off every block that already carries
// track along it. Segments in `ignore` count as no track: the tail a line
// extended from its end takes up.
[[nodiscard]] std::vector<NodeId> PlanTrackPath(const City& city, NodeId from, NodeId before,
                                                NodeId to, bool shareTrack = true,
                                                const std::vector<std::uint32_t>& ignore = {});

// The street blocks (edge indices) that carry track along them for a metre
// or more, curves included (each runs 15 m into the two blocks it joins).
[[nodiscard]] std::vector<bool> BlocksWithTrack(const City& city,
                                              const std::vector<std::uint32_t>& ignore = {});

// The blocks each segment runs along, worked out once for asking the same with
// many different `ignore`s. It holds while streets and track stay as they are,
// so it is made where they do and never kept.
// REQ-273
class TrackMarks {
public:
    explicit TrackMarks(const City& city);
    // As `BlocksWithTrack` answers.
    [[nodiscard]] std::vector<bool> Blocks(const std::vector<std::uint32_t>& ignore = {}) const;

private:
    std::size_t blocks_{};
    std::vector<std::vector<std::uint32_t>> along_;  // Per segment.
};

// Whether the 53.5 m tail beyond an end `station`, reached from street node
// `from`, runs over blocks free of track along them.
[[nodiscard]] bool TailFits(const City& city, NodeId station, NodeId from,
                            const std::vector<std::uint32_t>& ignore = {});
// The same, where the blocks that carry track are known already.
[[nodiscard]] bool TailFits(const City& city, NodeId station, NodeId from,
                            const std::vector<bool>& carries);

// The segments of a line's turn at one end, stubs included: what ExtendLine
// takes up there.
[[nodiscard]] std::vector<std::uint32_t> TailSegments(const City& city, std::uint32_t line, bool atEnd);

// N7b: laying track for a growing town, on streets that carry no track of
// the line's level (a shared trunk with a junction is step N7d).
//
// Extends line `line` at its last station (`atEnd`) or its first along
// `path` (from that station to the new one, as PlanTrackPath gives it) to
// `station`: the tail at that end is taken up, both tracks are laid block by
// block with a quarter arc at each turn, a new tail beyond the new station,
// and the line's cycle, stops and stations take the new stretch in.
void ExtendLine(City& city, std::uint32_t line, bool atEnd, const std::vector<NodeId>& path,
                std::uint32_t station);

// A new line between two stations along `path` (from the first station's
// node to the last's), both tails included; its index. Track runs east-west
// on level 0 and north-south on level 1, climbing on the curves between.
std::uint32_t OpenLine(City& city, const std::vector<NodeId>& path, std::uint32_t firstStation,
                       std::uint32_t lastStation);

// Splits a straight segment at a point on it: the first part keeps its index,
// the second is appended; platforms, crossings and every line's cycle and
// stops follow. The new node, from-side A and to-side B as laying lays them.
std::uint32_t SplitSegment(Guideway& guideway, std::vector<TransitLine>& lines,
                           std::uint32_t segment, TrackPoint point);

// For each block of `path`, whether another line's track (straight, in its
// cycle) runs along it, which a line laid there shares (task N, step N7d).
[[nodiscard]] std::vector<bool> SharedBlocks(const City& city, const std::vector<NodeId>& path,
                                             std::optional<std::uint32_t> self);
// Whether a path may share those blocks: never its first or last block (its
// stations stand on track of their own), and each shared stretch joined and
// left on a turn.
[[nodiscard]] bool ShareablePath(const City& city, const std::vector<NodeId>& path,
                                 const std::vector<bool>& shared);

// Removes these segments (any order) from the guideway, and every node no
// segment uses any more, renumbering what is left everywhere: segment ends,
// crossings (a pair with an erased segment goes), platforms and every line's
// cycle. No platform and no cycle may stand on an erased segment.
void EraseSegments(Guideway& guideway, std::vector<TransitLine>& lines,
                   std::vector<std::uint32_t> segments);

// How a station no line serves is joined to one (task N, step N7c): on from
// the end of a line, nearest by street, or a new line from the nearest other
// station. Nothing when a line serves it already or no track can reach it.
struct TrackConnection {
    bool extend{};
    std::uint32_t line{};  // extend: the line, and which of its ends.
    bool atEnd{};
    std::uint32_t from{};  // a new line: its first station.
    std::vector<NodeId> path;
};
// The street node a line's track comes into its end station from: the far end
// of the block beside the station that carries a straight of the line's own
// cycle, not of `tail` (its turn there). The line may have turned between its
// last two stations, so the station before is no guide. UINT32_MAX for none.
[[nodiscard]] NodeId ArrivesFrom(const City& city, std::uint32_t line, std::uint32_t station,
                                 const std::vector<std::uint32_t>& tail);

[[nodiscard]] std::optional<TrackConnection> PlanConnection(const City& city, std::uint32_t station);

// The depot's frontage on the street along line `line` (task X, step X5b1):
// a frontage for the lot a depot is raised with - a building's default lot -
// near `node`, reach 0, on the edges along the line's axis only, so the
// depot faces the street its trains run on. `land` is the city's land as it
// stands (`LandOf`); the depot's lot must still be taken on it. Nothing
// when no frontage fits.
// REQ-167
[[nodiscard]] std::optional<Frontage> DepotFrontageAt(const City& city,
                                                      const LandMap& land,
                                                      std::uint32_t line,
                                                      NodeId node);

// Where a line's depot would stand: of every node on the line's street where
// the depot's track fits and a frontage is found on free land, the one nearest
// its first station, ties to the lowest id. No plot counts: the depot stands on
// the land, not on a corner. Nothing when no node fits.
// REQ-167
struct DepotPlace {
    NodeId node;
    Frontage frontage;
};
[[nodiscard]] std::optional<DepotPlace> FindDepotPlace(const City& city, const LandMap& land,
                                                       std::uint32_t line);

// Where a building stands: the middle of its lot, in millimetres on the
// city's axes: the middle of its `LotRect` (task X, step X5b1). Every
// building has a frontage (task X, step X7c3: validation fails one
// without), so the lot is always there to take. The view draws every
// building there (task N, step N8b).
[[nodiscard]] std::array<double, 2> PlotCenterMm(const City& city, const Building& building);

// Lays line `line`'s depot track into the building `TransitLine::depot`
// names: one siding per train under the shed on its roof, the throat, the lead
// and a curve onto the line's up track, joining it with a switch, and the
// moves each train takes out of the shed (`fromDepot`). Nothing when the line
// has no depot or its up track does not run past the depot's street.
void LayDepotTrack(City& city, std::uint32_t line);
// Whether a depot raised now at `node` (its newest building), on the
// frontage `frontage` names, would get depot track: its plot lies beside the
// line's up track, near enough to join it.
[[nodiscard]] bool DepotTrackFits(const City& city, std::uint32_t line, NodeId node,
                                  const Frontage& frontage);
// Takes a line's depot track up again (before its ends are laid anew).
void TakeUpDepotTrack(City& city, std::uint32_t line);

// The checks a load runs on the guideway and the metro lines (Validation.cpp),
// for the tests of laying track.
[[nodiscard]] std::expected<void, std::string> ValidateGuideway(const City& city);

// The guideway and lines of `city`'s metro: the same lines, in the same
// order, as deriving them with Metro.
[[nodiscard]] LaidNetwork LayGridTracks(const City& city);

}  // namespace mechapunk::sim
