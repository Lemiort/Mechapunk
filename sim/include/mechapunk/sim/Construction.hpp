#pragma once

#include <algorithm>
#include <cstdint>
#include <functional>
#include <vector>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Ids.hpp"

namespace mechapunk::sim {

// Why the city raised this site: the shortage the nightly review read off
// the saved history. `HomesShort` is the market's homes standing emptier than
// homes may leave empty, `JobsShort` over the share of the population out of
// work, each for seven nights in a row (Construction.cpp). `Redevelopment`
// is why a demolition runs: an owner clearing an old building for a newer,
// higher one (task S7). `Unknown` is what a project of an older save gets: a
// version 24 save names no reason, and a migration must not invent a shortage
// the game of that save never recorded. The save writes the names
// ("unknown", "homesShort", "jobsShort", "redevelopment") the way it writes a
// room's kind.
enum class ProjectReason : std::uint8_t { Unknown, HomesShort, JobsShort, Redevelopment, VenuesShort, WarehousePays };

// What a project does to its building: `Build` raises it floor by floor from
// the ground up, `Demolish` takes floors away until none stands and the
// building is gone (task S7). The save writes the names ("build",
// "demolish"); a project of an older save is a build, the only kind that
// existed before version 74.
enum class ProjectKind : std::uint8_t { Build, Demolish };

// A building going up or down, from the night its project starts to the night
// it finishes. `building` names the building itself: it stands in the city from
// the first night, on the lot of its frontage, and its floors grow as
// `floorsDone` counts the ones finished; its rooms
// cannot be rented or staffed until the project is done. `owner` is the
// organization that pays the supplies the site costs every night, and
// `daysLeft` counts the nights still to go. `WorldState` keeps the projects
// sorted by building id, so the same world reviews them the same way
// everywhere (rule 1).
// REQ-145 REQ-146
struct Project {
    EntityId building;
    EntityId owner;
    std::uint32_t daysLeft{};
    std::uint32_t floorsDone{};
    // REQ-032
    // Credits the site has paid for its supplies since the night it started:
    // the nightly advance adds up what `PaySupplies` took out of the owner
    // that night (Construction.cpp), so a project page can say what the site
    // has cost so far. A project of a version 24 save starts at 0: that game
    // paid the supplies into the night's books without naming a site.
    std::int64_t costSoFar{};
    // The shortage that started the site, as `ProjectReason`; `Unknown` for a
    // project an older save started.
    ProjectReason reason{ProjectReason::Unknown};
    // What the project does to its building; `Build` for a project of an
    // older save, the only kind that existed before version 74.
    ProjectKind kind{ProjectKind::Build};
    // Nights a redevelopment has left to move out (task S7b): the nights
    // still standing of `construction.noticeNights`, which `Project` starts
    // a demolition with and its nightly move-out counts down. 0 is no
    // notice standing - the notice has run, or the project was made with
    // the setting at 0 - and then the tenants left move out the night the
    // review runs; the floors come down only once the building holds
    // nobody. A build project never reads it.
    std::uint32_t noticeLeft{};
};

// One redevelopment whose demolition ended its nights and whose building is
// gone (task S7c): the kind the erased building stood as, the owner of the
// new site, the entrance node the erased building stood on, and the frontage
// the erased building stood on. The new building keeps that frontage when its
// lot fits the land without the old lot, and searches near the old entrance
// node otherwise (task X, step X5a); no plot is consumed, the node standing
// where the old one stood (task X, step X7c1).
struct Redevelopment {
    // The kind the erased building stood as; the new site rises as it.
    BuildingKind kind;
    EntityId owner;
    NodeId node;
    Frontage oldFrontage;
};

// REQ-029
// True when a project stands over this building, raising it or taking it
// down. Its rooms cannot be rented or staffed while a project is up: the
// floors above the ground one are still going up, or are coming down, so
// hiring (`FindOpenJobs`, Openings.cpp) and the homes a robot may move into
// (`ReviewHomes`, CareersHomes.cpp) skip them; a newcomer's choice of
// apartment does the same in step D2c2 (LifeCycle.cpp). `WorldState` keeps the
// projects sorted by building id, so the lookup is a binary search; callers ask
// per room and never iterate the list.
// Zoning (construction.zoning): the city's homes stand west of its middle
// and its workplaces east of it, the middle column open to both, as a
// generated city lays them out; so robots commute across the city, and the
// farther the more it grows. The middle is the mean of the intersections.
struct Zoning {
    std::int64_t x{}, z{};

    [[nodiscard]] std::int64_t DistanceSquared(const CityNode& node) const {
        return ((node.x - x) * (node.x - x)) + ((node.z - z) * (node.z - z));
    }
    [[nodiscard]] bool Allows(BuildingKind kind, const CityNode& node) const {
        return kind == BuildingKind::Habitat ? node.x <= x : node.x >= x;
    }
};
[[nodiscard]] Zoning ZoningOf(const City& city);

[[nodiscard]] inline bool IsUnderConstruction(const std::vector<Project>& projects,
                                              EntityId building) noexcept {
    const auto found =
        std::ranges::lower_bound(projects, building, std::less{}, &Project::building);
    return found != projects.end() && found->building == building;
}

}  // namespace mechapunk::sim
