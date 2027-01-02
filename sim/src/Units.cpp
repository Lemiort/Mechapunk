// Prices and rents, and ground-floor units: closing, opening (venues,
// workspaces, police stations) and nightly review; venue price setting.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>
#include "mechapunk/sim/Economy.hpp"
#include "mechapunk/sim/World.hpp"

#include "CityFitOut.hpp"
#include "EconomyInternal.hpp"

namespace mechapunk::sim {
namespace {

}  // namespace

std::int64_t World::PriceOf(const Room& apartment) const {
    return RentFor(apartment) * static_cast<std::int64_t>(state_.settings.economy.priceNights);
}

std::int64_t World::RentFor(const Room& apartment) const {
    const auto kind = static_cast<std::size_t>(apartment.apartmentClass);
    if (apartment.apartmentClass == ApartmentClass::Dorm || kind < 2) {
        return apartment.rent;
    }
    return std::max<std::int64_t>(
        1, static_cast<std::int64_t>(apartment.rent) * state_.economy.rentPercent.at(kind - 2) / 100);
}

std::int64_t World::PriceAt(const Room& venue) const {
    const VenueRules* rules = FindVenueRules(venue.kind);
    return rules != nullptr ? PriceOfVisit(*rules, venue.pricePercent) : 0;
}

void World::CloseUnit(Room& room) {
    const RoomKind was = room.kind;
    // Its staff are laid off.
    for (Robot& robot : state_.robots) {
        if (robot.workspace != room.id) {
            continue;
        }
        robot.workspace = {};
        robot.jobLevel = 0;
        robot.performance = 0;
        robot.commuteAt = kNoCommute;
        Remember(robot, MemoryKind::LostJob, {}, room.id);
        if (robot.activity == RobotActivity::Resting) {
            PlanAtHome(robot);
        }
    }
    DropKeptJobs(room.id);
    room.kind = RoomKind::VacantStore;
    room.name = "Empty Unit";
    room.pricePercent = 100;
    room.visits = 0;
    room.quietNights = 0;
    ++cityVersion_;
    ++state_.today.venuesClosed;
    Emit({.tick = state_.tick, .kind = EventKind::UnitClosed, .room = room.id,
          .change = static_cast<std::int32_t>(was), .account = room.owner});
}

void World::OpenUnit(Room& room, RoomKind kind) {
    // City Hall opens a police station; a workspace goes to the corporation
    // owning most of its workplace's other workspaces; a venue to a robot
    // founding a firm for it or a firm with money to spare (VenueFirms.cpp),
    // and stays empty when there is neither.
    VenueOwner venueOwner;
    if (kind == RoomKind::PoliceStation) {
        room.owner = cityHall_;
    } else if (kind == RoomKind::Workspace) {
        std::unordered_map<std::uint64_t, std::uint32_t> held;
        for (const Room& other : rooms_.Find(room.id)->building->rooms) {
            if (other.kind == RoomKind::Workspace) {
                ++held[other.owner.value];
            }
        }
        EntityId owner;
        std::uint32_t most = 0;
        for (const Organization& organization : state_.economy.organizations) {
            const auto found = held.find(organization.id.value);
            const std::uint32_t count = found != held.end() ? found->second : 0;
            if (organization.sector == Sector::Industry && (!owner.IsValid() || count > most)) {
                owner = organization.id;
                most = count;
            }
        }
        if (owner.IsValid()) {
            room.owner = owner;
        }
    }
    const std::uint32_t was = room.capacity;
    if (IsHallKind(kind)) {
        // A hall keeps its seats and is called by its building.
        // REQ-254
        const Building& building = *rooms_.Find(room.id)->building;
        const auto number = std::ranges::find(building.rooms, room.id, &Room::id) - building.rooms.begin() + 1;
        venueOwner = ChooseVenueOwner(room, kind);
        if (!venueOwner.founder.IsValid() && !venueOwner.firm.IsValid()) {
            return;
        }
        room.name = IsWard(kind) ? city_build::WardName(kind, static_cast<std::size_t>(number)) : std::format("{} Hall {}", building.name, number);
    } else if (kind == RoomKind::PoliceStation) {
        room.name = "Police Station";
        room.capacity = 2;
    } else if (kind == RoomKind::CourierDepot) {
        room.capacity = DepotPlaces();
        venueOwner = ChooseVenueOwner(room, kind);
        if (!venueOwner.founder.IsValid() && !venueOwner.firm.IsValid()) {
            room.capacity = was;
            return;
        }
        room.name = "Courier Depot";
    } else if (const VenueRules* rules = FindVenueRules(kind)) {
        // REQ-336
        const Building& building = *rooms_.Find(room.id)->building;
        const std::optional<std::uint32_t> places = kind == RoomKind::Shop ? city_build::SupermarketPlaces(building, room) : std::nullopt;
        room.name = places ? std::format("{} Supermarket", building.name)
                           : std::string{VenueNames(kind)[state_.random.UniformInt(
                                 0, static_cast<std::uint32_t>(VenueNames(kind).size() - 1))]};
        room.capacity = places ? *places : state_.random.UniformInt(rules->minCapacity, rules->maxCapacity);
        venueOwner = ChooseVenueOwner(room, kind);
        if (!venueOwner.founder.IsValid() && !venueOwner.firm.IsValid()) {
            room.name = "Empty Unit";
            room.capacity = was;
            return;
        }
    } else if (const Building& building = *rooms_.Find(room.id)->building; building.style == BuildingStyle::Hospital) {
        room.name = std::format("Laboratory {}", std::ranges::find(building.rooms, room.id, &Room::id) - building.rooms.begin() + 1);
    } else {
        room.name = "Workshop";
        room.capacity = state_.random.UniformInt(static_cast<std::uint32_t>(state_.settings.venues.minWorkspaceStaff), static_cast<std::uint32_t>(state_.settings.venues.maxWorkspaceStaff));
    }
    room.kind = kind;
    room.pricePercent = 100;
    room.visits = 0;
    room.quietNights = 0;
    if (venueOwner.founder.IsValid()) {
        room.owner = FoundVenueFirm(venueOwner.founder, room, venueOwner.capital);
        promised_[room.owner.value] += venueOwner.capital;
    } else if (venueOwner.firm.IsValid()) {
        room.owner = venueOwner.firm;
        promised_[room.owner.value] += venueOwner.capital;
    }
    ++cityVersion_;
    ++state_.today.venuesOpened;
    Emit({.tick = state_.tick, .kind = EventKind::UnitOpened, .room = room.id,
          .account = room.owner});
}

void World::ReviewUnits() {
    promised_.clear();
    const std::uint64_t version = cityVersion_;
    // Rooms someone is in or on the way to stay as they are tonight.
    std::unordered_set<std::uint64_t> busy;
    std::unordered_map<std::uint64_t, std::uint32_t> staff;
    std::int64_t unemployed = 0;
    for (const Robot& robot : state_.robots) {
        busy.insert(robot.location.value);
        busy.insert(robot.destination.value);
        if (robot.workspace.IsValid()) {
            ++staff[robot.workspace.value];
        } else {
            ++unemployed;
        }
    }
    for (const Newcomer& newcomer : state_.expected) {
        ++staff[newcomer.robot.workspace.value];
    }
    const std::int64_t population = std::max<std::int64_t>(1, static_cast<std::int64_t>(state_.robots.size()));
    // City Hall keeps one police station per 2000 residents, opening more in
    // empty units as the city grows.
    std::int64_t stations = static_cast<std::int64_t>(rooms_.RoomsOfKind(RoomKind::PoliceStation).size());
    const std::int64_t unemployment = unemployed * 100 / population;
    std::int64_t depots = ReviewDepots(busy);  // How many it lacks (REQ-325).
    // How much each kind of venue is in demand: its average price, and
    // whether the city has any.
    std::map<RoomKind, std::pair<std::int64_t, std::int64_t>> demand;
    for (const RoomKind kind : VenueKinds()) {
        demand[kind] = {0, 0};
        for (const RoomRef& venue : rooms_.RoomsOfKind(kind)) {
            demand[kind].first += venue.room->pricePercent;
            ++demand[kind].second;
        }
    }
    // A kind the city lacks altogether is wanted most.
    const auto scoreOf = [&demand](RoomKind kind) -> std::int64_t {
        const auto [prices, count] = demand.at(kind);
        return count == 0 ? 1000 : prices / count;
    };
    const auto mostWanted = [&]() -> std::optional<RoomKind> {
        std::optional<RoomKind> best;
        std::int64_t bestScore = 0;
        for (const auto& [kind, sum] : demand) {
            if (IsHallKind(kind)) {
                continue;  // Only in a building of its own.
            }
            const std::int64_t score = scoreOf(kind);
            if (score >= static_cast<std::int64_t>(state_.settings.venues.inDemandPercent) && score > bestScore) {
                best = kind;
                bestScore = score;
            }
        }
        return best;
    };
    for (Building& building : state_.city.buildings) {
        // The empty units of a mall, a cinema or a theater open again on any
        // floor, as what the building is for.
        // REQ-254
        const std::optional<RoomKind> screens = HallKindOf(building.style);
        const bool forVisitors = screens || building.style == BuildingStyle::Mall;
        // So do a hospital's, as wards or workspaces, and its wards close on any.
        // REQ-369
        const bool hospital = building.style == BuildingStyle::Hospital;
        for (Room& room : building.rooms) {
            if (room.floor != 0 && !((forVisitors || hospital) && room.kind == RoomKind::VacantStore) && !(hospital && IsWard(room.kind))) {
                continue;
            }
            if (IsVenue(room.kind)) {
                const bool quiet = room.visits * 2 < room.capacity && room.pricePercent <= static_cast<std::uint32_t>(state_.settings.venues.quietPricePercent);
                room.quietNights = quiet ? room.quietNights + 1 : 0;
                if (room.quietNights >= static_cast<std::uint32_t>(state_.settings.venues.closeAfterNights) && !busy.contains(room.id.value)) {
                    // The city keeps its last ward of each kind and its last clinic.
                    // REQ-369 REQ-370
                    std::int64_t& open = demand[room.kind].second;
                    if ((IsWard(room.kind) || room.kind == RoomKind::Clinic) && open <= 1) {
                        continue;
                    }
                    demand[room.kind].first -= room.pricePercent;
                    --open;
                    CloseUnit(room);
                }
            } else if (IsWarehouse(room)) {
                continue;  // Closes when it does not pay (REQ-330).
            } else if (room.kind == RoomKind::Workspace && MakesGoods(room) &&
                       std::ranges::count_if(building.rooms, MakesGoods) == 1) {
                room.quietNights = 0;  // The hall is what a factory is for (REQ-324).
            } else if (room.kind == RoomKind::Workspace) {
                room.quietNights = staff[room.id.value] * 2 < room.capacity ? room.quietNights + 1 : 0;
                if (room.quietNights >= static_cast<std::uint32_t>(state_.settings.venues.closeAfterNights) && unemployment < static_cast<std::int64_t>(state_.settings.venues.lowUnemploymentPercent) &&
                    !busy.contains(room.id.value)) {
                    CloseUnit(room);
                }
            } else if (room.kind == RoomKind::VacantStore) {
                ++room.quietNights;
                if (state_.random.UniformInt(1, 100) > static_cast<std::uint32_t>(state_.settings.venues.openUnitPercent) || busy.contains(room.id.value)) {
                    continue;
                }
                if (hospital) {
                    const RoomKind ward = scoreOf(RoomKind::Ward) >= scoreOf(RoomKind::RepairWard) ? RoomKind::Ward : RoomKind::RepairWard;
                    if (scoreOf(ward) >= static_cast<std::int64_t>(state_.settings.venues.inDemandPercent)) {
                        OpenUnit(room, ward);
                        if (room.kind == ward) {
                            demand[ward].first += 100;
                            ++demand[ward].second;
                        }
                    } else if (unemployment >= static_cast<std::int64_t>(state_.settings.venues.highUnemploymentPercent)) {
                        OpenUnit(room, RoomKind::Workspace);
                    }
                    continue;
                }
                // A mall's supermarket opens as nothing else (REQ-336).
                const std::optional<RoomKind> hall = city_build::SupermarketPlaces(building, room) ? RoomKind::Shop : screens;
                // A hall waits for its kind to be worth its usual price again.
                const std::optional<RoomKind> wanted = !hall                   ? mostWanted()
                                                       : scoreOf(*hall) >= 100 ? hall
                                                                               : std::nullopt;
                if (!forVisitors && building.kind == BuildingKind::Workplace &&
                    unemployment >= static_cast<std::int64_t>(state_.settings.venues.highUnemploymentPercent)) {
                    OpenUnit(room, RoomKind::Workspace);
                } else if (!forVisitors && stations * 2000 < population) {
                    // City Hall takes the unit before any venue opens.
                    OpenUnit(room, RoomKind::PoliceStation);
                    ++stations;
                } else if (!forVisitors && depots > 0) {
                    OpenUnit(room, RoomKind::CourierDepot);
                    // Without a founder tonight there is none for the next unit.
                    depots = room.kind == RoomKind::CourierDepot ? depots - 1 : 0;
                    state_.trade.lateNights = room.kind == RoomKind::CourierDepot ? 0 : state_.trade.lateNights;
                } else if (wanted) {
                    OpenUnit(room, *wanted);
                    if (room.kind == *wanted) {
                        demand[*wanted].first += 100;
                        ++demand[*wanted].second;
                    }
                }
            }
        }
    }
    if (cityVersion_ != version) {
        // Kinds changed: the index of rooms by kind must follow.
        IndexRooms();
    }
    WindUpVenueFirms();
}

void World::SetPrices() {
    // A venue that had three times its places in guests asks more; one
    // that had fewer guests than places, less.
    for (Building& building : state_.city.buildings) {
        for (Room& room : building.rooms) {
            if (!IsVenue(room.kind)) {
                if (CanVisit(room.kind)) {
                    room.visits = 0;  // Counted by the day, and nothing follows from it.
                }
                continue;
            }
            if (room.visits >= static_cast<std::uint32_t>(state_.settings.venues.busyTurns) * room.capacity) {
                room.pricePercent = std::min(static_cast<std::uint32_t>(state_.settings.venues.maxPricePercent), room.pricePercent + static_cast<std::uint32_t>(state_.settings.venues.priceStep));
            } else if (room.visits < room.capacity) {
                room.pricePercent = std::max(static_cast<std::uint32_t>(state_.settings.venues.minPricePercent), room.pricePercent - static_cast<std::uint32_t>(state_.settings.venues.priceStep));
            }
            room.visits = 0;
        }
    }
    // Market rents follow how many homes of each class stand empty.
    const auto [homes, empty] = CountMarketHomes();
    for (std::size_t kind = 0; kind < homes.size(); ++kind) {
        if (homes[kind] == 0) {
            continue;
        }
        std::int64_t& rent = state_.economy.rentPercent[kind];
        const std::int64_t vacancy = empty[kind] * 100 / homes[kind];
        if (vacancy < static_cast<std::int64_t>(state_.settings.venues.tightVacancyPercent)) {
            rent = std::min(static_cast<std::int64_t>(state_.settings.venues.maxRentPercent), rent + 1);
        } else if (vacancy > static_cast<std::int64_t>(state_.settings.venues.looseVacancyPercent)) {
            rent = std::max(static_cast<std::int64_t>(state_.settings.venues.minRentPercent), rent - 1);
        }
    }
}

std::int64_t World::UpkeepOf(const Room& apartment) const {
    return RentFor(apartment) * static_cast<std::int64_t>(state_.settings.economy.upkeepPercent) / 100;
}

}  // namespace mechapunk::sim
