// Where the sites start (task X, steps X7a and X7c2; the file task V3
// planned): `World::NodesInOrder` the nodes in the order construction tries
// them, `World::StartSite` a habitat or workplace site on the node the search
// finds, and `World::StartRedevelopmentSites` the Build sites of
// redevelopments whose demolition ended its nights - each rising as the kind
// the erased building stood as, on the erased building's entrance node, on no
// plot (task X, step X7c1), keeping its frontage when the new lot fits the
// land without the old lot (task X, step X5a). The rules that call them are
// in Construction.cpp and ConstructionRedevelopment.cpp.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "CityInternal.hpp"
#include "ConstructionRules.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Construction.hpp"
#include "mechapunk/sim/Land.hpp"
#include "mechapunk/sim/World.hpp"
#include "mechapunk/sim/architect/BuildingPlan.hpp"

namespace mechapunk::sim {
using namespace construction;

// The nodes in the order construction tries them: the ones in the kind's
// zone nearest the middle first, then every node, each pass nearest
// first (task X, step X7a). Every node stands as a candidate (task X,
// step X7c2): a node's free plot is the land its frontages leave, so a
// node whose frontage does not fit the free land is skipped and the next
// one tried. A node id is its position in `City::nodes` (Ids.hpp).
// REQ-167
// REQ-229
std::vector<std::size_t> World::NodesInOrder(BuildingKind kind) const {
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
}

// Starts a site: the building stands from the first night on the node
// the project consumes, its ground floor is the site office, and
// `daysLeft` nights raise the floors above it. `reason` names the
// shortage that started it, which the site's page shows and the save
// carries. The site stands on free land (task X, step X7a): each node in
// turn is searched for a frontage the lot fits at it (reach 0), and the
// first node whose frontage is found is the one consumed.
bool World::StartSite(BuildingKind kind, EntityId owner, std::uint32_t floors,
                      std::string_view prefix, ProjectReason reason,
                      std::optional<BuildingStyle> given, const Lot* lot) {
    const std::vector<std::size_t> order = NodesInOrder(kind);
    if (order.empty()) {
        return false;
    }
    // The id and lot are read once, before the land is searched (`LotFor`
    // hashes the id); a site that finds no node wastes the id.
    const EntityId id = state_.ids.Allocate();
    // A habitat rises at least as high as the land it is searched for
    // holds (`LeastHabitatFloors`, read at the first node tried), so the
    // owner's rule finds nothing to rebuild the day it stands.
    if (kind == BuildingKind::Habitat) {
        const NodeId first{static_cast<std::uint32_t>(order.front())};
        floors = std::max(floors, LeastHabitatFloors(state_, first) - 1);
    }
    // REQ-041
    const BuildingStyle style = given ? *given : StyleOf(kind, id, floors + 1);
    // The lot the style's rules and a half-central corner give, as
    // generation gives its buildings (task S4a). The lot is read once and
    // does not move while the site rises.
    const Lot siteLot = lot != nullptr ? *lot :
        LotFor(Building{.id = id, .name = std::string(prefix), .kind = kind, .style = style}, 0.5);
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
        return true;
    }
    // No land at any node for this lot.
    return false;
}

