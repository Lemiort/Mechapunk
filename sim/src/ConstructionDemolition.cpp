// A demolition going down: `World::ReviewDemolition` runs one night of a
// Demolish project whose building still stands - it closes the building's
// venue rooms, moves its residents out the way an eviction moves them, clears
// a gang's turf on the building, counts the notice down, and once the notice
// has run and the building holds nobody takes its floors down until the
// building is gone and its plot is free. Moved out of `World::ReviewConstruction`
// (Construction.cpp) to make room (task S7b, step S7b); the logic is unchanged.

#include <algorithm>
#include <cstdint>
#include <optional>
#include <unordered_set>
#include <vector>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Construction.hpp"
#include "mechapunk/sim/Gangs.hpp"
#include "mechapunk/sim/Social.hpp"
#include "mechapunk/sim/Venues.hpp"
#include "mechapunk/sim/World.hpp"

namespace mechapunk::sim {

void World::ReviewDemolition(Building& building, Project& project, bool& cityChanged,
                             CityLot* redevelopPlot) {
    // One night of a demolition: the top floors of the building come down,
    // up to `demolishFloorsPerNight` of them, and the rooms of the floors
    // that go go with them - along with the items whose place was one of
    // those rooms (an item a robot holds stays with the robot; what lives in
    // a building is task S7b-S7c's concern, and this step works on an empty
    // building) and the memories that name those rooms (validation refuses a
    // memory of a room that is gone). `floorDemand` is cut to the floors that
    // stand, sorted by
    // floor as the list keeps them. When the last floor comes down the
    // building is erased and its plot returns to `City::lots`, the corner
    // the node's remaining buildings leave free - the node's buildings hold
    // its first corners in id order, so the free corners start at their
    // count, as generation lists the plots (City.cpp) - inserted so the list
    // keeps its node-then-corner order. Returns whether the building is
    // gone, so the project can end in this same pass: Validation refuses a
    // project that names a building that does not stand.
    const auto takeFloors = [this, &project, redevelopPlot](Building& building) -> bool {
        const std::uint32_t perNight = static_cast<std::uint32_t>(
            state_.settings.construction.demolishFloorsPerNight);
        const std::uint32_t standing = building.floors - std::min(building.floors, perNight);
        std::vector<EntityId> gone;
        for (const Room& room : building.rooms) {
            if (room.floor >= standing) {
                gone.push_back(room.id);
            }
        }
        if (!gone.empty()) {
            std::erase_if(building.rooms,
                          [standing](const Room& room) { return room.floor >= standing; });
            std::erase_if(state_.items, [&](const Item& item) {
                return item.place == ItemPlace::Room &&
                       std::ranges::contains(gone, item.where);
            });
            // A memory may name the room it happened in - an eviction from an
            // apartment, a robbery in a shop - and validation refuses a memory
            // of a room that is gone (ValidateSocial, Social.cpp). The rooms
            // come down here, so the memories that name them go with them, the
            // way the items placed in them do; a robot holds no memory of a
            // room it can no longer point to.
            for (Robot& robot : state_.robots) {
                std::erase_if(robot.memories, [&](const Memory& memory) {
                    return memory.room.IsValid() &&
                           std::ranges::contains(gone, memory.room);
                });
            }
        }
        building.floors = standing;
        std::erase_if(building.floorDemand, [standing](const FloorDemand& demand) {
            return demand.floor >= standing;
        });
        if (standing != 0) {
            return false;
        }
        // The last floor is down: the building is gone and its plot returns.
        const NodeId node = building.entrance;
        const auto site = std::ranges::lower_bound(state_.city.buildings, building.id,
                                                   std::less{}, &Building::id);
        state_.city.buildings.erase(site);
        std::uint32_t taken = 0;
        for (const Building& other : state_.city.buildings) {
            if (other.entrance.value == node.value) {
                ++taken;
            }
        }
        const auto plot = std::ranges::lower_bound(
            state_.city.lots, CityLot{.node = node, .corner = taken},
            [](const CityLot& lot, const CityLot& other) {
                return std::pair{lot.node.value, lot.corner} <
                       std::pair{other.node.value, other.corner};
            });
        state_.city.lots.insert(plot, CityLot{.node = node, .corner = taken});
        // A redevelopment's erased building hands its plot back to the review,
        // so the Build site of the new floors can start on it the same pass
        // (task S7c); any other demolition leaves the plot to `City::lots`.
        if (redevelopPlot != nullptr && project.reason == ProjectReason::Redevelopment) {
            *redevelopPlot = CityLot{.node = node, .corner = taken};
        }
        return true;
    };

    // Task S7b: a demolition moves its building out before its
    // floors come down. Every night the building stands, its
    // venues close and its residents move; the notice counts down;
    // and the floors come down (S7a's branch) only once the notice
    // has run and the building holds nobody. A project must not
    // end while its building stands, so `daysLeft` counts down
    // only on the nights floors actually come down.

    // The building's rooms, by id.
    std::unordered_set<std::uint64_t> roomsOfBuilding;
    for (const Room& room : building.rooms) {
        roomsOfBuilding.insert(room.id.value);
    }

    // Close the building's venue rooms with `CloseUnit`
    // (Units.cpp): its staff are laid off (the `LostJob` memory,
    // `PlanAtHome` when resting) and the units stand empty. A room
    // someone stands in or is on the way to stays as it is tonight
    // - the same busy rule `ReviewUnits` applies (Units.cpp): a
    // night venue's staff are on shift inside at midnight, and
    // `CloseUnit` laying them off while they work would leave them
    // `Working` with no job for `ShiftOf` to throw on. A station
    // whose officer is out on patrol stays too: the layoff would
    // leave the officer `Working` at the venue it walks to with no
    // station workspace, which validation refuses (Validation.cpp
    // :236-265). Only rooms that are still venues or stations
    // close: `CloseUnit` on a room already an `Empty Unit` would
    // lay off nobody, rename it again and emit again. A habitat's
    // venues are its ground-floor shopfronts and the police
    // station that takes one over (City.cpp:328-344); a habitat
    // holds no crew room.
    std::unordered_set<std::uint64_t> busy;
    std::unordered_set<std::uint64_t> onPatrol;
    for (const Robot& robot : state_.robots) {
        busy.insert(robot.location.value);
        busy.insert(robot.destination.value);
        if (robot.patrol.IsValid()) {
            // Out on patrol: the station it belongs to keeps it.
            onPatrol.insert(robot.workspace.value);
        }
    }
    for (Room& room : building.rooms) {
        if ((!IsVenue(room.kind) &&
             room.kind != RoomKind::PoliceStation) ||
            busy.contains(room.id.value) ||
            onPatrol.contains(room.id.value)) {
            continue;
        }
        CloseUnit(room);
        cityChanged = true;
    }

    // Move the residents out the way an eviction moves them
    // (CareersHomes.cpp): every robot whose `apartment` stands in
    // the building - an owned home moves too, for
    // `ValidateWorldState` refuses a robot without a valid
    // apartment - to the cheapest free place there is (a home in a
    // building a project stands over is no candidate, the skip
    // `pick` applies, so this building is no candidate for its own
    // tenants), the `Evicted` memory, `move`'s `StartWalk` when
    // resting. A robot on its way somewhere moves another night.
    // The debt is not written off here: the debt eviction writes
    // it off when it fires, the redevelopment move leaves
    // `rentOwed` as it was.
    std::unordered_set<std::uint64_t> taken;
    for (const Robot& robot : state_.robots) {
        taken.insert(robot.apartment.value);
    }
    // The scan reads the city's buildings directly: the room index
    // is rebuilt only at the end of this review, and an earlier
    // project's floors going up or down may have moved the rooms
    // beneath the index's pointers.
    const auto cheapestFree = [&]() -> std::optional<EntityId> {
        const Room* best = nullptr;
        for (const Building& each : state_.city.buildings) {
            if (IsUnderConstruction(state_.projects, each.id)) {
                continue;
            }
            for (const Room& room : each.rooms) {
                if (room.kind != RoomKind::Apartment ||
                    taken.contains(room.id.value)) {
                    continue;
                }
                if (best == nullptr ||
                    RentFor(room) < RentFor(*best)) {
                    best = &room;
                }
            }
        }
        return best != nullptr ? std::optional{best->id}
                               : std::nullopt;
    };
    bool movedAny = false;
    for (Robot& robot : state_.robots) {
        if (robot.activity == RobotActivity::Walking ||
            !roomsOfBuilding.contains(robot.apartment.value)) {
            continue;
        }
        const auto place = cheapestFree();
        if (!place) {
            // Nowhere to go: the building waits for a home.
            continue;
        }
        const EntityId old = robot.apartment;
        taken.erase(old.value);
        taken.insert(place->value);
        robot.apartment = *place;
        if (robot.activity == RobotActivity::Resting) {
            StartWalk(robot, *place);  // Moving out tonight.
        }
        Remember(robot, MemoryKind::Evicted, {}, old);
        movedAny = true;
    }
    if (movedAny) {
        CountResidents();
    }

    // A gang's turf on the building is cleared: Validation refuses
    // a turf that is not a standing habitat (Validation.cpp), so
    // the turf goes with the building's end.
    for (Gang& gang : state_.gangs) {
        if (gang.turf == building.id) {
            gang.turf = EntityId{};
        }
    }

    // The notice counts down. It gates the demolition, not the
    // move-out: the tenants move every night the building stands,
    // and the notice running out only lets the floors come down.
    if (project.noticeLeft > 0) {
        --project.noticeLeft;
    }

    // The floors come down (S7a's branch) only once the notice has
    // run and the building holds nobody - no robot's `apartment`
    // in it and no staff in it, and none walking in: a mover's
    // `apartment` is set the night its walk starts (`move`,
    // CareersHomes.cpp), so a walk ending in the building counts
    // as a resident, and the building is not erased while one
    // walks in - a walk must end at a room the city has
    // (Validation.cpp). When the last floor does come down the
    // project ends in this same pass whatever nights `daysLeft`
    // still counted - the rate may have changed between the nights
    // a demolition runs, and the building is gone either way.
    const auto holdsNobody = [&]() {
        for (const Robot& robot : state_.robots) {
            if (roomsOfBuilding.contains(robot.apartment.value) ||
                roomsOfBuilding.contains(robot.workspace.value) ||
                roomsOfBuilding.contains(robot.location.value) ||
                roomsOfBuilding.contains(robot.destination.value)) {
                return false;
            }
        }
        return true;
    };
    if (project.noticeLeft == 0 && holdsNobody()) {
        const bool gone = takeFloors(building);
        if (project.daysLeft > 0) {
            --project.daysLeft;
        }
        if (gone) {
            project.daysLeft = 0;
        }
        cityChanged = true;
    }
    // While the building stands - the notice standing or it holds
    // somebody - `daysLeft` does not count down: the project stays
    // in the list and waits for the next night, for the review
    // below and Validation both refuse a project that ends while
    // its building does.
}

}  // namespace mechapunk::sim
