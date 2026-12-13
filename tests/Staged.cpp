// Staged worlds for tests. See Staged.hpp.

#include "Staged.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <utility>

#include "mechapunk/sim/Gangs.hpp"
#include "mechapunk/sim/Land.hpp"
#include "mechapunk/sim/architect/BuildingPlan.hpp"

namespace staged {
namespace {

// The street: a node every 200 m along x; each edge holds a lot on either
// side at 11 m from its west node, so the lots never meet a street end.
constexpr std::int32_t kBlock = 200;
constexpr std::uint32_t kLotOffset = 11;

// Two lots per street edge, one each side.
constexpr std::uint32_t kLotsPerEdge = 2;

}  // namespace

Stage::Stage(std::uint64_t seed, sim::Tick tick, sim::SimSettings settings) {
    state_.seed = seed;
    state_.tick = tick;
    state_.settings = std::move(settings);
    state_.random = sim::Pcg32::FromSeed(seed, 3);
    state_.weather = sim::StartingWeather(seed, tick);
    // Two nodes to begin with; `AddBuilding` adds a node per edge it fills.
    state_.city.nodes.push_back({.id = sim::NodeId{0}, .x = 0, .z = 0});
}

sim::EntityId Stage::AddBuilding(sim::BuildingKind kind, sim::Room room) {
    const std::uint32_t edge = lots_ / kLotsPerEdge;
    const std::int32_t side = lots_ % kLotsPerEdge == 0 ? 1 : -1;
    ++lots_;
    while (state_.city.edges.size() <= edge) {
        const auto from = static_cast<std::uint32_t>(state_.city.nodes.size() - 1);
        state_.city.nodes.push_back({.id = sim::NodeId{from + 1},
                                     .x = static_cast<std::int32_t>(from + 1) * kBlock,
                                     .z = 0});
        state_.city.edges.push_back({.from = sim::NodeId{from},
                                     .to = sim::NodeId{from + 1},
                                     .lengthMeters = static_cast<std::uint32_t>(kBlock)});
    }
    const sim::CityEdge& street = state_.city.edges.at(edge);
    sim::Building building{.id = state_.ids.Allocate(),
                           .name = room.name + " Building",
                           .kind = kind,
                           .entrance = street.from,
                           .floors = 1,
                           .style = sim::BuildingStyle::Slab};
    if (kind == sim::BuildingKind::Workplace) {
        building.shift = {.startMinute = 9 * 60, .lengthMinutes = 8 * 60, .wage = 100,
                          .handsNeeded = 1};
    }
    // The least lot the style's rules allow, as validation reads them.
    const mechapunk::StyleRules& rules = mechapunk::RulesOf(mechapunk::PlanStyleOf(building));
    building.lotWidth = static_cast<std::uint32_t>(rules.minWidth);
    building.lotDepth = static_cast<std::uint32_t>(rules.minDepth);
    building.frontage = {.from = street.from, .to = street.to, .side = side,
                         .offset = kLotOffset};
    room.id = state_.ids.Allocate();
    room.floor = 0;
    building.rooms.push_back(std::move(room));
    const sim::EntityId id = building.rooms.back().id;
    state_.city.buildings.push_back(std::move(building));
    return id;
}

void Stage::Skip(std::uint32_t edges) {
    lots_ = (((lots_ + kLotsPerEdge - 1) / kLotsPerEdge) + edges) * kLotsPerEdge;
}

sim::Robot& Stage::RobotOf(sim::EntityId robot) {
    const auto found = std::ranges::find(state_.robots, robot, &sim::Robot::id);
    EXPECT_NE(found, state_.robots.end()) << "no robot " << robot.value << " on the stage";
    return *found;
}

sim::Building* Stage::BuildingOf(sim::EntityId room) {
    for (sim::Building& building : state_.city.buildings) {
        for (const sim::Room& each : building.rooms) {
            if (each.id == room) {
                return &building;
            }
        }
    }
    return nullptr;
}

sim::EntityId Stage::Home(std::uint32_t beds, sim::ApartmentClass kind, std::uint32_t rent) {
    if (rent == 0) {
        rent = static_cast<std::uint32_t>(kind == sim::ApartmentClass::Dorm
                                              ? state_.settings.city.dormRent
                                              : state_.settings.city.maxBaseRent);
    }
    return AddBuilding(sim::BuildingKind::Habitat,
                       {.name = "Home " + std::to_string(lots_ + 1),
                        .kind = sim::RoomKind::Apartment,
                        .capacity = beds,
                        .rent = rent,
                        .apartmentClass = kind});
}

sim::EntityId Stage::Venue(sim::RoomKind kind, std::uint32_t guests) {
    return AddBuilding(sim::BuildingKind::Workplace,
                       {.name = "Venue " + std::to_string(lots_ + 1), .kind = kind,
                        .capacity = guests});
}

sim::EntityId Stage::Workspace(std::uint32_t workers) {
    return AddBuilding(sim::BuildingKind::Workplace,
                       {.name = "Office " + std::to_string(lots_ + 1),
                        .kind = sim::RoomKind::Workspace,
                        .capacity = workers});
}

sim::EntityId Stage::PoliceStation(std::uint32_t officers) {
    return AddBuilding(sim::BuildingKind::Workplace,
                       {.name = "Police Station " + std::to_string(lots_ + 1),
                        .kind = sim::RoomKind::PoliceStation,
                        .capacity = officers});
}

sim::EntityId Stage::AddRoom(sim::EntityId neighbour, sim::Room room) {
    sim::Building* building = BuildingOf(neighbour);
    EXPECT_NE(building, nullptr) << "no room " << neighbour.value << " on the stage";
    if (building == nullptr) {
        return {};
    }
    room.id = state_.ids.Allocate();
    building->floors = std::max(building->floors, room.floor + 1);
    building->rooms.push_back(std::move(room));
    return building->rooms.back().id;
}

sim::EntityId Stage::Gang(std::string name, sim::EntityId turfHome) {
    sim::Gang gang{.id = state_.ids.Allocate(), .name = std::move(name)};
    if (turfHome.IsValid()) {
        const sim::Building* turf = BuildingOf(turfHome);
        EXPECT_NE(turf, nullptr) << "the turf names no room of the stage";
        gang.turf = turf != nullptr ? turf->id : sim::EntityId{};
    }
    state_.gangs.push_back(std::move(gang));
    return state_.gangs.back().id;
}

void Stage::Relate(sim::EntityId a, sim::EntityId b, sim::Stance stance) {
    for (sim::Gang& gang : state_.gangs) {
        const sim::EntityId other = gang.id == a ? b : gang.id == b ? a : sim::EntityId{};
        if (!other.IsValid()) {
            continue;
        }
        std::erase_if(gang.relations, [&](const sim::GangRelation& relation) {
            return relation.gang == other;
        });
        gang.relations.push_back({.gang = other, .stance = stance});
        std::ranges::sort(gang.relations, {}, &sim::GangRelation::gang);
    }
}

sim::EntityId Stage::Robot(RobotSpec spec) {
    sim::Robot robot;
    robot.id = state_.ids.Allocate();
    robot.name = spec.name.empty() ? "Robot " + std::to_string(robot.id.value) : spec.name;
    robot.apartment = spec.home;
    robot.workspace = spec.job;
    robot.location = spec.at.IsValid() ? spec.at : spec.home;
    robot.activity = spec.activity;
    robot.patrol = spec.patrol;
    robot.gang = spec.gang;
    robot.nextActionAt = spec.holdUntil;
    robot.credits = spec.credits;
    robot.needs = spec.needs;
    robot.interests = spec.interests;
    robot.daysOff = spec.daysOff;
    robot.body = sim::Body{.dominantHand = sim::BodyPart::RightHand};
    state_.robots.push_back(std::move(robot));
    return state_.robots.back().id;
}

sim::World Stage::Build() {
    auto world = sim::World::Staged(state_);
    if (!world.has_value()) {
        ADD_FAILURE() << "the stage does not validate: " << world.error();
        return sim::World::Generate({.seed = 1, .robots = 1});
    }
    return std::move(*world);
}

Recorder::Recorder(sim::World& world)
    : events_(std::make_shared<std::vector<sim::SimEvent>>()) {
    world.SetEventSink([events = events_](const sim::SimEvent& event) {
        events->push_back(event);
    });
}

std::size_t Recorder::Count(sim::EventKind kind) const {
    return static_cast<std::size_t>(std::ranges::count(*events_, kind, &sim::SimEvent::kind));
}

void ForEachSeed(std::uint64_t seeds, const std::function<void(std::uint64_t)>& test) {
    for (std::uint64_t seed = 1; seed <= seeds; ++seed) {
        SCOPED_TRACE("seed " + std::to_string(seed));
        test(seed);
    }
}

}  // namespace staged
