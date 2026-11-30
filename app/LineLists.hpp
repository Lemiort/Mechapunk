#pragma once

// What the line and station pages show (task N, step N9): plain functions of
// the city and its metro, so the pages only draw what these return.

#include <cstdint>
#include <string>
#include <vector>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Metro.hpp"

namespace mechapunk {

inline constexpr std::uint32_t kNoLine = UINT32_MAX;

// The facts of one metro line.
struct LineFacts {
    std::uint32_t line{};
    std::vector<std::uint32_t> stations;  // In order along the line.
    std::uint8_t level{};                 // Of its first section.
    double lengthKm{};                    // Of its up track, first station to last.
    std::uint32_t curves{};               // Curves on its up track.
    std::vector<std::uint32_t> sharesWith;  // Lines on any of the same track.
    std::uint32_t trains{};
    double roundTripMinutes{};
    double headwayMinutes{};
    sim::EntityId depot;  // Invalid: none yet.
};

// A line's name as the pages print it: "Line 3".
[[nodiscard]] std::string LineName(std::uint32_t line);

[[nodiscard]] LineFacts FactsOf(const sim::City& city, const sim::Metro& metro, std::uint32_t line);

// One platform of a station: which line stops there, and how high.
struct PlatformRow {
    std::uint32_t platform{};
    std::uint32_t line{kNoLine};  // kNoLine: no line stops there.
    double deckMeters{};
};

// A station's platforms, by line then platform; and the lines that serve it.
[[nodiscard]] std::vector<PlatformRow> PlatformsAt(const sim::City& city, std::uint32_t station);
[[nodiscard]] std::vector<std::uint32_t> LinesAt(const sim::City& city, std::uint32_t station);

}  // namespace mechapunk
