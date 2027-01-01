// REQ-343
// The page of a car of a metro train: what the train does and where it stops
// next, who drives it and who rides in the car. The facts come from TrainLists.

#include "InspectorInternal.hpp"

#include <cmath>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <vector>

#include <imgui.h>

#include "Links.hpp"
#include "RouteWalks.hpp"
#include "TrainLists.hpp"
#include "UiTheme.hpp"

namespace mechapunk {
namespace {

const char* DoingText(TrainDoing doing) {
    switch (doing) {
        case TrainDoing::InDepot:       return "In its depot";
        case TrainDoing::LeavingDepot:  return "Leaving its depot";
        case TrainDoing::EnteringDepot: return "Going into its depot";
        case TrainDoing::AtStation:     return "Standing at";
        case TrainDoing::Running:       return "Running";
        case TrainDoing::Turning:       return "Turning round";
    }
    return "";
}

}  // namespace

std::optional<InspectorRequest> DrawTrainCar(const TrainCar& car, const WorldFrame& frame, const CityView& city) {
    std::optional<InspectorRequest> result;
    const auto follow = [&](const std::optional<InspectorRequest>& link) {
        if (link) {
            result = link;
        }
    };
    // The minute of the picture, so that the page says what is seen.
    const double now = city.DrawnTick();
    const std::optional<TrainFacts> facts = TrainFactsOf(city.City(), city.Transit(), car, now);
    if (!facts) {
        ImGui::TextDisabled("This train is no more.");
        return result;
    }
    Title(CarName(car));
    follow(LineLink(car.line, "Runs on "));
    ImGui::TextUnformatted(DoingText(facts->doing));
    if (facts->station) {
        ImGui::SameLine();
        follow(StationLink(city, *facts->station, ""));
    }
    if (facts->next) {
        ImGui::TextUnformatted("Next stop:");
        ImGui::SameLine();
        follow(StationLink(city, facts->next->station, ""));
        ImGui::SameLine();
        ImGui::Text("at %s", Clock(static_cast<sim::Tick>(std::floor(facts->next->arrives))).c_str());
    }
    ImGui::TextUnformatted(facts->frontCar == car.car ? "The front car;" : "The rear car;");
    ImGui::SameLine();
    const TrainCar other{.line = car.line, .train = car.train, .car = 1 - car.car};
    follow(TrainLink(other, std::format("the other is car {}", other.car + 1)));
    if (ImGui::SmallButton("Look at")) {
        result = InspectorRequest{.selection = SelectionOf(car), .jumpToTrain = car};
    }
    ImGui::SetItemTooltip("Move the camera to this car and ride along until you move it");

    const auto robot = [&](sim::EntityId id) {
        follow(RobotLink(std::format("{}##rider{}", Name(frame, id), id.value), ShowRobot(frame, city, id)));
    };
    theme::Section("Driver");
    if (const sim::EntityId driver = city.DriverOf(car, frame); driver.IsValid()) {
        robot(driver);
    } else {
        ImGui::TextDisabled("nobody in the cab");
    }

    const std::vector<Rider> riders = RidersOf(frame.robots, city.City(), city.Transit(), car, now);
    theme::Section("Riders");
    ImGui::Text("%zu in this car", riders.size());
    // In order of place: the seats come first, and those at the doors last.
    std::string heading;
    for (const Rider& rider : riders) {
        const std::string group = !rider.settled                           ? "Getting on or off"
                                  : rider.place < route_detail::kDrawnSeats ? "Seated"
                                                                            : "Standing";
        if (heading != group) {
            heading = group;
            ImGui::TextDisabled("%s", heading.c_str());
        }
        robot(rider.robot);
    }
    return result;
}

}  // namespace mechapunk
