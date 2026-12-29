// The owner's rule for workplace redevelopment (task AI): each night, after
// the habitat rule, the oldest workplace whose owner sees a wage payback in
// rebuilding it goes down for a newer, higher Work Yard - at most one a
// night, the first that redevelops ending the rule. The wage bill stands
// where the habitat rule has rent: an industry corporation's revenue is its
// share of the supply market, paid in proportion to the wages it paid
// (Settlement.cpp), so the bill a workplace's jobs carry is the owner's
// nightly claim, as rent is the habitat owner's. The estimate's floor draw
// is made for every candidate whether or not it redevelops, so the saved
// random stream moves the same way on every machine (rule 1). The Build
// sites of the redevelopments stand in ConstructionSites.cpp.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>

#include "CityInternal.hpp"
#include "ConstructionRules.hpp"
#include "ConstructionVenues.hpp"
#include "mechapunk/sim/Construction.hpp"
#include "mechapunk/sim/Economy.hpp"
#include "mechapunk/sim/World.hpp"
#include "mechapunk/sim/architect/PlanRooms.hpp"

namespace mechapunk::sim {
using namespace construction;

// REQ-226
void World::ReviewWorkplaceRedevelopment(bool jobsShortNow) {
    if (!jobsShortNow) {
        // No redevelopment without the shortage the nightly build reads.
        return;
    }
    const std::uint32_t residents = static_cast<std::uint32_t>(state_.robots.size());
    // One pass over the robots: each building's nightly wage bill - `PayOf`
    // (Money.cpp) of every robot whose job is a workspace room of it - and
    // its employed count, under the building `RoomIndex::Find` gives with the
    // room.
    std::map<std::uint64_t, std::pair<std::int64_t, std::int64_t>> bills;
    for (const Robot& robot : state_.robots) {
        if (!robot.workspace.IsValid()) {
            continue;
        }
        const auto job = rooms_.Find(robot.workspace);
        if (!job.has_value() || job->room->kind != RoomKind::Workspace) {
            continue;
        }
        auto& tally = bills[job->building->id.value];
        tally.first += PayOf(robot);
        ++tally.second;
    }
    // The oldest first: `City::buildings` is sorted by id, generation order.
    for (const Building& candidate : state_.city.buildings) {
        if (candidate.kind != BuildingKind::Workplace || IsSpecial(candidate.style)) {
            // A special building is worth more to the city than its jobs.
            continue;
        }
        if (IsUnderConstruction(state_.projects, candidate.id)) {
            // A project stands over it already.
            continue;
        }
        // A candidate's workspace rooms are all owned by one organization: a
        // generated workplace's workspaces belong to one corporation
        // (Founding.cpp), a robot-bought room disqualifies the building
        // (Property.cpp). Malls fall out: their rooms are stores, not
        // workspaces.
        // REQ-230
        EntityId owner{};
        bool anyWorkspace = false;
        bool oneOwner = true;
        std::int64_t capacity = 0;
        for (const Room& room : candidate.rooms) {
            if (room.kind != RoomKind::Workspace) {
                continue;
            }
            anyWorkspace = true;
            if (!owner.IsValid()) {
                owner = room.owner;
            } else if (room.owner != owner) {
                oneOwner = false;
                break;
            }
            capacity += room.capacity;
        }
        if (!anyWorkspace || !oneOwner || capacity == 0) {
            continue;
        }
        const Organization* organization = FindOrganization(owner);
        if (organization == nullptr) {
            continue;
        }
        // The estimate's floor draw: the habitat rule's
        // (ConstructionRedevelopment.cpp), between the city's floor ranges at
        // the corner's centrality, the ground floor counted. The draw is made
        // for every candidate whether or not it redevelops, so the stream
        // moves the same everywhere.
        const double centrality =
            CentralityOf(state_.city, candidate.entrance) *
            city_build::Urbanity(residents);
        const std::uint32_t drawn = state_.random.UniformInt(
            city_build::Lerp(static_cast<std::uint32_t>(state_.settings.city.minFloors),
                             static_cast<std::uint32_t>(state_.settings.city.minCentralFloors), centrality),
            city_build::Lerp(static_cast<std::uint32_t>(state_.settings.city.maxFloors),
                             static_cast<std::uint32_t>(state_.settings.city.maxCentralFloors), centrality));
        const std::uint32_t newFloors = drawn + 1;
        // Only a workplace lower than the least its land now holds is
        // rebuilt: one that stands as high as a new one there could be drawn
        // is worth keeping, however a lucky estimate reads. The land holds
        // more as the city grows, so old low blocks still come down.
        if (candidate.floors >= LeastHabitatFloors(state_, candidate.entrance)) {
            continue;
        }
        // New: the jobs the drawn height holds, read off the fixed-seed
        // office-tower probe (`WorkplaceJobsEstimate`, PlanRooms.cpp - no
        // draw, no state moves), and the nightly wage bill those jobs carry:
        // the jobs times the candidate's shift wage times its fill share, its
        // employed robots over its workspace rooms' capacity. Both ends are
        // conservative and the bill under-reads: `JobsShort` means robots
        // stand unemployed to fill the new jobs, so the fill share under-reads
        // the demand, and the shift wage is the junior wage (levels and
        // `payPercent` pay more, as `PayOf` reads).
        const std::int64_t jobs = static_cast<std::int64_t>(
            WorkplaceJobsEstimate(newFloors,
                                  static_cast<std::uint32_t>(state_.settings.city.deskAreaSquareMeters)));
        std::int64_t now = 0;
        std::int64_t employed = 0;
        if (const auto standing = bills.find(candidate.id.value); standing != bills.end()) {
            now = standing->second.first;
            employed = standing->second.second;
        }
        const std::int64_t newNightly = static_cast<std::int64_t>(std::lround(
            static_cast<double>(jobs) * static_cast<double>(candidate.shift.wage) *
            static_cast<double>(employed) / static_cast<double>(capacity)));
        // The cost: the nights demolition takes x `demolitionCostNight`, the
        // new site's nights (the drawn floors less the ground floor) x
        // `siteSuppliesNight`, and the wage bill now forgone for those nights
        // and the notice - the bill is the claim on the supply market, and
        // stands where the habitat rule's lost rent stands.
        const std::int64_t demolishNights =
            static_cast<std::int64_t>(
                (static_cast<std::int64_t>(candidate.floors) +
                 static_cast<std::int64_t>(state_.settings.construction.demolishFloorsPerNight) - 1)) /
            static_cast<std::int64_t>(state_.settings.construction.demolishFloorsPerNight);
        const std::int64_t cost =
            demolishNights * state_.settings.construction.demolitionCostNight +
            static_cast<std::int64_t>(drawn) * state_.settings.construction.siteSuppliesNight +
            now * (static_cast<std::int64_t>(drawn) + state_.settings.construction.noticeNights);
        // Redevelop when the payback beats the cost and the owner holds at
        // least half of it; skip the candidate when it does not, or when the
        // owner cannot hold it.
        if ((newNightly - now) * state_.settings.construction.paybackNights <= cost ||
            organization->credits * 2 < cost) {
            continue;
        }
        // The decision night pushes a Demolish project on the workplace, its
        // notice and demolition nights set as S7a says. The list is kept
        // sorted by building id, so the project goes in at its place.
        const auto place = std::ranges::lower_bound(
            state_.projects, candidate.id, std::less{}, &Project::building);
        state_.projects.insert(place, Project{
            .building = candidate.id,
            .owner = owner,
            .daysLeft = static_cast<std::uint32_t>(demolishNights),
            .floorsDone = 0,
            .costSoFar = 0,
            .reason = ProjectReason::Redevelopment,
            .kind = ProjectKind::Demolish,
            .noticeLeft = static_cast<std::uint32_t>(state_.settings.construction.noticeNights),
        });
        // At most one workplace redevelops a night: the first that
        // redevelops ends the rule.
        return;
    }
}

}  // namespace mechapunk::sim