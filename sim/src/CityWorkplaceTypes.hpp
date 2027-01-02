#pragma once

// The workplace kinds generation draws from, with the lab style of a venue.

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

#include "mechapunk/sim/City.hpp"

namespace mechapunk::sim::city_build {

// The style a venue workplace stands in and the floors the lab's rules give
// it (task S8b): the type and the style are one thing, so `StyleOf` is not
// asked and the height search stays inside the range.
struct VenueLook {
    BuildingStyle style;
    std::uint32_t minFloors;
    std::uint32_t maxFloors;
};

struct WorkplaceType {
    std::string_view name;
    std::string_view workspace;
    Shift shift;
    std::optional<VenueLook> venue{};
};

// Shift times in minutes of the day; wages in credits per shift.
inline constexpr std::array kWorkplaceTypes{
    WorkplaceType{.name = "Foundry",
                  .workspace = "Smelting Bay",
                  .shift = {.startMinute = 6 * 60, .lengthMinutes = 600,
                            .wage = 130, .handsNeeded = 2}},
    WorkplaceType{.name = "Assembly Line",
                  .workspace = "Assembly Cell",
                  .shift = {.startMinute = 7 * 60, .lengthMinutes = 480,
                            .wage = 100, .handsNeeded = 2}},
    WorkplaceType{.name = "Service Depot",
                  .workspace = "Service Bay",
                  .shift = {.startMinute = 8 * 60, .lengthMinutes = 600,
                            .wage = 110, .handsNeeded = 2}},
    WorkplaceType{.name = "Corp Tower",
                  .workspace = "Office Floor",
                  .shift = {.startMinute = 9 * 60, .lengthMinutes = 540,
                            .wage = 150, .handsNeeded = 1}},
    WorkplaceType{.name = "Noodle Bar",
                  .workspace = "Kitchen",
                  .shift = {.startMinute = 14 * 60, .lengthMinutes = 480,
                            .wage = 90, .handsNeeded = 2}},
    WorkplaceType{.name = "Data Farm",
                  .workspace = "Server Hall",
                  .shift = {.startMinute = 22 * 60, .lengthMinutes = 480,
                            .wage = 120, .handsNeeded = 1}},
    // The venue workplaces (task S8b), each in the lab's style of its own.
    // REQ-148
    WorkplaceType{"Mall", "Sales Floor", {10 * 60, 600, 95, 2}, VenueLook{BuildingStyle::Mall, 2, 4}},
    WorkplaceType{"Mini-Market", "Counter", {6 * 60, 900, 85, 1},
                  VenueLook{BuildingStyle::MiniMarket, 1, 2}},
    WorkplaceType{"Precinct", "Duty Floor", {20 * 60, 600, 115, 2},
                  VenueLook{BuildingStyle::PoliceStation, 3, 3}},
    WorkplaceType{"Hospital", "Laboratory", {6 * 60, 720, 140, 1}, VenueLook{BuildingStyle::Hospital, 4, 12}},
    WorkplaceType{"Warehouse", "Pallet Racks", {7 * 60, 540, 95, 2},
                  VenueLook{BuildingStyle::Warehouse, 2, 3}},
    WorkplaceType{"Factory", "Production Line", {6 * 60, 540, 105, 2},
                  VenueLook{BuildingStyle::Factory, 2, 4}},
};

}  // namespace mechapunk::sim::city_build
