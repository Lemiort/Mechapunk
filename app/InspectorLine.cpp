// REQ-077
// The metro's pages (task N, step N9): a line, with its stations in order,
// level, length, curves, the lines it shares track with, trains, round trip,
// headway and depot; and a station, with its platforms and the lines that
// stop there. The rows come from LineLists.

#include "InspectorInternal.hpp"

#include <cmath>
#include <array>
#include <cstdint>
#include <format>
#include <optional>
#include <string>

#include <imgui.h>

#include "LineLists.hpp"
#include "Links.hpp"
#include "UiTheme.hpp"

namespace mechapunk {

std::optional<InspectorRequest> DrawLine(const Selection& selection, const CityView& city) {
    std::optional<InspectorRequest> result;
    const auto follow = [&](const std::optional<InspectorRequest>& link) {
        if (link) {
            result = link;
        }
    };
    const sim::City& map = city.City();
    if (selection.line >= map.lines.size()) {
        ImGui::TextDisabled("This line is no more.");
        return result;
    }
    const LineFacts facts = FactsOf(map, city.Transit(), selection.line);
    Title(LineName(selection.line));
    if (ImGui::BeginTable("line", 2)) {
        Row("Level", facts.level == 0 ? "8 m, east-west sections (north-south at 14 m)"
                                      : "14 m, north-south sections (east-west at 8 m)");
        Row("Length", std::format("{:.2f} km", facts.lengthKm));
        Row("Curves", std::to_string(facts.curves));
        Row("Trains", std::to_string(facts.trains));
        Row("Round trip", std::format("{:.1f} min", facts.roundTripMinutes));
        Row("A train every", std::format("{:.1f} min", facts.headwayMinutes));
        ImGui::EndTable();
    }
    ImGui::TextUnformatted("Depot:");
    ImGui::SameLine();
    if (facts.depot.IsValid()) {
        follow(BuildingLink(city, facts.depot, ""));
    } else {
        ImGui::TextDisabled("none yet");
    }
    if (!facts.sharesWith.empty()) {
        ImGui::TextUnformatted("Shares track with");
        for (const std::uint32_t other : facts.sharesWith) {
            ImGui::SameLine();
            follow(LineLink(other, ""));
        }
    }
    theme::Section("Trains");
    for (std::uint32_t train = 0; train < facts.trains; ++train) {
        const TrainCar car{.line = selection.line, .train = train};
        follow(TrainLink(car, std::format("Train {}", train + 1)));
        ImGui::SameLine();
        if (ImGui::SmallButton(std::format("Look at##train{}", train).c_str())) {
            result = InspectorRequest{.selection = selection,
                                      .jumpToTrain = car};
        }
        ImGui::SetItemTooltip("Move the camera to this train and ride along until you move it");
    }
    theme::Section("Stations");
    for (std::size_t index = 0; index < facts.stations.size(); ++index) {
        ImGui::Text("%zu.", index + 1);
        ImGui::SameLine();
        follow(StationLink(city, facts.stations[index], ""));
        ImGui::SameLine();
        if (ImGui::SmallButton(std::format("Look at##station{}", index).c_str())) {
            result = InspectorRequest{.selection = selection, .jumpToStation = facts.stations[index]};
        }
    }
    return result;
}

std::optional<InspectorRequest> DrawStation(const Selection& selection, const CityView& city) {
    std::optional<InspectorRequest> result;
    const auto follow = [&](const std::optional<InspectorRequest>& link) {
        if (link) {
            result = link;
        }
    };
    const sim::City& map = city.City();
    if (selection.station >= map.stations.size()) {
        ImGui::TextDisabled("This station is no more.");
        return result;
    }
    Title(std::format("{} station", map.stations[selection.station].name));
    if (ImGui::SmallButton("Look at")) {
        result = InspectorRequest{.selection = selection, .jumpToStation = selection.station};
    }
    ImGui::SetItemTooltip("Move the camera to the station's platforms");
    const auto lines = LinesAt(map, selection.station);
    if (lines.empty()) {
        ImGui::TextDisabled("No line stops here yet: its track waits to be laid.");
    } else {
        ImGui::TextUnformatted("Lines:");
        for (const std::uint32_t line : lines) {
            ImGui::SameLine();
            follow(LineLink(line, ""));
        }
    }
    theme::Section("Platforms");
    for (const PlatformRow& row : PlatformsAt(map, selection.station)) {
        ImGui::Text("Platform %u, %.0f m %s,", row.platform, std::abs(row.deckMeters),
                    row.deckMeters < 0.0 ? "underground" : "up");
        ImGui::SameLine();
        if (row.line == kNoLine) {
            ImGui::TextDisabled("no line");
        } else {
            follow(LineLink(row.line, ""));
        }
    }
    return result;
}

}  // namespace mechapunk
