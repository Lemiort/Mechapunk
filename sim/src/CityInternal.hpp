#pragma once

// What City.cpp and CityBuildings.cpp share while generating a city: the
// kinds of workplace, the placement helpers and the two building makers.

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "CityWorkplaceTypes.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Land.hpp"

namespace mechapunk::sim::city_build {

// An intersection in the given columns with a free corner, if one can be
// found in a few tries; its corner is then taken.
NodeId RandomNodeInColumns(const CityParams& params, Pcg32& random,
                           std::uint32_t firstColumn, std::uint32_t lastColumn,
                           std::vector<std::uint32_t>& buildingsAt);

// How close an intersection is to the middle of the grid: 1 at the middle,
// 0 at the corners.
double Centrality(NodeId node, std::uint32_t gridSize);

// How much a city of `residents` rises in the middle: 0 for a town, 1 for a
// big city.
double Urbanity(std::uint32_t residents);

// A whole number between `edge` and `central` by centrality.
std::uint32_t Lerp(std::uint32_t edge, std::uint32_t central, double centrality);

// A cinema or a theater on a lot of its own (task S8c); `kind` is
// RoomKind::Cinema or RoomKind::Theater. The building stands on the street
// edge `FindFrontage` finds near its entrance (task X, step X4); the lot is
// re-picked on a node when no frontage fits there.
Building MakeVenueBuilding(const CityParams& params, Pcg32& random,
                           const City& city, LandMap& land,
                           std::vector<std::uint32_t>& buildingsAt,
                           EntityIdAllocator& ids, RoomKind kind,
                           std::uint32_t number);

Building MakeHabitat(const CityParams& params, Pcg32& random, const City& city,
                     LandMap& land,
                     std::vector<std::uint32_t>& buildingsAt,
                     EntityIdAllocator& ids, std::uint32_t number,
                     std::uint32_t& storeRotation, bool dormitory);

Building MakeWorkplace(const CityParams& params, Pcg32& random, const City& city,
                       LandMap& land,
                       std::vector<std::uint32_t>& buildingsAt,
                       EntityIdAllocator& ids,
                       std::array<std::uint32_t, kWorkplaceTypes.size()>& counts);

// The name of the station with this index: the list of names, then the list again
// numbered, as generation has always named them; a town names new stations the same way.
std::string StationName(std::uint32_t number);

// The seed town's two buildings (task K): a dormitory of
// `city.seedDormFloors` floors with a charging bay and a diner on its ground
// floor, and a workshop of `city.seedWorkspaces` workspaces. Each takes a
// corner at the given node and stands on the street edge `FindFrontage`
// finds near it (task X, step X4).
Building MakeSeedDormitory(const CityParams& params, Pcg32& random,
                           const City& city, LandMap& land,
                           std::vector<std::uint32_t>& buildingsAt,
                           EntityIdAllocator& ids, NodeId node);

Building MakeSeedWorkshop(const CityParams& params, Pcg32& random,
                          const City& city, LandMap& land,
                          std::vector<std::uint32_t>& buildingsAt,
                          EntityIdAllocator& ids, NodeId node);

}  // namespace mechapunk::sim::city_build
