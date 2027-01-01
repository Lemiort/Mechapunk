#pragma once

// Helpers shared by Inspector*.cpp files, declared inline to keep each file
// small. Never include this header from outside the app/ directory.

#include <cstdint>
#include <format>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <imgui.h>

#include "CityView.hpp"
#include "Inspector.hpp"
#include "mechapunk/sim/Careers.hpp"
#include "mechapunk/sim/GameTime.hpp"
#include "SimulationHost.hpp"
#include "Speed.hpp"
#include "UiTheme.hpp"

namespace mechapunk {

// Floor number as text.
inline std::string FloorName(std::uint32_t floor) {
    return floor == 0 ? "ground floor" : std::format("floor {}", floor);
}

// Room kind as display text.
inline std::string KindLabel(sim::RoomKind kind) {
    if (const sim::VenueRules* rules = sim::FindVenueRules(kind)) {
        return std::string{rules->label};
    }
    switch (kind) {
        case sim::RoomKind::Apartment:     return "apartment";
        case sim::RoomKind::VacantStore:   return "empty unit, to let";
        case sim::RoomKind::PoliceStation: return "police station";
        case sim::RoomKind::CrewRoom:      return "metro crew room";
        case sim::RoomKind::CivicOffice:   return "city office";
        case sim::RoomKind::StationHall:   return "station hall";
        case sim::RoomKind::Square:        return "square";
        case sim::RoomKind::CourierDepot:  return "courier depot";
        default:                           return "workspace";
    }
}

// Clock time from a Tick value.
inline std::string Clock(sim::Tick tick) {
    return sim::FormatClock(sim::MinuteOfDay(tick));
}

// Robot name, or "unknown robot" if not found in the frame's directory.
inline std::string Name(const WorldFrame& frame, sim::EntityId robot) {
    const RobotInfo* info = SimulationHost::FindRobotInfo(frame, robot);
    return info != nullptr ? info->name : "unknown robot";
}

// Robots in each room right now, sorted by id.
inline std::map<std::uint64_t, std::vector<const RobotFrame*>> Occupy(
    const WorldFrame& frame) {
    std::map<std::uint64_t, std::vector<const RobotFrame*>> occupants;
    for (const auto& robot : frame.robots) {
        if (robot.activity != sim::RobotActivity::Walking) {
            occupants[robot.location.value].push_back(&robot);
        }
    }
    return occupants;
}

// Section title styled.
inline void Title(const std::string& text) {
    ImGui::PushStyleColor(ImGuiCol_Text, theme::kTitle);
    ImGui::TextUnformatted(text.c_str());
    ImGui::PopStyleColor();
}

// The first rows under the title of whatever moves, a robot or a train's car:
// where the camera goes and how fast it is. True when the camera is to go
// there once.
// REQ-345, REQ-346
[[nodiscard]] inline bool DrawCameraRows(const CityView& city, bool& cameraLocked) {
    const bool lookAt = ImGui::SmallButton("Look at");
    ImGui::SetItemTooltip("Move the camera here once");
    ImGui::SameLine();
    ImGui::Checkbox("Lock camera (F)", &cameraLocked);
    ImGui::SetItemTooltip("Keep the camera here, wherever this goes, until you move the camera");
    ImGui::Text("Speed: %s", SpeedText(city.SelectedSpeed()).c_str());
    return lookAt;
}

// Two-column table row helper for ImGui tables with 2 columns.
inline void Row(const char* label, const std::string& value) {
    ImGui::TableNextRow();
    ImGui::TableSetColumnIndex(0);
    ImGui::TextUnformatted(label);
    ImGui::TableSetColumnIndex(1);
    ImGui::TextUnformatted(value.c_str());
}

// Format a sector name as plain text (wraps string_view into std::string).
inline std::string SectorLabel(sim::Sector sector) {
    return std::string{sim::SectorName(sector)};
}

// The organization's page in the inspector, in InspectorOrganization.cpp.
[[nodiscard]] std::optional<InspectorRequest> DrawOrganization(
    const Selection& selection, const WorldFrame& frame, const CityView& city);

// What goes on at the central square, for its pages, in InspectorSquare.cpp.
// REQ-313
[[nodiscard]] std::optional<InspectorRequest> DrawSquareLife(const WorldFrame& frame, const CityView& city);

// The goods at `place`, a room or a robot's hands, in InspectorGoods.cpp;
// nothing when there are none. No heading without a `title`. The link clicked, to a maker.
// REQ-322
[[nodiscard]] std::optional<InspectorRequest> DrawGoods(const WorldFrame& frame, const CityView& city, sim::EntityId place,
                                                        const char* title);
// What a courier on its shift has in its backpack, and how full it is.
// REQ-328
[[nodiscard]] std::optional<InspectorRequest> DrawBackpack(const WorldFrame& frame, const CityView& city, sim::EntityId courier);
// The page of a box of goods in the open building. REQ-357
[[nodiscard]] std::optional<InspectorRequest> DrawBox(const BoxId& box, const WorldFrame& frame, const CityView& city);
// What a foundry's, assembly line's or factory's room is making, on its page.
// REQ-324
void DrawMaker(const WorldFrame& frame, const sim::Room& room);
// What customs sells and for how much, on its page.
// REQ-323
void DrawCustoms(const WorldFrame& frame);
// The deliveries of a room, a depot's couriers or a robot: what, between which
// rooms and who carries it. The link clicked.
// REQ-325
[[nodiscard]] std::optional<InspectorRequest> DrawDeliveries(const WorldFrame& frame, const CityView& city, sim::EntityId place);

// The gang's page in the inspector, in InspectorGang.cpp.
[[nodiscard]] std::optional<InspectorRequest> DrawGangPage(
    const Selection& selection, const WorldFrame& frame, const CityView& city);

// The construction project's page in the inspector, in InspectorProject.cpp:
// `selection.project` is the building the project raises (see sim::Project).
// A metro line's page and a station's page (InspectorLine.cpp, task N, N9).
[[nodiscard]] std::optional<InspectorRequest> DrawLine(const Selection& selection,
                                                       const CityView& city);
// The page of a car of a metro or intercity train, and the day's trains on the
// central station's page, in InspectorTrain.cpp.
// REQ-343, REQ-344
[[nodiscard]] std::optional<InspectorRequest> DrawTrainCar(const TrainCar& car, const WorldFrame& frame,
                                                           const CityView& city, bool& cameraLocked);
[[nodiscard]] std::optional<InspectorRequest> DrawStationTrains(const WorldFrame& frame, const CityView& city);
[[nodiscard]] std::optional<InspectorRequest> DrawStation(const Selection& selection,
                                                          const CityView& city);
[[nodiscard]] std::optional<InspectorRequest> DrawProject(
    const Selection& selection, const WorldFrame& frame, const CityView& city);

// The robot's page in the inspector, in InspectorRobot.cpp: what it is doing
// now, its needs, wear, money and gang, its home and work, the site it may be
// building, the people it knows and what it remembers. `cameraLocked` is
// what the page's "Lock camera (F)" checkbox writes.
[[nodiscard]] std::optional<InspectorRequest> DrawRobot(
    const RobotFrame& robot, const WorldFrame& frame, const CityView& city,
    const SimulationHost& host, bool& cameraLocked);

// The "History" section of the robot page, in InspectorHistory.cpp: the
// chronicle entries naming this robot, newest first, every entity in one a
// link. Takes the page's request by pointer, as the Chronicle tab does, so a
// click in the section can move the inspector.
void DrawRobotHistory(const RobotFrame& robot, const WorldFrame& frame,
                      const CityView& city,
                      std::optional<InspectorRequest>* request);

// The "What happened here" section of the room page, in InspectorChronicle.cpp:
// the chronicle entries whose room is `room`, newest first, each robot in one
// a link (a scrapped one its remembered name). Takes the page's request by
// pointer, as the robot page's History section does.
void DrawRoomChronicle(const WorldFrame& frame, const CityView& city,
                       sim::EntityId room,
                       std::optional<InspectorRequest>* request);

// The "What happened here" section of the building page, in InspectorChronicle.cpp:
// the chronicle entries in any of `building`'s rooms, newest first, each row
// also linking the room it happened in.
void DrawBuildingChronicle(const WorldFrame& frame, const CityView& city,
                           sim::EntityId building,
                           std::optional<InspectorRequest>* request);

// The "History" section of the organization page, in InspectorChronicle.cpp:
// the chronicle entries in a room this organization owns or naming one of the
// robots that work for it today, newest first, each row also linking the room
// it happened in. Takes the page's request by pointer, as the other history
// sections do.
void DrawOrganizationHistory(const WorldFrame& frame, const CityView& city,
                             sim::EntityId organization,
                             std::optional<InspectorRequest>* request);

}  // namespace mechapunk
