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

#include <cstdint>
#include <vector>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Guideway.hpp"

namespace mechapunk::sim {

// The metro laid as a guideway: its nodes, segments, crossings and
// platforms, and its lines, in the same order as `Metro::Lines`.
struct LaidNetwork {
    Guideway guideway;
    std::vector<TransitLine> lines;
};

// The guideway and lines of `city`'s metro: the same lines, in the same
// order, as deriving them with Metro.
[[nodiscard]] LaidNetwork LayGridTracks(const City& city);

}  // namespace mechapunk::sim
