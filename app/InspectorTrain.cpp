// REQ-343
// The page of a train's car. Of a metro car: what the train does and where it
// stops next, who drives it and who rides in the car. Of an intercity car
// (REQ-344): when the train comes and goes, and the newcomers in the car. The
// facts come from TrainLists.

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
#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/Intercity.hpp"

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

std::string DoingText(const IntercityFacts& facts) {
    const char* platform = facts.platform == 0 ? "east" : "west";
    switch (facts.doing) {
        case IntercityDoing::Expected: return std::format("Comes at {}", sim::FormatClock(facts.arrives));
        case IntercityDoing::Arriving:
            return std::format("Coming in, at the {} platform at {}", platform, sim::FormatClock(facts.arrives));
        case IntercityDoing::Standing:
            return std::format("Standing at the {} platform until {}", platform, sim::FormatClock(facts.leaves));
        case IntercityDoing::Leaving: return "Leaving the city";
        case IntercityDoing::Gone:    return std::format("Left at {}", sim::FormatClock(facts.leaves));
    }
    return "";
}

// REQ-344
std::optional<InspectorRequest> DrawIntercityCar(const TrainCar& car, const WorldFrame& frame, const CityView& city,
                                                 bool& cameraLocked) {
    std::optional<InspectorRequest> result;
    const auto follow = [&](const std::optional<InspectorRequest>& link) {
        if (link) {
            result = link;
        }
    };
    const double now = city.DrawnTick();
    const auto& line = city.City().intercity;
    const auto facts = line ? IntercityFactsOf(*line, frame.settings.intercity, car.train,
                                               std::fmod(now, static_cast<double>(sim::kMinutesPerDay)))
                            : std::nullopt;
    if (!facts) {
        ImGui::TextDisabled("This train is no more.");
        return result;
    }
    Title(CarName(car));
    follow(BuildingLink(city, city.City().centre->station, "Runs to "));
    if (DrawCameraRows(city, cameraLocked)) {
        result = InspectorRequest{.selection = SelectionOf(car), .jumpToTrain = car};
    }
    ImGui::TextUnformatted(DoingText(*facts).c_str());
    ImGui::TextUnformatted("Cars, from the buffers:");
    for (std::uint32_t number = 0; number < sim::kIntercitySeats.size(); ++number) {
        ImGui::SameLine();
        if (number == car.car) {
            ImGui::Text("%u", number + 1);
        } else {
            follow(TrainLink({.line = car.line, .train = car.train, .car = number}, std::to_string(number + 1)));
        }
    }
    theme::Section("Newcomers");
    if (facts->doing == IntercityDoing::Leaving || facts->doing == IntercityDoing::Gone) {
        ImGui::TextDisabled("all got off");
        return result;
    }
    static const std::vector<NewcomerFrame> kNobody;
    // Robots get off the train that stands, and no other.
    static const std::vector<RobotFrame> kNoRobots;
    const std::vector<Rider> riders =
        NewcomersIn(frame.expected ? *frame.expected : kNobody,
                    facts->doing == IntercityDoing::Standing ? frame.robots : kNoRobots, car, now);
    ImGui::Text("%d seated in this car", static_cast<int>(std::ranges::count_if(riders, &Rider::settled)));
    std::string heading;
    for (const Rider& rider : riders) {
        const std::string group = rider.settled ? "Seated" : "On their way out of it";
        if (heading != group) {
            heading = group;
            ImGui::TextDisabled("%s", heading.c_str());
        }
        const std::string name = Name(frame, rider.robot);
        if (rider.settled) {
            ImGui::TextUnformatted(name.c_str());  // Has no page before it is in the city.
        } else {
            follow(RobotLink(name, ShowRobot(frame, city, rider.robot)));
        }
    }
    return result;
}

}  // namespace

// REQ-344
std::optional<InspectorRequest> DrawStationTrains(const WorldFrame& frame, const CityView& city) {
    std::optional<InspectorRequest> result;
    const auto& line = city.City().intercity;
    if (!line) {
        return result;
    }
    theme::Section("Trains today");
    const double minute = std::fmod(city.DrawnTick(), static_cast<double>(sim::kMinutesPerDay));
    for (std::uint32_t train = 0;; ++train) {
        const auto facts = IntercityFactsOf(*line, frame.settings.intercity, train, minute);
        if (!facts) {
            return result;
        }
        if (auto link = TrainLink({.line = kIntercityLine, .train = train}, std::format("Train {}", train + 1))) {
            result = link;
        }
        ImGui::SameLine();
        ImGui::TextDisabled("%s", DoingText(*facts).c_str());
    }
}

std::optional<InspectorRequest> DrawTrainCar(const TrainCar& car, const WorldFrame& frame, const CityView& city,
                                             bool& cameraLocked) {
    if (IsIntercity(car)) {
        return DrawIntercityCar(car, frame, city, cameraLocked);
    }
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
    if (DrawCameraRows(city, cameraLocked)) {
        result = InspectorRequest{.selection = SelectionOf(car), .jumpToTrain = car};
    }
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
