// Buildings going up: `World::ReviewConstruction` pays a site the supplies
// it costs and a demolition the price it costs - counting into the project
// what it has paid so far - raises a site's floor (task S7), ends a project
// whose nights are up - its office becoming an empty unit again (step D3d) -
// and starts a new habitat or workplace when homes or jobs have run short
// for a week, naming the shortage that started it. A demolition's move-out
// and its floors coming down are `ReviewDemolition`
// (ConstructionDemolition.cpp), moved out to make room (task S7b).
// A site's floor going up is `RaiseFloor` (ConstructionFloors.cpp), moved
// out to make room (task X, step X5a).

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "ConstructionRules.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Construction.hpp"
#include "mechapunk/sim/Economy.hpp"
#include "mechapunk/sim/Land.hpp"
#include "mechapunk/sim/World.hpp"
#include "mechapunk/sim/architect/BuildingPlan.hpp"
#include "mechapunk/sim/architect/PlanRooms.hpp"

namespace mechapunk::sim {
using namespace construction;

// Runs at midnight after `SettleEconomy`, so tonight's statistics are already
// in `state_.history` and the supplies a site pays count into the new day's
// books, as do the sites this review starts and ends: their counts go into
// `state_.today`, which that day's `RecordStatistics` snapshots into its
// `DailyStats` at the next midnight. The sites this review raises take no
// random number, but the owner's rule for redevelopment (task S7c) draws a
// floor for every candidate while homes are short - the draw made all the
// same whether or not the candidate redevelops, as `ReviewJobs`' driver draw
// is (Careers.cpp), so the saved random stream moves the same way on every
// machine (rule 1).
void World::ReviewConstruction() {
    // The city's buildings by id, the order `City::buildings` keeps.
    const auto buildingFor = [this](EntityId id) -> Building* {
        const auto found = std::ranges::lower_bound(state_.city.buildings, id, std::less{},
                                                    &Building::id);
        return found != state_.city.buildings.end() && found->id == id ? &*found
                                                                       : nullptr;
    };

    // The nodes in the order construction tries them: the ones in the kind's
    // zone nearest the middle first, then every node, each pass nearest
    // first (task X, step X7a). Every node stands as a candidate (task X,
    // step X7c2): a node's free plot is the land its frontages leave, so a
    // node whose frontage does not fit the free land is skipped and the next
    // one tried. A node id is its position in `City::nodes` (Ids.hpp).
    const auto nodesInOrder = [this](BuildingKind kind) {
        std::vector<std::size_t> order;
        if (state_.city.nodes.empty()) {
            return order;
        }
        // Zoning: homes on the west side, workplaces on the east, while nodes
        // there are left; each side fills from the middle out.
        const Zoning zoning = ZoningOf(state_.city);
        const bool zoned = state_.settings.construction.zoning != 0;
        for (const bool keepOut : {zoned, false}) {
            std::vector<std::pair<std::int64_t, std::size_t>> pass;
            for (std::size_t index = 0; index != state_.city.nodes.size(); ++index) {
                const CityNode& node = state_.city.nodes[index];
                if (keepOut && !zoning.Allows(kind, node)) {
                    continue;
                }
                pass.emplace_back(zoning.DistanceSquared(node), index);
            }
            if (pass.empty()) {
                continue;
            }
            // Nearest first, ties broken by the node's index, so the order is
            // the same on every machine (rule 1).
            std::ranges::sort(pass);
            for (const auto& [distance, index] : pass) {
                order.push_back(index);
            }
            break;
        }
        return order;
    };

    // Starts a site: the building stands from the first night on the node
    // the project consumes, its ground floor is the site office, and
    // `daysLeft` nights raise the floors above it. `reason` names the
    // shortage that started it, which the site's page shows and the save
    // carries. The site stands on free land (task X, step X7a): each node in
    // turn is searched for a frontage the lot fits at it (reach 0), and the
    // first node whose frontage is found is the one consumed.
    const auto startSite = [this, &nodesInOrder](BuildingKind kind, EntityId owner,
                                                 std::uint32_t floors,
                                                 std::string_view prefix,
                                                 ProjectReason reason) {
        const std::vector<std::size_t> order = nodesInOrder(kind);
        if (order.empty()) {
            return;
        }
        // The id and the lot's metres are read once, before the land is
        // searched: `LotFor` hashes the id, so the lot every node of this
        // site is searched with is fixed. A site that finds no node wastes
        // the id; the waste is deterministic and no test pins these ids.
        const EntityId id = state_.ids.Allocate();
        const BuildingStyle style = StyleOf(kind, id, floors + 1);
        // The lot the style's rules and a half-central corner give, as
        // generation gives its buildings (task S4a). The lot is read once and
        // does not move while the site rises.
        const Lot siteLot = LotFor(kind, style, floors + 1, id, 0.5);
        const std::uint32_t width = siteLot.width;
        const std::uint32_t depth = siteLot.depth;
        // The land of the city, every building's set frontage taken, built
        // once for this site (task X, step X5a), as `ValidateWorldState` and
        // generation rebuild it.
        LandMap land(state_.city);
        for (const Building& standing : state_.city.buildings) {
            if (standing.frontage.IsSet()) {
                land.Take(LotRect(state_.city, standing.frontage,
                                  standing.lotWidth, standing.lotDepth));
            }
        }
        for (const std::size_t nodeIndex : order) {
            // A node id is the node's position in `City::nodes` (Ids.hpp).
            const NodeId nodeId{static_cast<std::uint32_t>(nodeIndex)};
            // With zoning, a lot stands only on a street whose both ends are
            // in its kind's zone: its entrance is whichever end is nearer
            // (`EntranceOf`), so a street running across the zone line would
            // put the entrance on the wrong side. A node outside the zone is
            // only searched when the zone has no node left, and takes any
            // street.
            const Zoning zoning = ZoningOf(state_.city);
            const bool keepInZone = state_.settings.construction.zoning != 0 &&
                                    zoning.Allows(kind, state_.city.nodes[nodeIndex]);
            const std::function<bool(const CityEdge&)> inZone =
                [this, &zoning, kind](const CityEdge& edge) {
                    return zoning.Allows(kind, state_.city.nodes[edge.from.value]) &&
                           zoning.Allows(kind, state_.city.nodes[edge.to.value]);
                };
            const std::optional<Frontage> frontage =
                FindFrontage(state_.city, land, nodeId, width, depth, 0,
                             keepInZone ? inZone : nullptr);
            if (!frontage.has_value()) {
                // No frontage fits the lot here; try the next node.
                continue;
            }
            // The building stands where `EntranceOf` puts it - the edge end
            // nearer the lot (task X, step X7c2), as the generated buildings
            // do - on the frontage found here.
            Building building{
                .id = id,
                .name = std::format("{} {}", prefix, id.value),
                .kind = kind,
                .entrance = EntranceOf(state_.city, *frontage, width),
                .floors = 1,
                // The style of the building it will be: the site is drawn as a
                // scaffold until it ends, and the final height is the ground
                // floor plus the `floors` nights it takes. A pure function of
                // the id, the kind and that height, so no draw from the random
                // stream. A rising dormitory site keeps `StyleOf`'s style until
                // S6 replaces the plates with the architect's units (task S5a).
                .style = style,
                .shift = kind == BuildingKind::Workplace ? kSiteShift : Shift{},
                .rooms = {},
            };
            building.lotWidth = width;
            building.lotDepth = depth;
            building.frontage = *frontage;
            // The office of the site: the builders' room, owned by the site's
            // owner like its floors, asking no rent because nobody is charged
            // for an office. It is the only room on the ground floor, and
            // `ReviewUnits` (Units.cpp) leaves a room of its kind alone.
            building.rooms.push_back({
                .id = state_.ids.Allocate(),
                .name = "Site Office",
                .kind = RoomKind::SiteOffice,
                .floor = 0,
                .capacity = static_cast<std::uint32_t>(state_.settings.construction.siteBuilders),
                .owner = owner,
            });
            // The new id is the highest there is, so the buildings list stays
            // sorted. The site takes its land from the frontage alone (task X,
            // step X7c2).
            state_.city.buildings.push_back(std::move(building));
            state_.projects.push_back({
                .building = id,
                .owner = owner,
                .daysLeft = floors,
                // The ground floor is finished the night the site starts.
                .floorsDone = 1,
                // Nothing paid yet: the review advances the sites going up
                // before it starts this one, so its first night's supplies
                // come at the next midnight.
                .costSoFar = 0,
                .reason = reason,
            });
            // The day the review ran into counts the site it started, beside
            // the supplies that day's sites pay: `RecordStatistics` snapshots
            // these books into that day's `DailyStats` at the next midnight.
            ++state_.today.projectsStarted;
            return;
        }
    };

    // The shortage that decides what to raise, read off the saved history: the
    // last `kStreakNights` days each. The homes a past day was counted over are
    // not saved, so every day of the streak is measured against the homes the
    // city has now - which is what `SetPrices` does with the market tonight.
    // The market's homes, counted as `SetPrices` (Units.cpp) counts them: the
    // four classes from `ApartmentClass::Studio` up, a government dorm bed
    // being off the market, and `DailyStats::residentsByClass` from the same
    // classes being who lives in them. A home two robots share therefore reads
    // as one vacancy fewer than it is; the share is set with room for that.
    std::array<std::int64_t, 4> marketHomes{};
    for (const RoomRef& apartment : rooms_.RoomsOfKind(RoomKind::Apartment)) {
        const std::size_t kind = static_cast<std::size_t>(apartment.room->apartmentClass);
        if (kind < 2) {
            // `None` and `Dorm`: not homes the market sells.
            continue;
        }
        ++marketHomes.at(kind - 2);
    }
    const std::int64_t market = marketHomes[0] + marketHomes[1] + marketHomes[2] + marketHomes[3];
    const auto homesShort = [this, market]() {
        if (state_.history.size() < static_cast<std::size_t>(state_.settings.construction.streakNights) || market == 0) {
            return false;
        }
        const std::size_t first = state_.history.size() - static_cast<std::size_t>(state_.settings.construction.streakNights);
        for (std::size_t day = first; day != state_.history.size(); ++day) {
            const DailyStats& stats = state_.history[day];
            // Robots living in the market's homes: `residentsByClass` starts at
            // the dorm beds, so the market is the entries after it.
            std::int64_t lived = 0;
            for (std::size_t index = 1; index != stats.residentsByClass.size(); ++index) {
                lived += stats.residentsByClass.at(index);
            }
            const std::int64_t vacant = market > lived ? market - lived : 0;
            if (vacant * 100 >= state_.settings.construction.marketVacancyPercent * market) {
                return false;
            }
        }
        return true;
    };
    const auto jobsShort = [this]() {
        if (state_.history.size() < static_cast<std::size_t>(state_.settings.construction.streakNights)) {
            return false;
        }
        const std::size_t first = state_.history.size() - static_cast<std::size_t>(state_.settings.construction.streakNights);
        for (std::size_t day = first; day != state_.history.size(); ++day) {
            const DailyStats& stats = state_.history[day];
            // `DailyStats::unemployed` counts the robots with no workplace, as
            // `ReviewUnits` counts them when it decides whether to reopen a
            // unit; `population` is the robots that night.
            if (stats.unemployed * 100 <= state_.settings.construction.unemploymentPercent * stats.population) {
                return false;
            }
        }
        return true;
    };

    const bool homesShortNow = homesShort();
    const bool bedsShortNow = DormBedsShort(state_, rooms_);
    const bool jobsShortNow = jobsShort();

    // The sites going up and the buildings going down: pay each its night's
    // price, raise or take a floor, and end the ones whose nights are used
    // up.
    bool cityChanged = false;
    // The redevelopments whose demolition ends its nights this pass: the owner,
    // the entrance node the erased building stood on and the frontage it stood
    // on, so the Build site of the new floors can stand on it after the walk
    // (task S7c, spec step 4 - a new project is pushed after the walk, a push
    // during it invalidating the iterator; task X, step X5a).
    std::vector<Redevelopment> redeveloped;
    // A raised floor or an erased building (which shifts the list) leaves the
    // room index stale; a demolition plans its movers' walks through it.
    bool indexStale = false;
    const auto freshIndex = [this, &indexStale] {
        if (indexStale) {
            rooms_ = RoomIndex(state_.city);
            indexStale = false;
        }
    };
    for (Project& project : state_.projects) {
        const bool demolishing = project.kind == ProjectKind::Demolish;
        Organization* owner = MutableOrganization(project.owner);
        if (owner != nullptr) {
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
            // lot fits the land without the old lot (task X, step X5a).
            const Frontage oldFrontage = building->frontage;
            NodeId node{};
            freshIndex();
            bool changed = false;
            ReviewDemolition(*building, project, changed, &node);
            cityChanged = cityChanged || changed;
            indexStale = indexStale || changed;
            if (project.reason == ProjectReason::Redevelopment &&
                buildingFor(project.building) == nullptr) {
                redeveloped.emplace_back(project.owner, node, oldFrontage);
            }
        } else {
            RaiseFloor(*building, project);
            --project.daysLeft;
            cityChanged = true;
            indexStale = true;
        }
    }
    freshIndex();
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
        cityChanged = true;
    }

