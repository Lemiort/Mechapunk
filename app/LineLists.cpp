// The rows of the line and station pages (task N, step N9).
#include "LineLists.hpp"

#include <algorithm>
#include <format>
#include <set>

#include "mechapunk/sim/Guideway.hpp"

namespace mechapunk {

std::string LineName(std::uint32_t line) { return std::format("Line {}", line + 1); }

LineFacts FactsOf(const sim::City& city, const sim::Metro& metro, std::uint32_t line) {
    LineFacts facts{.line = line};
    if (line >= city.lines.size()) {
        return facts;
    }
    const sim::TransitLine& saved = city.lines[line];
    facts.stations = saved.stations;
    facts.level = saved.level;
    // The up track: from the cycle's start to the last station's first stop.
    std::uint32_t upMoves = 0;
    for (const sim::LineStop& stop : saved.stops) {
        if (stop.platform != sim::kNoPlatform &&
            city.guideway.platforms.at(stop.platform).station == saved.stations.back()) {
            upMoves = stop.move + 1;
            break;
        }
    }
    std::uint64_t millimetres = 0;
    for (std::uint32_t move = 0; move < upMoves && move < saved.cycle.size(); ++move) {
        const sim::TrackSegment& segment = city.guideway.segments.at(saved.cycle[move].segment);
        millimetres += segment.lengthMm;
        facts.curves += segment.metersPerMinute == sim::kCurveMetersPerMinute ? 1 : 0;
    }
    facts.lengthKm = static_cast<double>(millimetres) / 1e6;
    const std::set<std::uint32_t> own = [&] {
        std::set<std::uint32_t> segments;
        for (const sim::TrackMove& move : saved.cycle) {
            segments.insert(move.segment);
        }
        return segments;
    }();
    for (std::uint32_t other = 0; other < city.lines.size(); ++other) {
        if (other != line && std::ranges::any_of(city.lines[other].cycle, [&](const sim::TrackMove& move) {
                return own.contains(move.segment);
            })) {
            facts.sharesWith.push_back(other);
        }
    }
    if (line < metro.Lines().size()) {
        const sim::MetroLine& running = metro.Lines()[line];
        facts.trains = running.trains;
        facts.roundTripMinutes = running.roundTripMinutes;
        facts.headwayMinutes = running.headwayMinutes;
    }
    const std::vector<sim::EntityId> depots = sim::LineDepots(city, metro);
    if (line < depots.size()) {
        facts.depot = depots[line];
    }
    return facts;
}

std::vector<PlatformRow> PlatformsAt(const sim::City& city, std::uint32_t station) {
    std::vector<PlatformRow> rows;
    for (std::uint32_t platform = 0; platform < city.guideway.platforms.size(); ++platform) {
        const sim::Platform& saved = city.guideway.platforms[platform];
        if (saved.station != station) {
            continue;
        }
        PlatformRow row{.platform = platform};
        for (std::uint32_t line = 0; line < city.lines.size() && row.line == kNoLine; ++line) {
            if (std::ranges::any_of(city.lines[line].stops, [&](const sim::LineStop& stop) {
                    return stop.platform == platform;
                })) {
                row.line = line;
            }
        }
        const sim::TrackSegment& segment = city.guideway.segments.at(saved.segment);
        row.deckMeters = static_cast<double>(city.guideway.nodes.at(segment.from.node).y) / 1000.0;
        rows.push_back(row);
    }
    std::ranges::sort(rows, [](const PlatformRow& a, const PlatformRow& b) {
        return a.line != b.line ? a.line < b.line : a.platform < b.platform;
    });
    return rows;
}

std::vector<std::uint32_t> LinesAt(const sim::City& city, std::uint32_t station) {
    std::vector<std::uint32_t> lines;
    for (std::uint32_t line = 0; line < city.lines.size(); ++line) {
        if (std::ranges::contains(city.lines[line].stations, station)) {
            lines.push_back(line);
        }
    }
    return lines;
}

}  // namespace mechapunk
