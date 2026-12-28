// What the city keeps lists of, checked on load: the gangs, the chronicle and
// the building projects. Moved out of Validation.cpp unchanged to keep the
// validation module small.

#include <algorithm>
#include <cstddef>
#include <expected>
#include <format>
#include <string>
#include <utility>

#include "WorldInternal.hpp"
#include "mechapunk/sim/World.hpp"

namespace mechapunk::sim {

std::expected<void, std::string> ValidateRecords(const WorldState& state) {
    const auto fail = [](std::string message) {
        return std::unexpected(std::move(message));
    };
    const City& city = state.city;
    // Gangs sorted by unique id, relations sorted and valid.
    auto& gangs = state.gangs;
    for (std::size_t i = 0; i < gangs.size(); ++i) {
        if (!gangs[i].id.IsValid() ||
            (i > 0 && gangs[i].id <= gangs[i - 1].id)) {
            return fail(std::format("Gang '{}' has an invalid or repeated id",
                                    gangs[i].name));
        }
    }
    // Gang relations: sorted, no self-reference, point to existing gangs.
    for (const Gang& gang : gangs) {
        if (!gang.relations.empty()) {
            for (std::size_t j = 1; j < gang.relations.size(); ++j) {
                if (gang.relations[j].gang <= gang.relations[j - 1].gang) {
                    return fail(std::format(
                        "Gang '{}' has unordered relations", gang.name));
                }
            }
        }
        for (const GangRelation& rel : gang.relations) {
            if (rel.gang == gang.id || !std::any_of(gangs.begin(), gangs.end(),
                    [&](const Gang& each) { return each.id == rel.gang; })) {
                return fail(std::format(
                    "Gang '{}' has an invalid relation to {}",
                    gang.name, rel.gang.value));
            }
        }
    }
    // Robots' gangs exist; gang turfs are habitat buildings or none.
    for (const Robot& robot : state.robots) {
        if (robot.gang.IsValid() && !std::any_of(gangs.begin(), gangs.end(),
                [&](const Gang& each) { return each.id == robot.gang; })) {
            return fail(std::format("Robot '{}' references a missing gang {}",
                                    robot.name, robot.gang.value));
        }
    }
    for (const Gang& gang : gangs) {
        if (gang.turf.IsValid()) {
            bool found = false;
            for (const Building& building : state.city.buildings) {
                if (building.id == gang.turf && building.kind == BuildingKind::Habitat) {
                    found = true;
                    break;
                }
            }
            if (!found) {
                return fail(std::format("Gang '{}' turf is not a habitat",
                                        gang.name));
            }
        }
    }
    // REQ-020
    // The chronicle: oldest first, never longer than the game keeps. Entries
    // are not checked against the robots and rooms they name: an entry about
    // a scrapped robot outlives that robot on purpose.
    if (state.chronicle.size() > kChronicleCap) {
        return fail(std::format("The chronicle holds {} entries, more than {}",
                                state.chronicle.size(), kChronicleCap));
    }
    for (std::size_t i = 1; i < state.chronicle.size(); ++i) {
        if (state.chronicle[i].tick < state.chronicle[i - 1].tick) {
            return fail(std::format("The chronicle's entry {} is older than {}",
                                    i, i - 1));
        }
    }
    // Projects: the buildings going up, sorted by building id. Unlike the
    // chronicle's ids, a project's building and owner must exist: the
    // building stands on its lot from the night the project starts, and
    // its owner pays the supplies the site costs every night; no project
    // can have finished more floors than its building has, and a site
    // cannot have paid a negative number of credits for its supplies.
    {
        EntityId previousProject;
        for (const Project& project : state.projects) {
            if (!project.building.IsValid() ||
                (previousProject.IsValid() && project.building <= previousProject)) {
                return fail(std::format("Project on building {} is invalid, "
                                        "repeated or out of order",
                                        project.building.value));
            }
            previousProject = project.building;
            const auto building = std::ranges::find_if(
                city.buildings, [&](const Building& each) {
                    return each.id == project.building;
                });
            if (building == city.buildings.end()) {
                return fail(std::format("Project names building {}, which the "
                                        "city does not have",
                                        project.building.value));
            }
            if (!std::ranges::any_of(state.economy.organizations,
                                     [&](const Organization& each) {
                                         return each.id == project.owner;
                                     })) {
                return fail(std::format("Project on building {} has no "
                                        "organization to pay for it",
                                        project.building.value));
            }
            if (project.floorsDone > building->floors) {
                return fail(std::format("Project on building {} has {} floors "
                                        "done of its {} floors",
                                        project.building.value,
                                        project.floorsDone,
                                        building->floors));
            }
            if (project.costSoFar < 0) {
                return fail(std::format("Project on building {} has paid {} "
                                        "credits for its supplies",
                                        project.building.value,
                                        project.costSoFar));
            }
        }
    }
    return {};
}

}  // namespace mechapunk::sim