    // Then the new sites. Homes first: the habitat takes the plot nearest
    // the middle, and a workplace the next one, so the two never share a
    // corner. The housing trust owns the homes nobody else owns; an
    // industry corporation owns the jobs.
    if (homesShortNow && housing_.IsValid()) {
        startSite(BuildingKind::Habitat, housing_, static_cast<std::uint32_t>(state_.settings.construction.habitatFloors), "Hab Block",
                  ProjectReason::HomesShort);
        cityChanged = true;
    } else if (bedsShortNow && housing_.IsValid() &&
               std::ranges::none_of(state_.projects, [&](const Project& project) {
                   const Building* site = buildingFor(project.building);
                   return site != nullptr && site->kind == BuildingKind::Habitat;
               })) {
        // Beds run short: a dormitory, one habitat at a time. It shares the
        // homes shortage's reason, which keeps the saved reasons as they were.
        startSite(BuildingKind::Habitat, housing_, static_cast<std::uint32_t>(state_.settings.construction.habitatFloors),
                  std::string_view{kDormitoryPrefix}, ProjectReason::HomesShort);
        cityChanged = true;
    }
    if (jobsShortNow) {
        // The corporation that owns a new workplace (Corporations.cpp).
        const EntityId employer = EmployerForNewWorkplace();
        if (employer.IsValid()) {
            startSite(BuildingKind::Workplace, employer, static_cast<std::uint32_t>(state_.settings.construction.workplaceFloors), "Work Yard",
                      ProjectReason::JobsShort);
            cityChanged = true;
        }
    }

    // The owner's rule for redevelopment, after the new-site decisions (task
    // S7c, spec step 2): each night, for one habitat at most, the oldest
    // first, while homes are short. It pushes a Demolish project only, which
    // neither the room index nor the view reads, so it sets no `cityChanged`.
    ReviewRedevelopment(homesShortNow);

    if (cityChanged) {
        // Rooms were added, and buildings: the index of rooms by kind and
        // the views of the city must follow.
        rooms_ = RoomIndex(state_.city);
        ++cityVersion_;
    }
}

}  // namespace mechapunk::sim
