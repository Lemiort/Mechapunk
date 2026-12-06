// The Transport tab of the statistics window: how robots get about - walks
// against metro rides by day, the share that ride, the fares - and the metro
// now: its lines, and its stations with the riders setting out from them and
// heading for them, each a link to its page.

#include "StatisticsInternal.hpp"

#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <vector>

#include <imgui.h>

#include "LineLists.hpp"
#include "Links.hpp"

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Economy.hpp"
#include "UiTheme.hpp"

namespace mechapunk {

namespace {

// Rides in every thousand trips, walks and rides together.
double RideShare(const sim::DayCounters& day) {
    const std::int64_t trips = day.walks + day.metroRides;
    return trips > 0 ? static_cast<double>(day.metroRides) * 1000.0 / static_cast<double>(trips) : 0.0;
}

std::string Share(double perMille) { return std::format("{:.1f}%", perMille / 10.0); }

// The station a ride's stop stands at: the platform of that stop of the line's
// saved cycle names it (task N laid them). Nothing when the line, the stop or
// the platform is not there, or when the stop is a reversal, which has no
// platform and no station to count.
std::optional<std::uint32_t> StationOfStop(const sim::City& city, std::uint32_t line,
                                          std::uint32_t stop) {
    if (line >= city.lines.size() || stop >= city.lines[line].stops.size()) {
        return {};
    }
    const std::uint32_t platform = city.lines[line].stops[stop].platform;
    if (platform == sim::kNoPlatform || platform >= city.guideway.platforms.size()) {
        return {};
    }
    const std::uint32_t station = city.guideway.platforms[platform].station;
    if (station >= city.stations.size()) {
        return {};
    }
    return station;
}

}  // namespace

void DrawTransport(const std::vector<sim::DailyStats>& history, const WorldFrame& frame,
                   const CityView& city, std::optional<InspectorRequest>* request) {
    const sim::DayCounters& today = frame.economy->today;
    static const sim::DayCounters kNone{};
    const sim::DayCounters& yesterday = history.empty() ? kNone : history.back().counted;
    // Riding now: on the way to a station, waiting there or on a train. The
    // robot's own steps say which trains it takes and when it is on them
    // (step O3d took the frame's copy of the ride away), so the stations a
    // trip goes between come from the stops of its first and its last ride.
    const sim::City& map = city.City();
    std::vector<std::uint32_t> from(map.stations.size(), 0);
    std::vector<std::uint32_t> to(map.stations.size(), 0);
    std::uint32_t onTrains = 0;
    std::uint32_t riding = 0;
    const auto now = static_cast<double>(frame.tick);
    for (const RobotFrame& robot : frame.robots) {
        if (!robot.route) {
            continue;
        }
        const auto span = sim::RideOf(*robot.route);
        if (!span) {
            continue;
        }
        const auto board = StationOfStop(map, span->line, span->fromStop);
        const auto alight = StationOfStop(map, span->alightLine, span->toStop);
        if (!board || !alight || *board == *alight) {
            continue;
        }
        ++riding;
        ++from[*board];
        ++to[*alight];
        if (now >= span->boardsAt && now < span->alightsAt) {
            ++onTrains;
        }
    }
    if (BeginFacts("transport")) {
        Row("Today so far: walks / metro rides", std::format("{} / {}", today.walks, today.metroRides));
        Row("Yesterday: walks / metro rides", std::format("{} / {}", yesterday.walks, yesterday.metroRides));
        Row("Trips by metro yesterday", Share(RideShare(yesterday)));
        Row("Fares today / yesterday", std::format("{} / {}", Credits(today.fares), Credits(yesterday.fares)));
        Row("Left on platforms today / yesterday",
            std::format("{} / {}", today.leftOnPlatform, yesterday.leftOnPlatform));
        Row("Riding now / on a train", std::format("{} / {}", riding, onTrains));
        Row("Lines / stations", std::format("{} / {}", map.lines.size(), map.stations.size()));
        ImGui::EndTable();
    }
    PlotCount("Metro rides", history, [](const auto& d) { return d.counted.metroRides; });
    PlotCount("Left on platforms by full trains", history,
              [](const auto& d) { return d.counted.leftOnPlatform; });
    PlotCount("Walks", history, [](const auto& d) { return d.counted.walks; });
    Plot("Trips by metro", history, [](const auto& d) { return RideShare(d.counted); }, Share);
    Plot("Fares", history, [](const auto& d) { return static_cast<double>(d.counted.fares); },
         [](double value) { return Credits(static_cast<std::int64_t>(value)); });

    constexpr ImGuiTableFlags kFlags = ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV;
    theme::Section("Lines");
    if (ImGui::BeginTable("lines", 5, kFlags)) {
        for (const char* column : {"Line", "Stations", "Trains", "Every", "Round trip"}) {
            ImGui::TableSetupColumn(column);
        }
        ImGui::TableHeadersRow();
        for (std::uint32_t line = 0; line < map.lines.size(); ++line) {
            const LineFacts facts = FactsOf(map, city.Transit(), line);
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            if (auto link = LineLink(line, "")) {
                *request = *link;
            }
            ImGui::TableSetColumnIndex(1);
            ImGui::Text("%zu", facts.stations.size());
            ImGui::TableSetColumnIndex(2);
            ImGui::Text("%u", facts.trains);
            ImGui::TableSetColumnIndex(3);
            ImGui::Text("%.0f min", facts.headwayMinutes);
            ImGui::TableSetColumnIndex(4);
            ImGui::Text("%.0f min", facts.roundTripMinutes);
        }
        ImGui::EndTable();
    }
    theme::Section("Stations: riders now");
    if (ImGui::BeginTable("stations", 4, kFlags | ImGuiTableFlags_ScrollY, ImVec2{0.0F, -FLT_MIN})) {
        ImGui::TableSetupScrollFreeze(0, 1);
        for (const char* column : {"Station", "Lines", "Setting out", "Heading there"}) {
            ImGui::TableSetupColumn(column);
        }
        ImGui::TableHeadersRow();
        for (std::uint32_t station = 0; station < map.stations.size(); ++station) {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            if (auto link = StationLink(city, station, "")) {
                *request = *link;
            }
            ImGui::TableSetColumnIndex(1);
            std::string lines;
            for (const std::uint32_t line : LinesAt(map, station)) {
                lines += (lines.empty() ? "" : ", ") + std::to_string(line + 1);
            }
            ImGui::TextUnformatted(lines.empty() ? "none yet" : lines.c_str());
            ImGui::TableSetColumnIndex(2);
            ImGui::Text("%u", from[station]);
            ImGui::TableSetColumnIndex(3);
            ImGui::Text("%u", to[station]);
        }
        ImGui::EndTable();
    }
}

}  // namespace mechapunk