// REQ-144
void World::StartRedevelopmentSites(
    const std::vector<Redevelopment>& redeveloped) {
    if (redeveloped.empty()) {
        return;
    }
    const std::uint32_t residents = static_cast<std::uint32_t>(state_.robots.size());
    // The land of the city, every standing building's set frontage taken,
    // built once for this pass (task X, step X5a). The erased buildings are
    // already gone, so their lots are not taken here: the new building's lot
    // is checked against the land without them.
    LandMap land(state_.city);
    for (const Building& standing : state_.city.buildings) {
        if (standing.frontage.IsSet()) {
            land.Take(LotRect(state_.city, standing.frontage,
                              standing.lotWidth, standing.lotDepth));
        }
    }
    for (const Redevelopment& redevelopment : redeveloped) {
        // The kind the erased building stood as: the new site rises as it -
        // a habitat as before, a workplace as a Work Yard on the site shift
        // (task AI).
        // REQ-228
        const BuildingKind kind = redevelopment.kind;
        const EntityId owner = redevelopment.owner;
        // The entrance node the erased building stood on (task X, step
        // X7c1): the new site stands where the old one stood, on no plot -
        // the demolition inserted none, and none is consumed here.
        const NodeId node = redevelopment.node;
        // The floors the corner draws now: the decision's draw was the
        // estimate; the site's own floors are drawn as generation gives for
        // the corner's centrality then.
        const double centrality =
            CentralityOf(state_.city, node) *
            city_build::Urbanity(residents);
        const std::uint32_t drawn = state_.random.UniformInt(
            city_build::Lerp(static_cast<std::uint32_t>(state_.settings.city.minFloors),
                             static_cast<std::uint32_t>(state_.settings.city.minCentralFloors), centrality),
            city_build::Lerp(static_cast<std::uint32_t>(state_.settings.city.maxFloors),
                             static_cast<std::uint32_t>(state_.settings.city.maxCentralFloors), centrality));
        const EntityId id = state_.ids.Allocate();
        const BuildingStyle style = StyleOf(kind, id, drawn + 1);
        // The lot the style's rules and the corner's actual centrality give,
        // as generation gives its buildings (task S4a).
        const Lot siteLot = LotFor(Building{.id = id, .kind = kind, .style = style}, centrality);
        const std::uint32_t width = siteLot.width;
        const std::uint32_t depth = siteLot.depth;
        // The frontage the new building stands on (task X, step X5a): it keeps
        // the erased building's frontage when its lot fits the land without
        // the old lot and keeps the spoke clearance `FrontageOn` gives (task X,
        // step X4 - a workplace redevelopment's lot can be wider than the old
        // one's and reach past it), and `FindFrontage` searches near the old
        // entrance otherwise, reach 1. When no frontage fits, no site starts.
        std::optional<Frontage> frontage;
        if (redevelopment.oldFrontage.IsSet() &&
            land.Fits(LotRect(state_.city, redevelopment.oldFrontage, width,
                              depth)) &&
            FrontageKeepsSpokeClear(state_.city, redevelopment.oldFrontage,
                                    width)) {
            frontage = redevelopment.oldFrontage;
        } else {
            frontage = FindFrontage(state_.city, land, node, width, depth,
                                    1);
        }
        if (!frontage.has_value()) {
            // No frontage fits the lot near the old entrance; the new site is
            // not started.
            continue;
        }
        // The building stands where `EntranceOf` puts it - the edge end
        // nearer the lot (task X, step X7c2), as `StartSite` and generation
        // do - on the frontage found here. No plot is consumed (task X, step
        // X7c1).
        // The site's name, as `StartSite` takes its prefix: a habitat "Hab
        // Block" as before, a workplace "Work Yard" (task AI).
        const std::string_view prefix =
            kind == BuildingKind::Workplace ? "Work Yard" : "Hab Block";
        Building building{
            .id = id,
            .name = std::format("{} {}", prefix, id.value),
            .kind = kind,
            .entrance = EntranceOf(state_.city, *frontage, width),
            .floors = 1,
            // The style of the building it will be: the ground floor plus the
            // `drawn` nights it takes, as `StartSite` and generation read it.
            .style = style,
            .shift = kind == BuildingKind::Workplace ? kSiteShift : Shift{},
            .rooms = {},
        };
        building.lotWidth = width;
        building.lotDepth = depth;
        building.frontage = *frontage;
        // The office of the site, owned by the project's owner like its
        // floors, asking no rent.
        building.rooms.push_back({
            .id = state_.ids.Allocate(),
            .name = "Site Office",
            .kind = RoomKind::SiteOffice,
            .floor = 0,
            .capacity = static_cast<std::uint32_t>(state_.settings.construction.siteBuilders),
            .owner = owner,
        });
        // The new id is the highest there is, so both lists stay sorted.
        state_.city.buildings.push_back(std::move(building));
        // The new building stands on the land: its lot is taken here, so a
        // second redevelopment ending its nights in this same pass searches
        // the land the first leaves (task X, step X5a).
        land.Take(LotRect(state_.city, *frontage, width, depth));
        state_.projects.push_back({
            .building = id,
            .owner = owner,
            .daysLeft = drawn,
            // The ground floor is finished the night the site starts.
            .floorsDone = 1,
            // Nothing paid yet: the review advances the sites going up
            // before it starts this one.
            .costSoFar = 0,
            .reason = ProjectReason::Redevelopment,
            .kind = ProjectKind::Build,
        });
        // The chronicle line: the old block came down and a new one rises
        // where it stood; the entry's account is the owner, it names no robot.
        Emit({.tick = state_.tick, .kind = EventKind::Redevelopment, .account = owner});
        ++state_.today.projectsStarted;
    }
}

}  // namespace mechapunk::sim
