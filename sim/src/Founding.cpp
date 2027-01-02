// World::FoundEconomy: the city's organizations, who owns what, and the
// starting money; IndexEconomy rebuilds lookups after loading.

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

#include "EconomyInternal.hpp"

namespace mechapunk::sim {
namespace {

constexpr std::uint64_t kEconomyStream = 7;

constexpr std::array<std::string_view, 12> kIndustryNames{
    "Kessler", "Omni", "Vortek", "Hexa", "Ironclad", "Synthex",
    "Chrome", "Atlas", "Raijin", "Brassworks", "Quantum", "Meridian"};

constexpr std::array<std::string_view, 8> kIndustryKinds{
    "Dynamics", "Forge", "Works", "Systems", "Industries", "Fabrication",
    "Logistics", "Robotics"};

constexpr std::array<std::string_view, 6> kChainNames{
    "Neon", "Volt", "Rust", "Static", "Glow", "Byte"};

constexpr std::array<std::string_view, 6> kCourierNames{
    "Fleetfoot Couriers", "Last Mile", "Second Wind", "Swift Satchel", "Night Post", "Door to Door"};

constexpr std::array<std::string_view, 3> kBankNames{
    "First Chrome Bank", "Ironside Savings", "Neon Credit Union"};

std::string_view ChainKind(RoomKind kind) {
    switch (kind) {
        case RoomKind::Bar: return "Taps";
        case RoomKind::Diner: return "Noodle Co.";
        case RoomKind::ChargingBay: return "Charge";
        case RoomKind::RepairWard: return "Repairs";
        case RoomKind::Ward: return "Hospitals";
        case RoomKind::Arcade: return "Arcades";
        case RoomKind::Shop: return "Goods";
        case RoomKind::Clinic: return "Clinics";
        case RoomKind::BlackMarket: return "Syndicate";
        case RoomKind::Cinema: return "Screens";
        case RoomKind::Theater: return "Stagecraft";
        default: return "Holdings";
    }
}

}  // namespace

// REQ-045
void World::FoundEconomy(std::uint64_t seed, bool founders) {
    Pcg32 random = Pcg32::FromSeed(seed, kEconomyStream);
    Economy& economy = state_.economy;
    const auto found = [&](std::string name, OrganizationKind kind, Sector sector) -> Organization& {
        economy.organizations.push_back(
            {.id = state_.ids.Allocate(), .name = std::move(name), .kind = kind, .sector = sector});
        return economy.organizations.back();
    };
    // A seed town (task K) starts with one bank and no Metro Authority; the
    // metro and its authority come when the town has spread.
    const bool seedTown = state_.settings.city.seedTown != 0;
    found("Central Reserve", OrganizationKind::CentralBank, Sector::Banking);
    std::vector<std::size_t> banks;
    for (const std::string_view name : kBankNames) {
        if (seedTown && !banks.empty()) {
            break;
        }
        banks.push_back(economy.organizations.size());
        found(std::string{name}, OrganizationKind::Bank, Sector::Banking);
    }
    found("Habitat Trust", OrganizationKind::Corporation, Sector::Housing);
    found("City Hall", OrganizationKind::Government, Sector::Government);
    found("Gridline Power & Water", OrganizationKind::Corporation, Sector::Utilities);
    if (!seedTown) {
        found("Metro Authority", OrganizationKind::Corporation, Sector::Transit);
    }

    // Industry: corporations of about four workplaces each.
    std::vector<Building*> workplaces;
    // Metro depots belong to the Metro Authority, not to industry.
    for (Building& building : state_.city.buildings) {
        const bool depot = std::ranges::all_of(building.rooms, [](const Room& room) {
            return room.kind == RoomKind::CrewRoom;
        });
        if (building.kind == BuildingKind::Workplace && !depot) {
            workplaces.push_back(&building);
        }
    }
    const std::size_t corporations =
        std::clamp<std::size_t>(workplaces.size() / 4, 1, kIndustryNames.size() * 2);
    const std::size_t firstIndustry = economy.organizations.size();
    for (std::size_t index = 0; index < corporations; ++index) {
        found(std::format("{} {}", kIndustryNames.at(index % kIndustryNames.size()),
                          kIndustryKinds.at((index + (index / kIndustryNames.size())) %
                                            kIndustryKinds.size())),
              OrganizationKind::Corporation, Sector::Industry);
    }
    for (std::size_t index = 0; index < workplaces.size(); ++index) {
        // A random corporation for each, but every corporation gets one.
        const std::size_t owner =
            index < corporations
                ? index
                : random.UniformInt(0, static_cast<std::uint32_t>(corporations - 1));
        Organization& corporation = economy.organizations[firstIndustry + owner];
        for (Room& room : workplaces[index]->rooms) {
            room.owner = corporation.id;
            // Three days of base wages to start with.
            corporation.credits += 3 * static_cast<std::int64_t>(room.capacity) *
                                   workplaces[index]->shift.wage;
        }
    }

    // Venues of a staged world: many small chain firms, two venues each at
    // most, so no kind starts in one or two hands. A generated city hands its
    // venue rooms to robot founders instead, below (task Y).
    if (!founders) {
        std::unordered_map<std::uint8_t, std::vector<Room*>> venues;
        for (Building& building : state_.city.buildings) {
            for (Room& room : building.rooms) {
                if (IsVenue(room.kind)) {
                    venues[static_cast<std::uint8_t>(room.kind)].push_back(&room);
                }
            }
        }
        std::size_t chain = 0;
        for (const RoomKind kind : VenueKinds()) {
            const auto rooms = venues.find(static_cast<std::uint8_t>(kind));
            if (rooms == venues.end()) {
                continue;
            }
            const std::size_t chains = (rooms->second.size() + 1) / 2;
            const std::size_t first = economy.organizations.size();
            for (std::size_t index = 0; index < chains; ++index) {
                const std::size_t name = chain++;
                const std::string_view prefix = kChainNames.at(name % kChainNames.size());
                found(name < kChainNames.size()
                          ? std::format("{} {}", prefix, ChainKind(kind))
                          : std::format("{} {} {}", prefix, ChainKind(kind), (name / kChainNames.size()) + 1),
                      OrganizationKind::Corporation, Sector::Venues);
            }
            for (std::size_t index = 0; index < rooms->second.size(); ++index) {
                Organization& owner = economy.organizations[first + (index % chains)];
                rooms->second[index]->owner = owner.id;
                owner.credits += 100;
            }
        }
    }

    // A courier company for each depot the city starts with.
    // REQ-325
    std::size_t couriers = 0;
    for (Building& building : state_.city.buildings) {
        for (Room& room : building.rooms) {
            if (room.kind == RoomKind::CourierDepot) {
                const std::string_view name = kCourierNames.at(couriers % kCourierNames.size());
                Organization& firm = found(couriers < kCourierNames.size() ? std::string{name} : std::format("{} {}", name, (couriers / kCourierNames.size()) + 1),
                                           OrganizationKind::Corporation, Sector::Delivery);
                firm.credits += CapitalFor(room, room.kind);
                room.owner = firm.id;
                ++couriers;
            }
        }
    }

    // The city's housing office owns the dorms everyone starts in; the
    // trust owns every other apartment, to let or sell.
    const auto trustIt = std::ranges::find_if(
        economy.organizations, [](const Organization& organization) {
            return organization.sector == Sector::Housing;
        });
    const EntityId trust = trustIt->id;
    const auto officeIt = std::ranges::find_if(
        economy.organizations, [](const Organization& organization) {
            return organization.kind == OrganizationKind::Government;
        });
    const EntityId office = officeIt->id;
    for (Building& building : state_.city.buildings) {
        for (Room& room : building.rooms) {
            if (room.kind == RoomKind::Apartment) {
                room.owner = room.apartmentClass == ApartmentClass::Dorm ? office : trust;
            }
        }
    }

    // City Hall owns every police station and civic building; the Metro Authority owns every
    // crew room.
    const auto transitIt = std::ranges::find_if(
        economy.organizations, [](const Organization& organization) {
            return organization.sector == Sector::Transit;
        });
    const EntityId transit = transitIt->id;
    for (Building& building : state_.city.buildings) {
        for (Room& room : building.rooms) {
            if (room.kind == RoomKind::PoliceStation || building.kind == BuildingKind::Civic) {
                room.owner = office;
            } else if (room.kind == RoomKind::CrewRoom) {
                room.owner = transit;
            }
        }
    }

    // Starting money: robots' savings, and capital for every organization.
    const auto population = static_cast<std::int64_t>(state_.robots.size());
    for (Organization& organization : economy.organizations) {
        switch (organization.sector) {
            case Sector::Housing:
            case Sector::Utilities:
            case Sector::Transit:
            case Sector::Government:
                organization.credits += 1000 + (population / 2);
                break;
            case Sector::Banking:
                organization.credits = organization.kind == OrganizationKind::Bank
                                           ? static_cast<std::int64_t>(state_.settings.economy.bankFloor) + (population * 4)
                                           : 0;
                break;
            default:
                break;
        }
    }
    // REQ-047
    // A seed town's industry, venue chains and bank are not handed their
    // capital: robots buy shares in them below, and the central bank lends a
    // bank what the shares leave short.
    std::vector<std::pair<EntityId, std::int64_t>> capital;
    const auto sold = [](const Organization& organization) {
        return organization.kind == OrganizationKind::Bank ||
               (organization.kind == OrganizationKind::Corporation &&
                (organization.sector == Sector::Industry ||
                 organization.sector == Sector::Venues || organization.sector == Sector::Delivery));
    };
    if (seedTown) {
        for (Organization& organization : economy.organizations) {
            if (sold(organization)) {
                capital.emplace_back(organization.id, organization.credits);
                organization.credits = 0;
            }
        }
    }
    std::int64_t savings = 0;
    for (Robot& robot : state_.robots) {
        savings += robot.credits;
        robot.bank = economy.organizations.at(banks.at(
            random.UniformInt(0, static_cast<std::uint32_t>(banks.size() - 1)))).id;
    }
    const EntityId central = economy.organizations.front().id;
    for (Organization& organization : economy.organizations) {
        organization.bank = organization.kind == OrganizationKind::Corporation ||
                                    organization.kind == OrganizationKind::Government
                                ? economy.organizations.at(banks.at(random.UniformInt(
                                      0, static_cast<std::uint32_t>(banks.size() - 1)))).id
                                : (organization.kind == OrganizationKind::Bank ? central : EntityId{});
        economy.created += organization.credits;
        if (organization.credits > 0) {
            economy.emissions.push_back({.tick = state_.tick,
                                         .account = organization.id,
                                         .amount = organization.credits,
                                         .reason = EmissionReason::Founding});
        }
    }
    economy.created += savings;
    economy.emissions.push_back(
        {.tick = state_.tick, .account = {}, .amount = savings, .reason = EmissionReason::Founding});

    // One founder per venue room (task Y): a generated city hands every venue
    // room to a random robot that can afford its capital — robots hold their
    // starting credits and their jobs by now. A founder that already holds an
    // open venue firm from an earlier room adds the room to it instead of
    // founding another. The founder keeps its pocket money and pays the capital
    // into the firm; the bank lends what the pocket, the capital and the
    // savings cannot cover, so money only moves between accounts and still adds
    // up. Rooms nobody can afford are deferred to a second pass, so the firms
    // the first pass founds exist before the fallback looks for one: the
    // debt-free venue firm with the most credits to spare takes the room, and
    // when there is no such firm the unit stays empty and its staff are laid
    // off. It runs after the starting money is booked, so the lending and the
    // payment are not double-counted with the booking above.
    // REQ-187
    if (founders) {
        std::vector<Room*> venueRooms;
        for (Building& building : state_.city.buildings) {
            for (Room& room : building.rooms) {
                if (IsVenue(room.kind)) {
                    venueRooms.push_back(&room);
                }
            }
        }
        // Pass 1: every room a robot can afford gets a founder robot, which
        // founds a firm or adds the room to one it holds. The rooms nobody can
        // afford are deferred to pass 2, so the firms found here exist before
        // the fallback looks for one.
        std::vector<Room*> deferred;
        for (Room* venue : venueRooms) {
            Room& room = *venue;
            const RoomKind kind = room.kind;
            const std::int64_t capital = CapitalFor(room, kind);
            // Robots that can pay the capital plus the pocket money they keep
            // out of credits, savings and the debt they may take on their wage.
            // Those that already hold an open venue firm may only add the room
            // to it.
            std::vector<EntityId> starters;
            std::vector<EntityId> expanders;
            for (const Robot& robot : state_.robots) {
                if (!robot.workspace.IsValid() || !robot.bank.IsValid()) {
                    continue;  // Jobless: no wage to borrow against.
                }
                const Loan* loan = LoanOf(robot.id);
                const std::int64_t owed = loan != nullptr ? loan->owed : 0;
                const std::int64_t borrowable = std::max<std::int64_t>(
                    0, static_cast<std::int64_t>(state_.settings.economy.robotDebtShifts) * WageOf(robot) - owed);
                if (robot.credits + robot.savings + borrowable < capital + PocketOf(robot)) {
                    continue;
                }
                const bool holdsFirm = std::ranges::any_of(
                    economy.organizations, [&](const Organization& each) {
                        return IsOpen(each) && each.kind == OrganizationKind::Corporation &&
                               each.sector == Sector::Venues &&
                               std::ranges::contains(each.owners, robot.id, &Share::owner);
                    });
                (holdsFirm ? expanders : starters).push_back(robot.id);
            }
            if (starters.empty() && expanders.empty()) {
                deferred.push_back(venue);  // Nobody can afford it: pass 2.
                continue;
            }
            const auto pick = [&](std::vector<EntityId>& pool) {
                return pool.at(random.UniformInt(0, static_cast<std::uint32_t>(pool.size() - 1)));
            };
            const bool foundNew = !starters.empty();
            const EntityId founderId = foundNew ? pick(starters) : pick(expanders);
            Robot& founder = *MutableRobot(founderId);
            const std::uint32_t shares =
                static_cast<std::uint32_t>(std::max<std::int64_t>(1, capital / kCreditsPerShare));
            EntityId firm;
            if (foundNew) {
                // The newest id is the highest, so the list stays sorted.
                firm = state_.ids.Allocate();
                economy.organizations.push_back(
                    {.id = firm,
                     .name = std::format("{}'s {}", founder.name, Title(FindVenueRules(kind)->label)),
                     .kind = OrganizationKind::Corporation,
                     .sector = Sector::Venues,
                     .owners = {{.owner = founder.id, .shares = shares}},
                     .bank = founder.bank,
                     .founder = founder.id,
                     .foundedAt = state_.tick});
            } else {
                // The room joins the firm the founder already holds.
                for (Organization& each : economy.organizations) {
                    if (!IsOpen(each) || each.kind != OrganizationKind::Corporation ||
                        each.sector != Sector::Venues) {
                        continue;
                    }
                    const auto owned = std::ranges::find(each.owners, founderId, &Share::owner);
                    if (owned != each.owners.end()) {
                        owned->shares += shares;
                        firm = each.id;
                        break;
                    }
                }
            }
            // The founder keeps its pocket money and pays the capital in: it
            // draws its savings, the bank lends the rest, then the payment goes
            // through. The founder keeps its job; the firm's staff work the new
            // room.
            const std::int64_t pocket = PocketOf(founder);
            const std::int64_t target = capital + pocket;
            if (founder.credits < target) {
                Withdraw(founder, target - founder.credits);
                if (const std::int64_t shortfall = target - founder.credits; shortfall > 0) {
                    Lend(founder.bank, founder.id, shortfall);
                }
            }
            Pay(founder.id, firm, capital);
            room.owner = firm;
        }
        // Pass 2: the rooms nobody could afford fall back to the debt-free
        // venue firm with the most credits to spare beyond twice its reserve,
        // without paying capital (as OpenUnit does); when there is no such firm
        // the unit stays empty and its staff are laid off. The commute loop
        // after FoundEconomy plans the days of the jobless.
        // REQ-185
        bool emptyUnits = false;
        for (Room* venue : deferred) {
            Room& room = *venue;
            EntityId firm;
            std::int64_t most{};
            for (const Organization& each : economy.organizations) {
                if (!IsOpen(each) || each.kind != OrganizationKind::Corporation ||
                    each.sector != Sector::Venues || LoanOf(each.id) != nullptr) {
                    continue;
                }
                const std::int64_t spare = each.credits - (2 * ReserveOf(each));
                if (!firm.IsValid() || spare > most) {
                    firm = each.id;
                    most = spare;
                }
            }
            if (firm.IsValid()) {
                room.owner = firm;
            } else {
                // Stay empty: back to an empty unit, and its staff are laid off.
                for (Robot& robot : state_.robots) {
                    if (robot.workspace != room.id) {
                        continue;
                    }
                    robot.workspace = {};
                    robot.jobLevel = 0;
                    robot.performance = 0;
                    robot.commuteAt = kNoCommute;
                }
                DropKeptJobs(room.id);
                room.kind = RoomKind::VacantStore;
                room.name = "Empty Unit";
                room.pricePercent = 100;
                room.visits = 0;
                room.quietNights = 0;
                room.owner = {};
                emptyUnits = true;
            }
        }
        if (emptyUnits) {
            // Room kinds changed, so the index that caches them is rebuilt,
            // as ReviewUnits does when units open and close.
            IndexRooms();
        }
    }

    // Owners: one to three robots or banks for every corporation and bank.
    for (Organization& organization : economy.organizations) {
        if (organization.kind == OrganizationKind::CentralBank ||
            organization.kind == OrganizationKind::Government) {
            continue;  // Public: nobody's to own.
        }
        if (organization.founder.IsValid()) {
            continue;  // A founder robot owns its firm outright (task Y).
        }
        if (seedTown && sold(organization)) {
            continue;  // Its owners are the robots that buy its shares.
        }
        const std::uint32_t owners = random.UniformInt(1, 3);
        for (std::uint32_t index = 0; index < owners; ++index) {
            EntityId owner;
            if (organization.kind == OrganizationKind::Corporation &&
                random.UniformInt(1, 100) <= 25) {
                owner = economy.organizations.at(banks.at(
                    random.UniformInt(0, static_cast<std::uint32_t>(banks.size() - 1)))).id;
            } else if (!state_.robots.empty()) {
                owner = state_.robots.at(random.UniformInt(
                    0, static_cast<std::uint32_t>(state_.robots.size() - 1))).id;
            }
            if (!owner.IsValid() || std::ranges::contains(organization.owners, owner, &Share::owner)) {
                continue;
            }
            organization.owners.push_back({.owner = owner, .shares = random.UniformInt(10, 100)});
        }
        std::ranges::sort(organization.owners, {}, [](const Share& share) { return share.owner.value; });
    }
    // The metro belongs to the city.
    for (Organization& organization : economy.organizations) {
        if (organization.sector == Sector::Transit) {
            organization.owners = {{.owner = office, .shares = 100}};
        }
    }
    if (seedTown) {
        SellShares(capital, banks.empty() ? EntityId{} : economy.organizations[banks.front()].id,
                   central);
    }
}

// The capital of a seed town's organizations, bought as shares by the richest
// robots with credits that move through Pay, so the money still adds up. A
// buyer keeps back two fifths of what it has, to live on. A bank that the
// shares leave short of its floor is lent the rest by the central bank, which
// is the only money created. An organization nobody could pay for still gets
// the richest robot as a token owner, so that it has one.
void World::SellShares(const std::vector<std::pair<EntityId, std::int64_t>>& capital,
                       EntityId bank, EntityId central, std::int64_t keep) {
    std::vector<EntityId> buyers;
    for (const Robot& robot : state_.robots) {
        buyers.push_back(robot.id);
    }
    // Richest first; equal credits by id.
    std::ranges::stable_sort(buyers, [&](EntityId left, EntityId right) {
        return Balance(left) > Balance(right);
    });
    constexpr std::int64_t kCreditsPerShare = 10;
    for (const auto& [id, wanted] : capital) {
        Organization& organization = *MutableOrganization(id);
        std::int64_t raised = 0;
        for (const EntityId buyer : buyers) {
            const std::int64_t spare = keep < 0 ? Balance(buyer) * 3 / 5 : Balance(buyer) - keep;
            const std::int64_t paying = std::min(wanted - raised, spare);
            if (paying <= 0) {
                continue;
            }
            Pay(buyer, id, paying);
            raised += paying;
            organization.owners.push_back(
                {.owner = buyer,
                 .shares = static_cast<std::uint32_t>(std::max<std::int64_t>(
                     1, paying / kCreditsPerShare))});
            if (raised >= wanted) {
                break;
            }
        }
        if (organization.owners.empty() && !buyers.empty()) {
            organization.owners.push_back({.owner = buyers.front(), .shares = 1});
        }
        std::ranges::sort(organization.owners, {},
                          [](const Share& share) { return share.owner.value; });
        if (id == bank && raised < wanted) {
            Lend(central, bank, wanted - raised);
        }
    }
}

void World::IndexEconomy() {
    loanOf_.clear();
    for (std::size_t index = 0; index < state_.economy.loans.size(); ++index) {
        loanOf_[state_.economy.loans[index].borrower.value] = index;
    }
    for (const Organization& organization : state_.economy.organizations) {
        if (organization.kind == OrganizationKind::CentralBank) {
            centralBank_ = organization.id;
        }
        if (organization.kind == OrganizationKind::Government) {
            cityHall_ = organization.id;
        }
        switch (organization.sector) {
            case Sector::Housing: housing_ = organization.id; break;
            case Sector::Utilities: utilities_ = organization.id; break;
            case Sector::Transit: transit_ = organization.id; break;
            default: break;
        }
    }
}

}  // namespace mechapunk::sim
