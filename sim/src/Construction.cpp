// Buildings going up and down: `World::ReviewConstruction` pays a site the
// supplies it costs and a demolition the price it costs - counting into the
// project what it has paid so far - raises a site's floor or takes a
// demolition's floors down until the building is gone and its plot is free
// (task S7), ends a project whose nights are up - its office becoming an
// empty unit again (step D3d) - and starts a new habitat or workplace when
// homes or jobs have run short for a week, naming the shortage that started
// it.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <functional>
#include <limits>
#include <string>
#include <string_view>
#include <utility>

#include "ConstructionRules.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Construction.hpp"
#include "mechapunk/sim/Economy.hpp"
#include "mechapunk/sim/World.hpp"
#include "mechapunk/sim/architect/BuildingPlan.hpp"
#include "mechapunk/sim/architect/PlanRooms.hpp"

namespace mechapunk::sim {
using namespace construction;

// Runs at midnight after `SettleEconomy`, so tonight's statistics are already
// in `state_.history` and the supplies a site pays count into the new day's
// books, as do the sites this review starts and ends: their counts go into
// `state_.today`, which that day's `RecordStatistics` snapshots into its
// `DailyStats` at the next midnight. No random number is taken: the same city
// raises the same buildings on every machine (rule 1), and the saved random
// stream is left alone.
void World::ReviewConstruction() {
    // The city's buildings by id, the order `City::buildings` keeps.
    const auto buildingFor = [this](EntityId id) -> Building* {
        const auto found = std::ranges::lower_bound(state_.city.buildings, id, std::less{},
                                                    &Building::id);
        return found != state_.city.buildings.end() && found->id == id ? &*found
                                                                       : nullptr;
    };

    // The free plot nearest the middle of the grid, as an index into
    // `City::lots`, or `noPlot` when the city has none left: construction
    // takes land from the middle out, and a node's lowest free corner is
    // where the view puts the building that takes it (D1a: the buildings
    // at a node hold its first slots in id order), so consuming that one
    // lot keeps the saved plots true.
    constexpr std::size_t noPlot = std::numeric_limits<std::size_t>::max();
    const auto nearestLot = [this](BuildingKind kind) -> std::size_t {
        if (state_.city.nodes.empty()) {
            return noPlot;
        }
        // Zoning: homes on the west side, workplaces on the east, while plots
        // there are left; each side fills from the middle out.
        const Zoning zoning = ZoningOf(state_.city);
        const bool zoned = state_.settings.construction.zoning != 0;
        std::size_t best = noPlot;
        std::int64_t bestDistance = 0;
        for (const bool keepOut : {zoned, false}) {
            for (std::size_t index = 0; index != state_.city.lots.size(); ++index) {
                // A node id is its position in `City::nodes` (Ids.hpp).
                const CityNode& node = state_.city.nodes[state_.city.lots[index].node.value];
                if (keepOut && !zoning.Allows(kind, node)) {
                    continue;
                }
                const std::int64_t distance = zoning.DistanceSquared(node);
                if (best == noPlot || distance < bestDistance) {
                    best = index;
                    bestDistance = distance;
                }
            }
            if (best != noPlot) {
                break;
            }
        }
        return best;
    };

    // Starts a site: the building stands from the first night on the plot
    // the project consumes, its ground floor is the site office, and `daysLeft`
    // nights raise the floors above it. `reason` names the shortage that
    // started it, which the site's page shows and the save carries.
    const auto startSite = [this, &nearestLot](BuildingKind kind, EntityId owner,
                                               std::uint32_t floors,
                                               std::string_view prefix,
                                               ProjectReason reason) {
        const std::size_t plot = nearestLot(kind);
        if (plot == noPlot) {
            return;
        }
        const CityLot lot = state_.city.lots[plot];
        const EntityId id = state_.ids.Allocate();
        Building building{
            .id = id,
            .name = std::format("{} {}", prefix, id.value),
            .kind = kind,
            .entrance = lot.node,
            .floors = 1,
            // The style of the building it will be: the site is drawn as a
            // scaffold until it ends, and the final height is the ground floor
            // plus the `floors` nights it takes. A pure function of the id,
            // the kind and that height, so no draw from the random stream.
            // A rising dormitory site keeps `StyleOf`'s style until S6
            // replaces the plates with the architect's units (task S5a).
            .style = StyleOf(kind, id, floors + 1),
            .shift = kind == BuildingKind::Workplace ? kSiteShift : Shift{},
            .rooms = {},
        };
        // The lot the style's rules and a half-central corner give, as
        // generation gives its buildings (task S4a). The floor count the
        // style was read from: the lot is read once and does not move
        // while the site rises. (The plot is a `CityLot` above; this is
        // the building's own lot in meters.)
        const Lot siteLot = LotFor(kind, building.style, floors + 1, id, 0.5);
        building.lotWidth = siteLot.width;
        building.lotDepth = siteLot.depth;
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
        // The new id is the highest there is, so both lists stay sorted.
        state_.city.buildings.push_back(std::move(building));
        state_.city.lots.erase(state_.city.lots.begin() +
                               static_cast<std::ptrdiff_t>(plot));
        state_.projects.push_back({
            .building = id,
            .owner = owner,
            .daysLeft = floors,
            // The ground floor is finished the night the site starts.
            .floorsDone = 1,
            // Nothing paid yet: the review advances the sites going up before
            // it starts this one, so its first night's supplies come at the
            // next midnight.
            .costSoFar = 0,
            .reason = reason,
        });
        // The day the review ran into counts the site it started, beside the
        // supplies that day's sites pay: `RecordStatistics` snapshots these
        // books into that day's `DailyStats` at the next midnight.
        ++state_.today.projectsStarted;
    };

    // One floor of a site: the floor above those standing, read off the
    // architect's plan at the height the site will reach - a habitat's homes
    // (S5b) and a workplace's workspaces (S5c) alike.
    const auto raiseFloor = [this](Building& building, Project& project) {
        const std::uint32_t floor = building.floors;
        // The height the site will reach: the floors standing plus the
        // nights it has left, one floor a night.
        const std::uint32_t floors = building.floors + project.daysLeft;
        building.floors += 1;
        ++project.floorsDone;
        if (building.kind == BuildingKind::Habitat) {
            // The homes of the floor read off the architect's plan at the
            // height the site will reach, the way generation reads them
            // (S5b): the plan is read of the building as it will stand, a
            // copy at the target height, since `PlanParamsOf` reads the
            // floors. A rising dormitory keeps `StyleOf`'s style (task S5a),
            // so its read is forced to the lab's dorm the way generation
            // forces it. The demand is `HomeDemand()`, which a dorm's plan
            // ignores.
            Building target = building;
            target.floors = floors;
            const std::array<std::uint16_t, 4> demand = HomeDemand();
            // The night's very read goes on the building with the floor it cut
            // (task S6, step S6a), before a room of the plan is pushed; a site
            // rising the same night records its own read, and a dormitory's
            // plan ignores the demand just the same.
            building.floorDemand.push_back({.floor = floor, .demand = demand});
            KitParams plan = HabitatPlanParams(target, demand);
            if (IsDormitorySite(building)) {
                plan.style = LabStyle::Dorm;
                plan = Clamped(plan);
            }
            const LabInterior interior = PlanInterior(plan);
            // Only the floor being raised is kept of the plan's rooms - the
            // floors below stand and the ones above are not yet raised - and
            // they belong to the site's owner, as the old rule's rooms did.
            // The ground floor's shop units are ignored: a site keeps its
            // ground floor for its office alone.
            std::vector<Room> homes;
            std::vector<std::uint32_t> shopUnits;
            RoomsOfPlan(target, interior,
                        static_cast<std::uint32_t>(state_.settings.construction.baseRent),
                        static_cast<std::uint32_t>(state_.settings.city.dormRent),
                        state_.ids, homes, shopUnits);
            for (Room& home : homes) {
                if (home.floor == floor) {
                    home.owner = project.owner;
                    building.rooms.push_back(std::move(home));
                }
            }
        } else {
            // The workspaces of the floor read off the architect's plan at
            // the height the site will reach, the way the habitat branch
            // reads its homes (S5c): a copy at the target height, since
            // `WorkplacePlanParams` reads the floors. Only the floor being
            // raised is kept, owned by the site's owner; the floor's open
            // zones are the workspaces, their area over the desk area their
            // places, cut to the frames the view draws (`WorkspaceRoomsOfFloor`).
            Building target = building;
            target.floors = floors;
            const LabInterior interior = PlanInterior(WorkplacePlanParams(target));
            std::uint32_t named = 0;
            for (const Room& room : building.rooms) {
                if (room.kind == RoomKind::Workspace) {
                    ++named;
                }
            }
            // The plan holds only floors with rooms, each naming its floor;
            // the floor being raised may be absent (a machine floor holds none).
            for (const LabFloorPlan& plan : interior.floors) {
                if (plan.floor != floor) {
                    continue;
                }
                for (const std::size_t zone : WorkspaceRoomsOfFloor(target, plan)) {
                    building.rooms.push_back({
                        .id = state_.ids.Allocate(),
                        .name = std::format("Work Floor {}", ++named),
                        .kind = RoomKind::Workspace,
                        .floor = floor,
                        .capacity = WorkspaceCapacity(plan.units[zone],
                                                      static_cast<std::uint32_t>(
                                                          state_.settings.city.deskAreaSquareMeters)),
                        .owner = project.owner,
                    });
                }
                break;
            }
        }
    };

    // One night of a demolition: the top floors of the building come down,
    // up to `demolishFloorsPerNight` of them, and the rooms of the floors
    // that go go with them - along with the items whose place was one of
    // those rooms (an item a robot holds stays with the robot; what lives in
    // a building is task S7b-S7c's concern, and this step works on an empty
    // building). `floorDemand` is cut to the floors that stand, sorted by
    // floor as the list keeps them. When the last floor comes down the
    // building is erased and its plot returns to `City::lots`, the corner
    // the node's remaining buildings leave free - the node's buildings hold
    // its first corners in id order, so the free corners start at their
    // count, as generation lists the plots (City.cpp) - inserted so the list
    // keeps its node-then-corner order. Returns whether the building is
    // gone, so the project can end in this same pass: Validation refuses a
    // project that names a building that does not stand.
    const auto takeFloors = [this](Building& building) -> bool {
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
        return true;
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
    for (Project& project : state_.projects) {
        const bool demolishing = project.kind == ProjectKind::Demolish;
        Organization* owner = MutableOrganization(project.owner);
        if (owner != nullptr) {
            // The site's own books count what its owner was charged tonight:
            // `PaySupplies` (Money.cpp) moves the owner's sector's share of
            // the night's ask - half for the housing trust, nothing for an
            // industry corporation - out of the owner's credits, and those
            // credits are the amount added up here. Counting the difference
            // the call made, rather than the ask, keeps the site's cost equal
            // to money that really moved (rule 2: no new accounting path,
            // nothing counted twice). A demolition asks `demolitionCostNight`
            // instead of the site's supplies (task S7).
            const std::int64_t creditsBefore = owner->credits;
            PaySupplies(*owner,
                        demolishing ? state_.settings.construction.demolitionCostNight
                                    : state_.settings.construction.siteSuppliesNight);
            project.costSoFar += creditsBefore - owner->credits;
        }
        if (project.daysLeft == 0) {
            // A save may hold a site an older game left finished: nothing
            // is left to raise, and the review below drops it.
            continue;
        }
        Building* building = buildingFor(project.building);
        if (building == nullptr) {
            // ValidateWorldState refuses a project without its building.
            continue;
        }
        if (demolishing) {
            // The top floors come down. When the last one does, the project
            // ends in this same pass whatever nights `daysLeft` still
            // counted - the rate may have changed between the nights a
            // demolition runs, and the building is gone either way.
            const bool gone = takeFloors(*building);
            --project.daysLeft;
            if (gone) {
                project.daysLeft = 0;
            }
        } else {
            raiseFloor(*building, project);
            --project.daysLeft;
        }
        cityChanged = true;
    }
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
    std::erase_if(state_.projects,
                  [](const Project& project) { return project.daysLeft == 0; });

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

    if (cityChanged) {
        // Rooms were added, and buildings: the index of rooms by kind and
        // the views of the city must follow.
        rooms_ = RoomIndex(state_.city);
        ++cityVersion_;
    }
}

}  // namespace mechapunk::sim
