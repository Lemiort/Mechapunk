// REQ-069
// N2a (task N): lay today's grid lines as track, and save the transit lines.
//
// Metro derives the lines; laying them turns each line into guideway nodes,
// segments, platforms and a `TransitLine` whose cycle is exactly one round
// trip, in Metro's shape: up track from the first station to the last, a
// 40 m tail (`kTailMeters`) beyond each end station on its own track's side,
// a crossover there to the other track and 20 m back - so the turn from a
// station's platform on one track to its platform on the other is 80 m -
// the driver changing ends at each crossover node, where the cycle stands a
// reversal stop and a down train meets its up train.
//
// Units: guideway points are whole millimetres on the city's axes, a node's
// `y` its level's deck; the up track lies `kTrackOffsetMm` to the right of
// the line's direction of travel (trains keep right) and the down track the
// same to the left. Every node of the cycle joins its two sides exactly once
// - the move a train arrives on ends at side A, the move it leaves on starts
// at side B - so NextMoves always continues and a grid line needs no switch
// and no reversal in its cycle; the reversal stops only mark where the
// driver changes ends.

#include "mechapunk/sim/TrackLaying.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

#include "mechapunk/sim/Centre.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Guideway.hpp"
#include <map>

#include "mechapunk/sim/Metro.hpp"

