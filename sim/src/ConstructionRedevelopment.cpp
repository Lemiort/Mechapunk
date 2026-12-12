// The owner's rule for redevelopment (task S7c): each night, after the new
// sites, the oldest habitat whose owner sees a payback in rebuilding it goes
// down for a newer, higher one - at most one a night, the first that
// redevelops ending the rule - and when a redevelopment's demolition ends
// its nights, the Build site of the new floors starts on the plot the erased
// building's entrance stood on, the same pass. The estimate's floor draw is
// made for every candidate whether or not it redevelops, as `ReviewJobs`'
// driver draw is made all the same (Careers.cpp), so the saved random stream
// moves the same way on every machine (rule 1).

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <utility>
#include <vector>

#include "CityInternal.hpp"
#include "ConstructionRules.hpp"
#include "mechapunk/sim/Construction.hpp"
#include "mechapunk/sim/Economy.hpp"
#include "mechapunk/sim/Land.hpp"
#include "mechapunk/sim/World.hpp"
#include "mechapunk/sim/architect/BuildingPlan.hpp"
#include "mechapunk/sim/architect/PlanRooms.hpp"

namespace mechapunk::sim {
using namespace construction;

namespace {

// The grid's size, read off the saved nodes: generation pushes the grid's
// intersections row-major first (City.cpp), their coordinates running from
// the origin out, and `ReviewStreets` appends a ring's nodes after them, one
// block outside the grid's box - the first of them at a negative coordinate.
// The leading run at non-negative coordinates is the grid; its square root is
// the grid's size.
std::uint32_t GridSizeOf(const City& city) {
    std::size_t grid = 0;
    while (grid < city.nodes.size()) {
        const CityNode& node = city.nodes[grid];
        if (node.x < 0 || node.z < 0) {
            break;
        }
        ++grid;
    }
    if (grid == 0) {
        return 0;
    }
    return static_cast<std::uint32_t>(
        std::lround(std::sqrt(static_cast<double>(grid))));
}

}  // namespace

void World::StartRedevelopmentSites(
    const std::vector<Redevelopment>& redeveloped) {
    if (redeveloped.empty()) {
        return;
    }
    const std::uint32_t gridSize = GridSizeOf(state_.city);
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
        const EntityId owner = redevelopment.owner;
        const CityLot plot = redevelopment.plot;
        // The plot the erased building's entrance stood on, consumed as
        // `startSite` consumes a plot (Construction.cpp) - not the nearest
        // free one: the new site stands where the old one stood, before the
        // new-site decisions can take the plot with `plotsInOrder`.
        const auto lot = std::ranges::lower_bound(
            state_.city.lots, plot,
            [](const CityLot& a, const CityLot& b) {
                return std::pair{a.node.value, a.corner} <
                       std::pair{b.node.value, b.corner};
            });
        if (lot == state_.city.lots.end() ||
            lot->node.value != plot.node.value || lot->corner != plot.corner) {
            // The plot is not where the demolition left it; the site waits
            // for no plot, as `startSite` starts on no plot.
            continue;
        }
        // The floors the corner draws now: the decision's draw was the
        // estimate; the site's own floors are drawn as generation gives for
        // the corner's centrality then.
        const double centrality =
            city_build::Centrality(plot.node, gridSize) *
            city_build::Urbanity(residents);
        const std::uint32_t drawn = state_.random.UniformInt(
            city_build::Lerp(static_cast<std::uint32_t>(state_.settings.city.minFloors),
                             static_cast<std::uint32_t>(state_.settings.city.minCentralFloors), centrality),
            city_build::Lerp(static_cast<std::uint32_t>(state_.settings.city.maxFloors),
                             static_cast<std::uint32_t>(state_.settings.city.maxCentralFloors), centrality));
        const EntityId id = state_.ids.Allocate();
        const BuildingStyle style = StyleOf(BuildingKind::Habitat, id, drawn + 1);
        // The lot the style's rules and the corner's actual centrality give,
        // as generation gives its buildings (task S4a).
        const Lot siteLot = LotFor(BuildingKind::Habitat, style, drawn + 1, id,
                                   centrality);
        const std::uint32_t width = siteLot.width;
        const std::uint32_t depth = siteLot.depth;
        // The frontage the new building stands on (task X, step X5a): it keeps
        // the erased building's frontage when its lot fits the land without
        // the old lot, and `FindFrontage` searches near the old entrance
        // otherwise, reach 1. When no frontage fits, the site waits and the
        // plot is left free.
        std::optional<Frontage> frontage;
        if (redevelopment.oldFrontage.IsSet() &&
            land.Fits(LotRect(state_.city, redevelopment.oldFrontage, width,
                              depth))) {
            frontage = redevelopment.oldFrontage;
        } else {
            frontage = FindFrontage(state_.city, land, plot.node, width, depth,
                                    1);
        }
        if (!frontage.has_value()) {
            // No frontage fits the lot near the old entrance; the site waits
            // and the plot is left free.
            continue;
        }
        // The building's entrance stays on the plot's node - the old
        // building's entrance - as `startSite` keeps its plot's node (task X,
        // decision 5), so walking in the sim does not change. The plot
        // consumed is the old building's plot, so the new site stands where
        // the old one stood.
        state_.city.lots.erase(state_.city.lots.begin() +
                               static_cast<std::ptrdiff_t>(lot -
                                                           state_.city.lots.begin()));
        Building building{
            .id = id,
            .name = std::format("Hab Block {}", id.value),
            .kind = BuildingKind::Habitat,
            .entrance = plot.node,
            .floors = 1,
            // The style of the building it will be: the ground floor plus the
            // `drawn` nights it takes, as `startSite` and generation read it.
            .style = style,
            .shift = {},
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
        // The chronicle line: the old block came down and a new one rises on
        // its plot; the entry's account is the owner, it names no robot.
        Emit({.tick = state_.tick, .kind = EventKind::Redevelopment, .account = owner});
        ++state_.today.projectsStarted;
    }
}

void World::ReviewRedevelopment(bool homesShortNow) {
    if (!homesShortNow) {
        // No redevelopment without the shortage the nightly build reads.
        return;
    }
    const std::uint32_t gridSize = GridSizeOf(state_.city);
    const std::uint32_t residents = static_cast<std::uint32_t>(state_.robots.size());
    // The share of each market class that is let, counted as `HomeDemand`
    // counts it (HousingDemand.cpp): the homes of the class and the empty
    // ones, over every apartment of the city.
    std::array<std::int64_t, 4> homes{};
    std::array<std::int64_t, 4> empty{};
    for (const Building& building : state_.city.buildings) {
        for (const Room& apartment : building.rooms) {
            if (apartment.kind != RoomKind::Apartment) {
                continue;
            }
            const std::size_t kind = static_cast<std::size_t>(apartment.apartmentClass);
            if (kind < 2) {
                // `None` and `Dorm`: not homes the market sells.
                continue;
            }
            ++homes.at(kind - 2);
            empty.at(kind - 2) += ResidentsOf(apartment.id) == 0 ? 1 : 0;
        }
    }
    std::array<double, 4> share{};
    for (std::size_t kind = 0; kind < share.size(); ++kind) {
        share[kind] = homes[kind] > 0
                          ? static_cast<double>(homes[kind] - empty[kind]) /
                                static_cast<double>(homes[kind])
                          : 0.0;
    }
    // The oldest first: `City::buildings` is sorted by id, generation order.
    for (const Building& candidate : state_.city.buildings) {
        if (candidate.kind != BuildingKind::Habitat) {
            continue;
        }
        if (IsUnderConstruction(state_.projects, candidate.id)) {
            // A project stands over it already.
            continue;
        }
        // A candidate's apartment rooms are all owned by one organization: a
        // generated habitat's homes belong to the housing trust (Founding.cpp),
        // a robot-bought room disqualifies the building (Property.cpp).
        EntityId owner{};
        bool anyApartment = false;
        bool oneOwner = true;
        std::int64_t now = 0;
        for (const Room& room : candidate.rooms) {
            if (room.kind != RoomKind::Apartment) {
                continue;
            }
            anyApartment = true;
            if (!owner.IsValid()) {
                owner = room.owner;
            } else if (room.owner != owner) {
                oneOwner = false;
                break;
            }
            // Now: the occupied homes' rents, `RentFor`'s (Units.cpp).
            if (ResidentsOf(room.id) > 0) {
                now += RentFor(room);
            }
        }
        if (!anyApartment || !oneOwner) {
            continue;
        }
        const Organization* organization = FindOrganization(owner);
        if (organization == nullptr) {
            continue;
        }
        // The estimate's floor draw: the count generation gives for the
        // corner's centrality (`MakeHabitat`'s draw, CityBuildings.cpp), the
        // ground floor counted. The draw is made for every candidate whether
        // or not it redevelops, so the stream moves the same everywhere.
        const double centrality =
            city_build::Centrality(candidate.entrance, gridSize) *
            city_build::Urbanity(residents);
        const std::uint32_t drawn = state_.random.UniformInt(
            city_build::Lerp(static_cast<std::uint32_t>(state_.settings.city.minFloors),
                             static_cast<std::uint32_t>(state_.settings.city.minCentralFloors), centrality),
            city_build::Lerp(static_cast<std::uint32_t>(state_.settings.city.maxFloors),
                             static_cast<std::uint32_t>(state_.settings.city.maxCentralFloors), centrality));
        const std::uint32_t newFloors = drawn + 1;
        // New: the rent a night of the building the plot would take now, the
        // plan read the way `raiseFloor` reads (Construction.cpp) - a copy of
        // the candidate at the drawn height, the live `HomeDemand()`, the
        // dormitory forced to the lab's dorm - and each home's rent times the
        // share of its class let. The ids the read allocates are a throwaway's:
        // the estimate must not waste the world's counter.
        Building target = candidate;
        target.floors = newFloors;
        const std::array<std::uint16_t, 4> demand = HomeDemand();
        KitParams plan = HabitatPlanParams(target, demand);
        if (IsDormitorySite(candidate)) {
            plan.style = LabStyle::Dorm;
            plan = Clamped(plan);
        }
        const LabInterior interior = PlanInterior(plan);
        std::vector<Room> planHomes;
        std::vector<std::uint32_t> shopUnits;
        EntityIdAllocator throwaway;
        RoomsOfPlan(target, interior,
                    static_cast<std::uint32_t>(state_.settings.construction.baseRent),
                    static_cast<std::uint32_t>(state_.settings.city.dormRent),
                    throwaway, planHomes, shopUnits);
        double newRent = 0.0;
        for (const Room& home : planHomes) {
            const std::size_t kind = static_cast<std::size_t>(home.apartmentClass);
            if (kind < 2) {
                // `None` and `Dorm`: not homes the market sells.
                continue;
            }
            newRent += static_cast<double>(RentFor(home)) * share.at(kind - 2);
        }
        const std::int64_t newNightly = static_cast<std::int64_t>(std::lround(newRent));
        // The cost: the nights demolition takes x `demolitionCostNight`, the
        // new site's nights (the drawn floors less the ground floor) x
        // `siteSuppliesNight`, and the rent now forgone for those nights and
        // the notice.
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
        // The decision night pushes a Demolish project on the habitat, its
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
        // At most one habitat redevelops a night: the first that
        // redevelops ends the rule.
        return;
    }
}

}  // namespace mechapunk::sim
