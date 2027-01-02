#pragma once

// What City.cpp and CityBuildings.cpp share while generating a city: the
// kinds of workplace, the placement helpers and the two building makers.

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "CityWorkplaceTypes.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Land.hpp"

namespace mechapunk::sim::city_build {

// An intersection in the given columns. A node is full for generation when
// `FindFrontage` finds no room for the lot on it (task X, step X7c2), so this
// only draws the node; the caller decides whether it stands.
NodeId RandomNodeInColumns(const CityParams& params, Pcg32& random,
                           std::uint32_t firstColumn, std::uint32_t lastColumn);

// Gives an empty `city` its nodes, its stations and its streets on a grid of
// `params.gridSize`: the gaps between the streets are the first draws of a city,
// the streets left out the next.
void LayGrid(City& city, const CityParams& params, Pcg32& random);

// Where a building of the seed town stands: in the middle of its side of the
// square, or near `node` with its entrance there when the lot does not fit.
// REQ-302
std::optional<Frontage> SeedFrontage(const City& city, const LandMap& land, SquareSide side,
                                     NodeId node, std::uint32_t width, std::uint32_t depth);

// Thrown by a `Make*` whose building finds no land: `kPicksPerBuilding`
// corners were picked and no frontage near any of them fits its lot.
// `GenerateCity` catches it and grows the city (task X, step X8c3).
// REQ-171
struct OutOfLand {};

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
                           EntityIdAllocator& ids, RoomKind kind,
                           std::uint32_t number);

Building MakeHabitat(const CityParams& params, Pcg32& random, const City& city,
                     LandMap& land,
                     EntityIdAllocator& ids, std::uint32_t number,
                     std::uint32_t& storeRotation, bool dormitory);

// The warehouses a city of this size can feed, of the sizes that pay: none in
// a small one.
// REQ-330
std::vector<Building> MakeWarehouses(const CityParams& params, Pcg32& random, const City& city, LandMap& land, EntityIdAllocator& ids);

// A workplace of a random type, or of `style`'s: warehouses stand where they pay
// (REQ-330) and hospitals as the robots need beds (REQ-369), so neither is drawn.
Building MakeWorkplace(const CityParams& params, Pcg32& random, const City& city,
                       LandMap& land,
                       EntityIdAllocator& ids,
                       std::array<std::uint32_t, kWorkplaceTypes.size()>& counts,
                       std::optional<BuildingStyle> style = {});

// The name of the station with this index: the list of names, then the list again
// numbered, as generation has always named them; a town names new stations the same way.
std::string StationName(std::uint32_t number);

// The seed town's two buildings (task K): a dormitory of
// `city.seedDormFloors` floors with a charging bay and a diner on its ground
// floor, and a workshop of `city.seedWorkspaces` workspaces. Each stands at
// the given node and takes a frontage only when `EntranceOf` puts its nearer
// end on that node (task X, decision 5).
Building MakeSeedDormitory(const CityParams& params, Pcg32& random,
                           const City& city, LandMap& land,
                           EntityIdAllocator& ids, NodeId node);

Building MakeSeedWorkshop(const CityParams& params, Pcg32& random,
                          const City& city, LandMap& land,
                          EntityIdAllocator& ids, NodeId node);

// The seed town's hospital, near the square: a small ward of each kind and the
// laboratories, the other wards empty until the town needs them.
// REQ-369
Building MakeSeedHospital(const CityParams& params, const City& city, LandMap& land, EntityIdAllocator& ids, NodeId node);

}  // namespace mechapunk::sim::city_build