namespace mechapunk::sim {

namespace {

// A line runs along its street from its first station to its last: east for a
// row, south for a column.
constexpr std::array<std::array<std::int32_t, 2>, 2> kAlongOf{
    std::array<std::int32_t, 2>{1, 0}, std::array<std::int32_t, 2>{0, 1}};

void LayLine(LaidNetwork& laid, const City& city, const GridLine& metroLine) {
  TransitLine line;
  line.stations = metroLine.stations;
  line.level = metroLine.level;
  const auto along = kAlongOf[line.level];
  const auto& firstNode =
      city.nodes.at(city.stations.at(line.stations.front()).node.value);
  const std::array<std::int32_t, 2> origin{firstNode.x * 1000,
                                           firstNode.z * 1000};

  // A station's place along the line, in millimetres; a line's stations
  // are on its street, so the up and down tracks need one node each, and
  // each tail needs the crossover node 40 m past an end station and the
  // node 20 m back on the other track.
  std::vector<std::int32_t> placeMm;
  for (const double meters : metroLine.meters) {
    placeMm.push_back(static_cast<std::int32_t>(std::lround(meters * 1000.0)));
  }
  const auto offsetMm = kTrackOffsetMm;
  const std::int32_t tailMm =
      static_cast<std::int32_t>(std::lround(kTailMeters * 1000.0));
  const std::int32_t backMm = tailMm / 2;
  const std::int32_t stubMm =
      tailMm + static_cast<std::int32_t>(std::lround(kStubMeters * 1000.0));

  // The deck at a station of the line; its tails lie at the end stations'.
  const auto deckAt = [&](std::size_t station) {
    return DeckAt(city, city.nodes.at(city.stations.at(line.stations.at(station)).node.value),
                  along[0] != 0);
  };
  const std::int32_t nearDeck = deckAt(0);
  const std::int32_t farDeck = deckAt(line.stations.size() - 1u);
  const auto addNode = [&](std::int32_t metersMm, std::int32_t acrossMm, std::int32_t deck) {
    const std::array<std::int32_t, 2> right{-along[1], along[0]};
    laid.guideway.nodes.push_back(
        {.x = origin[0] + along[0] * metersMm + right[0] * acrossMm,
         .y = deck,
         .z = origin[1] + along[1] * metersMm + right[1] * acrossMm});
    return static_cast<std::uint32_t>(laid.guideway.nodes.size() - 1u);
  };
  std::vector<std::uint32_t> upNode, downNode;
  for (std::size_t s = 0; s != line.stations.size(); ++s) {
    upNode.push_back(addNode(placeMm[s], offsetMm, deckAt(s)));
  }
  for (std::size_t s = 0; s != line.stations.size(); ++s) {
    downNode.push_back(addNode(placeMm[s], -offsetMm, deckAt(s)));
  }
  const auto farCrossover = addNode(placeMm.back() + tailMm, offsetMm, farDeck);
  const auto farDown = addNode(placeMm.back() + backMm, -offsetMm, farDeck);
  const auto nearCrossover = addNode(-tailMm, -offsetMm, nearDeck);
  const auto nearBack = addNode(-backMm, offsetMm, nearDeck);
  // The tails do not stop at the crossovers: each track runs on a whole
  // train and a little (kStubMeters) and ends there, so a train fits in a
  // tail clear of the switch.
  const auto farUpStub = addNode(placeMm.back() + stubMm, offsetMm, farDeck);
  const auto farDownStub = addNode(placeMm.back() + stubMm, -offsetMm, farDeck);
  const auto nearDownStub = addNode(-stubMm, -offsetMm, nearDeck);
  const auto nearUpStub = addNode(-stubMm, offsetMm, nearDeck);

  // The cycle, walked in order: every move arrives at side A and leaves
  // through side B, so the walk closes at its start.
  const auto addSegment = [&](std::uint32_t from, std::uint32_t to) {
    for (const std::uint32_t segment : LayRun(city, laid.guideway, from, to)) {
      line.cycle.push_back(TrackMove{.segment = segment, .forward = true});
    }
  };
  const auto addAslant = [&](std::uint32_t from, std::uint32_t to) {
    laid.guideway.segments.push_back(
        Straight(laid.guideway, {.node = from, .side = NodeSide::A},
                 {.node = to, .side = NodeSide::B}));
    line.cycle.push_back(
        TrackMove{.segment = static_cast<std::uint32_t>(
                      laid.guideway.segments.size() - 1u),
                  .forward = true});
  };
  // The stop where a train stands at the end of the move it arrives on, at
  // the platform its train stops at. The platform comes to exist with the
  // stop, centred on the stop's place along the segment, outside it on the
  // train's right; whose station it is follows below, by cycle order.
  const auto stopAtEnd = [&]() {
    line.stops.push_back(LineStop{.move = static_cast<std::uint32_t>(
                                      line.cycle.size() - 1u),
                                   .atMm = laid.guideway.segments.back().lengthMm,
                                   .platform = static_cast<std::uint32_t>(
                                       laid.guideway.platforms.size())});
    laid.guideway.platforms.push_back(
        Platform{.station = 0U,
                 .segment = line.cycle.back().segment,
                 .centerMm = laid.guideway.segments.back().lengthMm,
                 .side = 1});
  };
  // The driver's turn in a tail: a stop with no platform, where a down
  // train meets its up train and the ends change over.
  const auto reverseAtEnd = [&]() {
    line.stops.push_back(LineStop{.move = static_cast<std::uint32_t>(
                                      line.cycle.size() - 1u),
                                   .atMm = laid.guideway.segments.back().lengthMm,
                                   .platform = kNoPlatform});
  };

  // Up track from the first station to the last, its 40 m tail and the
  // crossover, the down track back through the stations, its tail and
  // crossover, and the 20 m back that closes the cycle at the start node.
  for (std::size_t s = 1; s != line.stations.size(); ++s) {
    addSegment(upNode[s - 1u], upNode[s]);
    stopAtEnd();
  }
  addSegment(upNode.back(), farCrossover);
  reverseAtEnd();
  // The crossovers run aslant from one track to the other, always level.
  addAslant(farCrossover, farDown);
  for (std::size_t s = line.stations.size(); s-- > 0;) {
    const auto from = s + 1u == line.stations.size() ? farDown
                                                     : downNode[s + 1u];
    addSegment(from, downNode[s]);
    stopAtEnd();
  }
  addSegment(downNode.front(), nearCrossover);
  reverseAtEnd();
  addAslant(nearCrossover, nearBack);
  addSegment(nearBack, upNode.front());

  // The stubs beyond the crossovers, no move of the cycle: they are laid
  // on the side a train arrives at, so `NextMoves` never offers them and a
  // train in a tail stands clear of the crossover.
  laid.guideway.segments.push_back(Straight(
      laid.guideway, {.node = farCrossover, .side = NodeSide::B},
      {.node = farUpStub, .side = NodeSide::A}));
  laid.guideway.segments.push_back(
      Straight(laid.guideway, {.node = nearBack, .side = NodeSide::B},
               {.node = nearUpStub, .side = NodeSide::A}));
  laid.guideway.segments.push_back(
      Straight(laid.guideway, {.node = farDown, .side = NodeSide::B},
               {.node = farDownStub, .side = NodeSide::A}));
  laid.guideway.segments.push_back(
      Straight(laid.guideway, {.node = nearDownStub, .side = NodeSide::A},
               {.node = nearCrossover, .side = NodeSide::B}));

  // The first stop: the first station's up platform at the cycle's start,
  // where the platform stands at the segment's start (the first move's
  // centre is not where it stands, which is what `centerMm` is for).
  line.stops.insert(line.stops.begin(),
                    LineStop{.move = 0U,
                             .atMm = 0U,
                             .platform = static_cast<std::uint32_t>(
                                 laid.guideway.platforms.size())});
  laid.guideway.platforms.push_back(
      Platform{.station = 0U,
               .segment = line.cycle.front().segment,
               .centerMm = 0U,
               .side = 1});

  // Each platform's station, by cycle order: a line's stops run its
  // stations along the up track, then back along the down track.
  std::vector<std::uint32_t> order(line.stations.begin(), line.stations.end());
  order.insert(order.end(), line.stations.rbegin(), line.stations.rend());
  std::size_t at = 0;
  for (const auto& stop : line.stops) {
    if (stop.platform == kNoPlatform) {
      continue;
    }
    laid.guideway.platforms.at(stop.platform).station = order.at(at);
    ++at;
  }

  laid.lines.push_back(std::move(line));
}

}  // namespace

std::vector<GridLine> DeriveGridLines(const City& city) {
  std::map<std::int32_t, std::vector<std::uint32_t>> rows;
  std::map<std::int32_t, std::vector<std::uint32_t>> columns;
  for (std::uint32_t station = 0; station < city.stations.size(); ++station) {
    const CityNode& node = city.nodes.at(city.stations[station].node.value);
    rows[node.z].push_back(station);
    columns[node.x].push_back(station);
  }
  std::vector<GridLine> lines;
  const auto add = [&](std::uint8_t level, std::vector<std::uint32_t> stations) {
    if (stations.size() < 2) {
      return;
    }
    const auto along = [&](std::uint32_t station) {
      const CityNode& node = city.nodes.at(city.stations[station].node.value);
      return level == 0 ? node.x : node.z;
    };
    std::ranges::sort(stations, {}, along);
    // No line ends below the centre: its tail would lie on a ramp. REQ-314
    const auto ends = [&](std::uint32_t station) {
      return city.centre && city.stations[station].node == city.centre->interchange;
    };
    if (ends(stations.front())) {
      stations.erase(stations.begin());
    }
    if (!stations.empty() && ends(stations.back())) {
      stations.pop_back();
    }
    if (stations.size() < 2) {
      return;
    }
    GridLine line{.level = level, .stations = std::move(stations)};
    const std::int32_t origin = along(line.stations.front());
    for (const std::uint32_t station : line.stations) {
      line.meters.push_back(static_cast<double>(along(station) - origin));
    }
    lines.push_back(std::move(line));
  };
  for (auto& [z, stations] : rows) {
    add(0, std::move(stations));
  }
  for (auto& [x, stations] : columns) {
    add(1, std::move(stations));
  }
  return lines;
}

LaidNetwork LayGridTracks(const City& city) {
  LaidNetwork laid;
  for (const GridLine& metroLine : DeriveGridLines(city)) {
    LayLine(laid, city, metroLine);
  }
  return laid;
}

}  // namespace mechapunk::sim
