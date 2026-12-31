// Buildings going up: `World::ReviewConstruction` pays sites and
// demolitions what they cost, raises floors, ends projects whose nights are
// up (the office becomes an empty unit) and starts a habitat or workplace
// when homes or jobs have run short for a week. Demolition is in
// ConstructionDemolition.cpp, a rising floor in ConstructionFloors.cpp, the
// sites' start in ConstructionSites.cpp.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <utility>
#include <vector>

#include "ConstructionRules.hpp"
#include "ConstructionVenues.hpp"
#include "TradeRules.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Construction.hpp"
#include "mechapunk/sim/Economy.hpp"
#include "mechapunk/sim/World.hpp"

namespace mechapunk::sim {
using namespace construction;

// Runs at midnight after `SettleEconomy`: what sites pay and the sites
// started and ended count into the new day (`state_.today`). The owner's
// rule for redevelopment (task S7c) draws a floor for every candidate while
// homes are short, whether or not it redevelops, so the random stream moves
// the same way on every machine (rule 1).
void World::ReviewConstruction() {
    // The city's buildings by id, the order `City::buildings` keeps.
    const auto buildingFor = [this](EntityId id) -> Building* {
        const auto found = std::ranges::lower_bound(state_.city.buildings, id, std::less{},
                                                    &Building::id);
        return found != state_.city.buildings.end() && found->id == id ? &*found
                                                                       : nullptr;
    };

    // The shortages that decide what to raise (ConstructionRules.cpp).
    const bool homesShortNow = HomesShort(state_, rooms_);
    const bool bedsShortNow = DormBedsShort(state_, rooms_);
    const bool jobsShortNow = JobsShort(state_);

    // The sites going up and the buildings going down: pay each its night's
    // price, raise or take a floor, and end the ones whose nights are used
    // up.
    bool cityChanged = false;
    // The redevelopments whose demolition ends its nights this pass: the kind
    // the erased building stood as, the owner, the entrance node the erased
    // building stood on and the frontage it stood on, so the Build site of the
    // new floors can stand on it after the walk
    // (task S7c, spec step 4 - a new project is pushed after the walk, a push
    // during it invalidating the iterator; task X, step X5a).
    std::vector<Redevelopment> redeveloped;
    // A raised floor, an erased building or a site's first building (which
    // shift the list) leaves the room index stale; a demolition plans its
    // movers' walks through it.
    // REQ-181
    bool indexStale = false;
    const auto freshIndex = [this, &indexStale] {
        if (indexStale) {
            IndexRooms();
            indexStale = false;
        }
    };
    for (Project& project : state_.projects) {
        const bool demolishing = project.kind == ProjectKind::Demolish;
        Organization* owner = MutableOrganization(project.owner);
        if (owner != nullptr) {
            // REQ-028
            // The site's books count what `PaySupplies` (Money.cpp) really
            // took from the owner tonight - its sector's share of the ask - so
            // the cost is money that moved (rule 2). A demolition asks
            // `demolitionCostNight` instead (task S7).
            const std::int64_t creditsBefore = owner->credits;
            PaySupplies(*owner,
                        demolishing ? state_.settings.construction.demolitionCostNight
                                    : state_.settings.construction.siteSuppliesNight);
            project.costSoFar += creditsBefore - owner->credits;
        }
        Building* building = buildingFor(project.building);
        if (building == nullptr) {
            // ValidateWorldState refuses a project without its building.
            continue;
        }
        if (project.daysLeft == 0 && !demolishing) {
            // A save may hold a site an older game left finished: nothing
            // is left to raise, and the review below drops it. A
            // demolition whose building still stands is not finished - it
            // keeps waiting to be cleared and taken down (task S7b), so
            // its project stays in the list whatever `daysLeft` counted.
            continue;
        }
        if (demolishing) {
            // Task S7b: a demolition moves its building out before its
            // floors come down: the venues close, the residents move, the
            // notice counts down, and the floors come down once the notice
            // has run and the building holds nobody
            // (ConstructionDemolition.cpp). A redevelopment's demolition
            // hands back the entrance node its erased building stood on
            // (task S7c), collected here for the new site to stand on after
            // the walk. The frontage the building stands on is read before
            // the demolition can take it down: the new site keeps it when its
            // lot fits the land without the old lot (task X, step X5a). The
            // kind the building stood as is read the same way, before the
            // erase: the new site rises as it (task AI).
            const BuildingKind kind = building->kind;
            const Frontage oldFrontage = building->frontage;
            NodeId node{};
            freshIndex();
            bool changed = false;
            ReviewDemolition(*building, project, changed, &node);
            cityChanged = cityChanged || changed;
            indexStale = indexStale || changed;
            if (project.reason == ProjectReason::Redevelopment &&
                buildingFor(project.building) == nullptr) {
                redeveloped.emplace_back(kind, project.owner, node, oldFrontage);
            }
        } else {
            // REQ-162
            RaiseFloor(*building, project);
            --project.daysLeft;
            cityChanged = true;
            indexStale = true;
        }
    }
    freshIndex();
    // REQ-030
    // A site whose nights are used up: its office becomes an ordinary empty
    // unit (step D3d), which `ReviewUnits` may then reopen as a venue or a
    // workspace like any other. `CloseUnit` (Units.cpp) is the existing way
    // to close one: it lays off the builders as a closing venue lays off its
    // staff - workplace cleared, junior, no performance, no commute planned
    // - renames the room "Empty Unit" and records the closing. A room may
    // change kind only when nobody stands in it or is on the way to it, and
    // the layoff is what keeps that true here: the review runs at midnight,
    // when a site's 07:00-to-15:00 shift is over and no robot is walking to
    // its office or standing in it, so a builder's only link to the office
    // is the departure it still plans that morning, and clearing `commuteAt`
    // cancels it. The projects list is walked in its saved order and the
    // robots in id order, so the same city closes the same offices on every
    // machine (rule 1).
    for (const Project& project : state_.projects) {
        if (project.daysLeft != 0) {
            continue;
        }
        Building* building = buildingFor(project.building);
        if (building == nullptr) {
            // ValidateWorldState refuses a project without its building.
            continue;
        }
        for (Room& room : building->rooms) {
            if (room.kind != RoomKind::SiteOffice) {
                continue;
            }
            CloseUnit(room);
            if (IsSpecial(building->style)) {
                FinishSpecialSite(*building);
            }
            indexStale = true;
            cityChanged = true;
            break;
        }
    }
    // The sites whose nights are up count as finished in the day the review
    // ran into, the way the started ones do: this is the night their last
    // floor went up, and a save may hold a site an older game left finished.
    // A demolition counts in no counter - these count sites going up (S7).
    state_.today.projectsFinished += static_cast<std::int64_t>(
        std::ranges::count_if(state_.projects, [](const Project& project) {
            return project.daysLeft == 0 && project.kind == ProjectKind::Build;
        }));
    std::erase_if(state_.projects, [&](const Project& project) {
        if (project.kind == ProjectKind::Demolish) {
            // A demolition ends when its building is gone, whatever nights
            // `daysLeft` still counted (task S7a); a building that still
            // stands keeps its project, for the move-out and the floors
            // coming down are its business yet (task S7b). Validation
            // refuses a project that names a building that does not
            // stand, so the project goes with the building's end.
            return buildingFor(project.building) == nullptr;
        }
        return project.daysLeft == 0;
    });

    // The redevelopments whose demolition ended its nights: the Build site of
    // the new floors stands on the entrance node the erased building stood
    // on - not the nearest free one - before the new-site decisions can take
    // a node of its own (task S7c, spec step 4).
    if (!redeveloped.empty()) {
        StartRedevelopmentSites(redeveloped);
        // The sites may have risen: their buildings shifted the list the
        // room index points into.
        indexStale = true;
        cityChanged = true;
    }

    // REQ-027
    // Then the new sites. Homes first: the habitat takes the plot nearest
    // the middle, and a workplace the next one, so the two never share a
    // corner. The housing trust owns the homes nobody else owns; an
    // industry corporation owns the jobs.
    // One habitat goes up at a time: the homes it brings are counted before
    // the next is started.
    // A site that finds no land lays a street ring and tries again on it.
    const auto startOnLand = [&](BuildingKind kind, EntityId owner, std::uint32_t floors,
                                 std::string_view prefix, ProjectReason reason,
                                 std::optional<BuildingStyle> style = std::nullopt, const Lot* lot = nullptr) {
        bool started = StartSite(kind, owner, floors, prefix, reason, style, lot);
        if (!started && state_.settings.city.freePlotsMin != 0 && LayStreetRing()) {
            started = StartSite(kind, owner, floors, prefix, reason, style, lot);
        }
        if (started) {
            // The site's building shifted the list the room index points
            // into, and the rules below read that index.
            indexStale = true;
        }
        return started;
    };
    const bool habitatGoingUp = std::ranges::any_of(state_.projects, [&](const Project& project) {
        const Building* site = buildingFor(project.building);
        return project.kind == ProjectKind::Build && site != nullptr && site->kind == BuildingKind::Habitat;
    });
    if (habitatGoingUp || !housing_.IsValid()) {
        // Nothing for homes tonight.
    } else if (bedsShortNow) {
        // Beds run short: a dormitory first, for a newcomer needs a bed
        // before a lodger gets its flat. It shares the homes shortage's
        // reason, which keeps the saved reasons as they were.
        startOnLand(BuildingKind::Habitat, housing_, static_cast<std::uint32_t>(state_.settings.construction.habitatFloors),
                    std::string_view{kDormitoryPrefix}, ProjectReason::HomesShort);
        cityChanged = true;
    } else if (homesShortNow) {
        startOnLand(BuildingKind::Habitat, housing_, static_cast<std::uint32_t>(state_.settings.construction.habitatFloors), "Hab Block",
                    ProjectReason::HomesShort);
        cityChanged = true;
    }
    // A town that stopped growing for want of work gets one at a time. The
    // homes started above shifted the buildings the room index points into.
    // REQ-321
    freshIndex();
    const auto raisesJobs = [](const Project& project) { return project.reason == ProjectReason::JobsShort; };
    if (jobsShortNow || (std::ranges::none_of(state_.projects, raisesJobs) && GrowthStalled(state_, rooms_))) {
        // The corporation that owns a new workplace (Corporations.cpp).
        const EntityId employer = EmployerForNewWorkplace();
        if (employer.IsValid()) {
            // One of the special kinds when it is due and fits the land.
            // REQ-320
            const auto special = SpecialWorkplaceWanted(state_, state_.random);
            if (!special || !startOnLand(special->kind, employer, special->floors - 1, special->prefix,
                                         ProjectReason::JobsShort, special->style)) {
                startOnLand(BuildingKind::Workplace, employer, static_cast<std::uint32_t>(state_.settings.construction.workplaceFloors), "Work Yard",
                            ProjectReason::JobsShort);
            }
            cityChanged = true;
        }
    }
    // A warehouse, once one would have paid for long enough.
    // REQ-330
    freshIndex();
    if (state_.trade.warehouseNights >= state_.settings.construction.streakNights) {
        state_.trade.warehouseNights = 0;
        const std::optional<WarehousePlan> plan = TradeRules(*this).WarehouseWanted();
        const EntityId owner = plan ? TradeRules(*this).WarehouseOwner(plan->stock) : EntityId{};
        cityChanged = (owner.IsValid() && startOnLand(BuildingKind::Workplace, owner, 1, "Warehouse", ProjectReason::WarehousePays,
                                                      BuildingStyle::Warehouse, &plan->lot)) || cityChanged;
    }
    // Then a mall, a cinema or a theater, when the city is short of one.
    // REQ-256
    freshIndex();
    if (const auto wanted = VenueSitesWanted(state_, rooms_); !wanted.empty()) {
        const EntityId builder = EmployerForNewWorkplace();
        // The first that fits: a mall without land does not keep a cinema waiting.
        const bool started = builder.IsValid() && std::ranges::any_of(wanted, [&](const SpecialSite& site) {
            return startOnLand(site.kind, builder, site.floors - 1, site.prefix, ProjectReason::VenuesShort, site.style);
        });
        cityChanged = cityChanged || started;
    }

    // The rules below read the room index, and the sites started above
    // shifted the buildings list: it is fresh before them.
    freshIndex();

    // The owner's rules for redevelopment, after the new-site decisions (task
    // S7c, spec step 2): each night, for one building at most per rule, the
    // oldest first, while the shortage the rule reads stands - homes for the
    // habitat, jobs for the workplace's wage bill (task AI). They push a
    // Demolish project only, which neither the room index nor the view reads,
    // so they set no `cityChanged`.
    ReviewRedevelopment(homesShortNow);
    // REQ-231
    ReviewWorkplaceRedevelopment(jobsShortNow);

    if (cityChanged) {
        // Rooms were added, and buildings: the index of rooms by kind and
        // the views of the city must follow.
        IndexRooms();
        ++cityVersion_;
    }
}

}  // namespace mechapunk::sim
