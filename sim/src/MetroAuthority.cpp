// World::ReviewMetroAuthority: a growing town gets its Metro Authority with its
// first metro line, and each line a depot with a crew room, where its drivers
// change shifts. The authority's capital is lent by the central bank, which is
// where the money comes from. A depot is raised on free land along the line's
// street, at the node nearest its first station (task X, step X7c1); the
// view puts the trains' shed on its roof and turns a track off the line into
// it. While no node of the line's street fits the depot the review tries again
// the next night: a ring of streets the town grows opens land at both ends of
// it. Its drivers are hired as any staff are; robots out of work and newcomers
// take an empty place in a crew room before any other job (Careers.cpp,
// LifeCycle.cpp).

#include <algorithm>
#include <cstdlib>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>

#include "mechapunk/sim/Construction.hpp"
#include "mechapunk/sim/TrackLaying.hpp"
#include "mechapunk/sim/World.hpp"

namespace mechapunk::sim {

void World::ReviewTrains() {
    Organization* hall = MutableOrganization(cityHall_);
    const std::vector<MetroLine>& lines = metro_.Lines();
    if (hall == nullptr || lines.empty()) {
        return;
    }
    const MetroSettings& settings = state_.settings.metro;
    bool changed = false;
    for (std::size_t index = 0; index < lines.size() && index < state_.city.lines.size(); ++index) {
        TransitLine& line = state_.city.lines[index];
        const std::uint32_t trains = lines[index].trains;
        const bool crowded = static_cast<std::int64_t>(line.crowdedYesterday) >
                             settings.crowdedPerTrain * static_cast<std::int64_t>(trains);
        // The headway the extra train leaves, at least 1.5 minutes.
        const bool room = lines[index].roundTripMinutes / static_cast<double>(trains + 1) > 1.5;
        if (!crowded || !room || hall->credits < settings.trainCost) {
            continue;
        }
        // City Hall pays the supply market, as it does for stations.
        hall->credits -= settings.trainCost;
        hall->today.supplies += settings.trainCost;
        state_.economy.supplyMarket += settings.trainCost;
        state_.today.supplies += settings.trainCost;
        state_.today.publicSpending += settings.trainCost;
        line.trains = trains + 1;
        line.crowdedYesterday = 0;
        // A siding for the new train, and a place in the crew room for its driver.
        if (line.depot.IsValid()) {
            TakeUpDepotTrack(state_.city, static_cast<std::uint32_t>(index));
            LayDepotTrack(state_.city, static_cast<std::uint32_t>(index));
            for (Building& building : state_.city.buildings) {
                if (building.id != line.depot) {
                    continue;
                }
                for (Room& room : building.rooms) {
                    if (room.kind == RoomKind::CrewRoom) {
                        room.capacity = std::max<std::uint32_t>(2, line.trains);
                    }
                }
            }
        }
        changed = true;
    }
    if (changed) {
        RefreshTransit();
        rooms_ = RoomIndex(state_.city);
    }
}

void World::ReviewMetroAuthority() {
    const std::vector<MetroLine>& lines = metro_.Lines();
    if (lines.empty() || (state_.settings.metro.minBuildings == 0 && state_.settings.city.plannedMetro == 0)) {
        return;
    }
    Economy& economy = state_.economy;
    if (!transit_.IsValid()) {
        EntityId bank;
        for (const Organization& organization : economy.organizations) {
            if (organization.kind == OrganizationKind::Bank) {
                bank = organization.id;
                break;
            }
        }
        if (!bank.IsValid() || !cityHall_.IsValid() || !centralBank_.IsValid()) {
            return;
        }
        const EntityId id = state_.ids.Allocate();
        economy.organizations.push_back({.id = id,
                                         .name = "Metro Authority",
                                         .kind = OrganizationKind::Corporation,
                                         .sector = Sector::Transit,
                                         .owners = {{.owner = cityHall_, .shares = 100}},
                                         .bank = bank});
        IndexEconomy();
        // Capital as the first founding gives the authority, but lent: the
        // central bank creates it.
        Lend(centralBank_, id,
             1000 + (static_cast<std::int64_t>(state_.robots.size()) / 2));
        Emit({.tick = state_.tick, .kind = EventKind::CorporationFounded, .account = id});
    }

    // A depot for every line that has none; lines numbered anew when another
    // opens keep theirs (LineDepots).
    const std::vector<EntityId> depots = LineDepots(state_.city, metro_);
    auto built = static_cast<std::size_t>(std::ranges::count_if(state_.city.buildings, IsDepot));
    bool changed = false;
    // The land as it stands (task X, step X5b2): a depot is raised on a
    // frontage's lot that fits the free land, and takes its rectangle as it
    // stands, so the next depot finds the land around this one free.
    LandMap land = LandOf(state_.city);
    for (std::size_t line = 0; line < lines.size(); ++line) {
        if (depots[line].IsValid()) {
            continue;
        }
        const CityNode& first =
            state_.city.nodes[state_.city.stations[lines[line].stations.front()].node.value];
        // The candidate nodes (task X, step X7c1): every node on the line's
        // street where the depot's track fits and a frontage is found on free
        // land, no plot counted - the depot stands on the land, not on a
        // corner, and is chosen from the nodes, never from the plots. The
        // nodes are walked in id order and the one nearest the first station
        // wins, ties to the first (rule 1).
        std::optional<NodeId> chosen;
        std::optional<Frontage> frontage;
        std::int64_t nearest = 0;
        for (const CityNode& at : state_.city.nodes) {
            const NodeId node = at.id;
            if (!OnLineStreet(state_.city, static_cast<std::uint32_t>(line), node)) {
                continue;
            }
            // A candidate stands on free land along the line's street (task X,
            // step X5b2): the depot is raised on the frontage's lot, which
            // must fit the land no building has taken.
            const std::optional<Frontage> found =
                DepotFrontageAt(state_.city, land, static_cast<std::uint32_t>(line), node);
            if (!found || !DepotTrackFits(state_.city, static_cast<std::uint32_t>(line), node)) {
                continue;
            }
            const std::int64_t distance = std::abs(static_cast<std::int64_t>(at.x) - first.x) +
                                          std::abs(static_cast<std::int64_t>(at.z) - first.z);
            if (!chosen.has_value() || distance < nearest) {
                chosen = node;
                frontage = found;
                nearest = distance;
            }
        }
        if (!chosen.has_value()) {
            continue;  // No node on the line's street fits tonight.
        }
        const EntityId id = state_.ids.Allocate();
        Building depot{.id = id,
                       .name = std::format("Metro Depot {}", ++built),
                       .kind = BuildingKind::Workplace,
                       .entrance = *chosen,
                       .floors = 1,
                       .style = StyleOf(BuildingKind::Workplace, id, 1),
                       .shift = {},
                       .rooms = {},
                       // The depot stands on its frontage's lot (task X, step
                       // X5b2); its entrance stays the candidate node.
                       .frontage = *frontage};
        Room crew{.id = state_.ids.Allocate(),
                  .name = std::format("Crew Room {}", built),
                  .kind = RoomKind::CrewRoom,
                  .floor = 0,
                  .capacity = std::max<std::uint32_t>(2, lines[line].trains)};
        crew.owner = transit_;
        crew.pricePercent = 100;
        depot.rooms.push_back(std::move(crew));
        // The new id is the highest there is, so the list stays sorted.
        state_.city.buildings.push_back(std::move(depot));
        // `City::lots` is still kept up to date (task X, step X7a's pattern):
        // the chosen node's lowest free corner - its first plot in the list,
        // which is sorted by node and then corner - is erased when the node
        // has one, so no free plot lies under the depot's building and
        // validation's free-plot check still passes.
        const auto plot = std::ranges::find_if(
            state_.city.lots,
            [chosen](const CityLot& lot) { return lot.node == *chosen; });
        if (plot != state_.city.lots.end()) {
            state_.city.lots.erase(plot);
        }
        // The depot's lot stands on the land now (task X, step X5b2): its
        // rectangle is taken, so a depot raised later finds the land free
        // around this one. A depot is raised with a building's default lot,
        // as DepotFrontageAt sized the frontage.
        const Building defaults{};
        land.Take(LotRect(state_.city, *frontage, defaults.lotWidth, defaults.lotDepth));
        state_.city.lines.at(line).depot = id;
        LayDepotTrack(state_.city, static_cast<std::uint32_t>(line));
        changed = true;
    }
    if (changed) {
        metro_ = Metro(state_.city);  // The new depot's track: trains leave by it.
        rooms_ = RoomIndex(state_.city);
        ++cityVersion_;
    }
}

}  // namespace mechapunk::sim
