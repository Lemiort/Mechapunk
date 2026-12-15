// Venue firms (task: venues without a monopoly): the bars, diners and shops
// of the city belong to many small firms. When an empty unit opens as a
// venue, a robot with savings to spare founds a firm for it, puts its
// savings in as capital and runs the venue itself; a founder that already
// owns an open firm adds the room to it instead (task Y). When no robot
// can, the venue firm with the most profit to spare opens it, and when
// none has, the unit stays empty. A firm left with no venue is wound up:
// its debt is paid from what it holds, the rest is shared out to its
// owners, and it is gone. Money only moves between accounts, so it still
// adds up.

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <format>
#include <string>
#include <vector>

#include "mechapunk/sim/Economy.hpp"
#include "mechapunk/sim/Venues.hpp"
#include "mechapunk/sim/World.hpp"

namespace mechapunk::sim {
namespace {
// The capital a venue needs: three days of its staff's base wages, as a new
// corporation of industry asks (Corporations.cpp).
constexpr std::int64_t kCapitalDays = 3;
constexpr std::int64_t kCreditsPerShare = 10;

std::int64_t CapitalFor(const Room& room, RoomKind kind) {
    const VenueRules* rules = FindVenueRules(kind);
    if (rules == nullptr) {
        return 0;
    }
    const std::int64_t perShift =
        std::max<std::int64_t>(1, room.capacity / std::max<std::uint32_t>(1, rules->staff.guestsPerWorker));
    return kCapitalDays * perShift * rules->staff.shifts * rules->staff.wage;
}

// "noodle diner" -> "Noodle Diner".
std::string Title(std::string_view label) {
    std::string text{label};
    bool start = true;
    for (char& letter : text) {
        if (start) {
            letter = static_cast<char>(std::toupper(static_cast<unsigned char>(letter)));
        }
        start = letter == ' ';
    }
    return text;
}
}  // namespace

bool World::RunsOwnVenue(const Robot& robot) const {
    const auto job = rooms_.Find(robot.workspace);
    if (!job || !IsVenue(job->room->kind)) {
        return false;
    }
    const Organization* firm = FindOrganization(job->room->owner);
    return firm != nullptr && std::ranges::any_of(firm->owners, [&](const Share& share) {
               return share.owner == robot.id;
           });
}

World::VenueOwner World::ChooseVenueOwner(const Room& room, RoomKind kind) {
    const std::int64_t capital = CapitalFor(room, kind);
    // A robot at home with the capital beyond its pocket money and no debt.
    // One that already owns an open venue firm is welcome: FoundVenueFirm
    // adds the room to its firm instead of founding another (task Y).
    std::vector<EntityId> founders;
    for (const Robot& robot : state_.robots) {
        if (robot.activity != RobotActivity::Resting || LoanOf(robot.id) != nullptr ||
            robot.credits + robot.savings - PocketOf(robot) < capital) {
            continue;
        }
        founders.push_back(robot.id);
    }
    if (!founders.empty()) {
        return {.founder = founders.at(state_.random.UniformInt(
                    0, static_cast<std::uint32_t>(founders.size() - 1))),
                .capital = capital};
    }
    // Else the venue firm with the most to spare beyond twice its reserve,
    // and no debt, if that pays for the venue.
    EntityId firm;
    std::int64_t most = capital - 1;
    for (const Organization& organization : state_.economy.organizations) {
        if (!IsOpen(organization) || organization.kind != OrganizationKind::Corporation ||
            organization.sector != Sector::Venues || LoanOf(organization.id) != nullptr) {
            continue;
        }
        const std::int64_t spare = organization.credits - (2 * ReserveOf(organization));
        if (spare > most) {
            firm = organization.id;
            most = spare;
        }
    }
    return {.firm = firm, .capital = capital};
}

EntityId World::FoundVenueFirm(EntityId founderId, Room& room, std::int64_t capital) {
    Robot& founder = *MutableRobot(founderId);
    const std::uint32_t shares =
        static_cast<std::uint32_t>(std::max<std::int64_t>(1, capital / kCreditsPerShare));
    // A founder that already owns an open venue firm adds the room to that
    // firm: no new firm, no cap (task Y). It puts the capital in and takes
    // shares for it, and keeps the job it has; the firm's staff work the
    // new room.
    for (Organization& organization : state_.economy.organizations) {
        if (!IsOpen(organization) || organization.kind != OrganizationKind::Corporation ||
            organization.sector != Sector::Venues) {
            continue;
        }
        const auto owned = std::ranges::find(organization.owners, founderId, &Share::owner);
        if (owned == organization.owners.end()) {
            continue;
        }
        owned->shares += shares;
        if (founder.credits < capital) {
            Withdraw(founder, capital - founder.credits);
        }
        Pay(founder.id, organization.id, capital);
        return organization.id;
    }
    const EntityId id = state_.ids.Allocate();
    const VenueRules* rules = FindVenueRules(room.kind);
    // The newest id is the highest, so the list stays sorted by id.
    state_.economy.organizations.push_back(
        {.id = id,
         .name = std::format("{}'s {}", founder.name, Title(rules != nullptr ? rules->label : "Venue")),
         .kind = OrganizationKind::Corporation,
         .sector = Sector::Venues,
         .owners = {{.owner = founder.id, .shares = shares}},
         .bank = founder.bank});
    IndexEconomy();
    if (founder.credits < capital) {
        Withdraw(founder, capital - founder.credits);
    }
    Pay(founder.id, id, capital);
    // The founder leaves whatever job it had and runs the venue.
    founder.workspace = room.id;
    founder.jobLevel = 0;
    founder.performance = 0;
    Remember(founder, MemoryKind::FoundJob, {}, room.id);
    ScheduleNextCommute(founder);
    Emit({.tick = state_.tick, .kind = EventKind::CorporationFounded, .robot = founder.id, .account = id});
    return id;
}

void World::WindUpVenueFirms() {
    std::vector<EntityId> idle;
    for (const Organization& organization : state_.economy.organizations) {
        if (organization.kind != OrganizationKind::Corporation || organization.sector != Sector::Venues) {
            continue;
        }
        const bool runsOne = std::ranges::any_of(state_.city.buildings, [&](const Building& building) {
            return std::ranges::any_of(building.rooms, [&](const Room& room) {
                return room.owner == organization.id && IsVenue(room.kind);
            });
        });
        if (!runsOne) {
            idle.push_back(organization.id);
        }
    }
    for (const EntityId id : idle) {
        Organization& firm = *MutableOrganization(id);
        // Its debt first, from what it holds; what it cannot pay is lost to
        // the lender.
        if (const auto found = loanOf_.find(id.value); found != loanOf_.end()) {
            Loan& loan = state_.economy.loans[found->second];
            const std::int64_t paid = std::min(loan.owed, firm.credits);
            if (loan.lender == centralBank_) {
                ChangeMoney(id, -paid, EmissionReason::Repaid);
            } else {
                Pay(id, loan.lender, paid);
            }
            state_.today.writtenOff += loan.owed - paid;
            loan.owed = 0;
        }
        // The rest to its owners by their shares; the last takes what the
        // division leaves, and a firm owned by nobody leaves it to City Hall.
        std::int64_t shares = 0;
        for (const Share& share : firm.owners) {
            shares += share.shares;
        }
        const std::int64_t left = firm.credits;
        const std::vector<Share> owners = firm.owners;
        for (std::size_t index = 0; index < owners.size(); ++index) {
            const std::int64_t part = index + 1 == owners.size()
                                          ? MutableOrganization(id)->credits
                                          : left * owners[index].shares / std::max<std::int64_t>(1, shares);
            Pay(id, owners[index].owner, part);
        }
        if (const std::int64_t rest = MutableOrganization(id)->credits; rest > 0) {
            Pay(id, cityHall_, rest);
        }
        // Its empty units belong to no one, and nobody holds its shares.
        for (Building& building : state_.city.buildings) {
            for (Room& room : building.rooms) {
                if (room.owner == id) {
                    room.owner = {};
                }
            }
        }
        for (Organization& other : state_.economy.organizations) {
            std::erase_if(other.owners, [&](const Share& share) { return share.owner == id; });
        }
        Emit({.tick = state_.tick, .kind = EventKind::CorporationClosed, .account = id});
        std::erase_if(state_.economy.loans, [](const Loan& loan) { return loan.owed <= 0; });
        std::erase_if(state_.economy.organizations, [&](const Organization& each) { return each.id == id; });
        IndexEconomy();
    }
}

}  // namespace mechapunk::sim
