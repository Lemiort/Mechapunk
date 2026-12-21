#pragma once

// How a town plans its metro (play-test 2026-11-30): by the travel time it
// saves, not by how far buildings stand from a station. Every night the
// planner reads the commutes (where robots live and where they work), models
// door-to-door times - walking at 75 m a minute against riding the lines with
// a wait at each boarding - and weighs every way it could grow the network:
//
// - a new straight line along a street axis, the length of the built-up part
//   of that street, crossing the lines of the other direction only where
//   they have a station, and stopping there, so every crossing is a transfer
//   and a trip changes at most once (a grid of lines: every east-west line
//   meets every north-south one); a piece that would cross one without a
//   station is not proposed;
// - one, two or three more stations straight on from either end of a line;
//   its track may cross the lines of the other direction, but no new stop
//   stands at or past a crossing where they have no station.
//
// A new line keeps `lineSpacingMeters` from every parallel line and never
// shares its street; stations stand every `stationSpacingMeters` or so, only
// on straight track. The planner picks what saves the most minutes a day for
// the credits it costs, if that is at least `minutesPerThousandCredits`.
// Nothing here is saved: it reads the city and the commutes of the night.
// REQ-193

#include <cstdint>
#include <optional>
#include <vector>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Ids.hpp"
#include "mechapunk/sim/Settings.hpp"

namespace mechapunk::sim {

// Robots living at one street node and working at another.
struct Commute {
    NodeId home;
    NodeId work;
    std::uint32_t robots{};
};

struct NetworkStep {
    bool extend{};
    std::uint32_t line{};  // extend: the line and which of its ends.
    bool atEnd{};
    // Street nodes, straight, in order: a new line's from its first stop to its
    // last; an extension's from the line's end station outward.
    std::vector<NodeId> path;
    // The nodes of `path` where trains stop, in order (an extension's leaves
    // out the end station it starts from).
    std::vector<NodeId> stops;
    double minutesSaved{};  // A day, both ways of every commute.
    std::int64_t cost{};    // Stations not yet there, and blocks of track.
};

// The best step for the network, or nothing worth its cost.
[[nodiscard]] std::optional<NetworkStep> PlanNetwork(const City& city, const std::vector<Commute>& commutes,
                                                     const MetroSettings& settings);

// Minutes a day the network as it stands saves the commutes over walking.
[[nodiscard]] double MinutesSaved(const City& city, const std::vector<Commute>& commutes);

}  // namespace mechapunk::sim
