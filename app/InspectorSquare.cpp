// REQ-313
// What goes on at the central square, on the page of its building and of its
// room: how many are there, and who plays, until when and for what tips.

#include <algorithm>
#include <cstddef>
#include <optional>

#include <imgui.h>

#include "InspectorInternal.hpp"
#include "Links.hpp"

namespace mechapunk {

std::optional<InspectorRequest> DrawSquareLife(const WorldFrame& frame, const CityView& city) {
    const sim::City& map = city.City();
    const sim::Building* square = map.centre ? map.FindBuilding(map.centre->square) : nullptr;
    if (square == nullptr) {
        return std::nullopt;
    }
    std::optional<InspectorRequest> result;
    const sim::EntityId place = square->rooms.front().id;
    const std::ptrdiff_t visitors = std::ranges::count_if(frame.robots, [&](const RobotFrame& robot) {
        return robot.location == place && robot.activity != sim::RobotActivity::Walking;
    });
    ImGui::Text("%d visitors now%s", static_cast<int>(visitors), frame.rain > 0 ? ", few of them in the rain" : "");
    if (!frame.performance) {
        ImGui::TextDisabled("Nobody plays. Music may start %s-%s, when it is dry",
                            sim::FormatClock(static_cast<std::uint32_t>(frame.settings.square.performFromMinute)).c_str(),
                            sim::FormatClock(static_cast<std::uint32_t>(frame.settings.square.performToMinute)).c_str());
        return result;
    }
    const sim::Performance& music = *frame.performance;
    ImGui::TextUnformatted("Playing music:");
    ImGui::SameLine();
    if (auto link = RobotLink(Name(frame, music.performer), ShowRobot(frame, city, music.performer))) {
        result = link;
    }
    ImGui::TextDisabled("%s-%s, %lld cr in tips so far", Clock(music.startedAt).c_str(), Clock(music.endsAt).c_str(),
                        static_cast<long long>(music.tips));
    return result;
}

}  // namespace mechapunk
