// Venue firms (task: venues without a monopoly): the bars, diners and shops
// of the city belong to many small firms. When an empty unit opens as a
// venue, a robot with savings to spare founds a firm for it, puts its
// savings in as capital and runs the venue itself; a founder that already
// owns an open firm adds the room to it instead (task Y). When no robot
// can, the venue firm with the most profit to spare opens it, and when
// none has, the unit stays empty. A firm left with no venue is wound up:
// its debt is paid from what it holds, the rest is shared out to its
// owners, its owners are cleared and it is closed - but it stays in the
// economy as a husk, never erased (task Y), and its vacant rooms keep it
// as owner until they reopen. Money only moves between accounts, so it
// still adds up.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <string>
#include <vector>

#include "mechapunk/sim/Economy.hpp"
#include "mechapunk/sim/Venues.hpp"
#include "mechapunk/sim/World.hpp"

#include "EconomyInternal.hpp"

namespace mechapunk::sim {
namespace {

// Rooms a robot founds a firm for, and the sector of that firm: a venue's, or
// a courier depot's (REQ-325).
bool IsFirmRoom(RoomKind kind) { return IsVenue(kind) || kind == RoomKind::CourierDepot; }
Sector FirmSector(RoomKind kind) { return kind == RoomKind::CourierDepot ? Sector::Delivery : Sector::Venues; }
std::string FirmName(const std::string& founder, RoomKind kind) {
    const VenueRules* rules = FindVenueRules(kind);
    return founder + "'s " + (rules != nullptr ? Title(rules->label) : "Couriers");
}

// The capital a venue needs: three days of its staff's base wages, as a new
// corporation of industry asks (Corporations.cpp).
constexpr std::int64_t kCapitalDays = 3;

}  // namespace

std::int64_t economy_detail::CapitalFor(const Room& room, RoomKind kind) {
    const StaffRules* staff = FindStaffRules(kind);
    if (staff == nullptr) {
        return 0;
    }
    const std::int64_t perShift =
        std::max<std::int64_t>(1, room.capacity / std::max<std::uint32_t>(1, staff->guestsPerWorker));
    // Couriers are paid for each delivery at once: a day's wages do.
    return (kind == RoomKind::CourierDepot ? 1 : kCapitalDays) * perShift * staff->shifts * staff->wage;
}

bool World::RunsOwnVenue(const Robot& robot) const {
    const auto job = rooms_.Find(robot.workspace);
    if (!job || !IsFirmRoom(job->room->kind)) {
        return false;
    }
    const Organization* firm = FindOrganization(job->room->owner);
    return firm != nullptr && std::ranges::any_of(firm->owners, [&](const Share& share) {
               return share.owner == robot.id;
           });
}

// REQ-185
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
            organization.sector != FirmSector(kind) || LoanOf(organization.id) != nullptr) {
            continue;
        }
        const auto promised = promised_.find(organization.id.value);
        const std::int64_t spare = organization.credits - (2 * ReserveOf(organization)) -
                                   (promised == promised_.end() ? 0 : promised->second);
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
    // REQ-186
    for (Organization& organization : state_.economy.organizations) {
        if (!IsOpen(organization) || organization.kind != OrganizationKind::Corporation ||
            organization.sector != FirmSector(room.kind)) {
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
    // The newest id is the highest, so the list stays sorted by id.
    state_.economy.organizations.push_back(
        {.id = id,
         .name = FirmName(founder.name, room.kind),
         .kind = OrganizationKind::Corporation,
         .sector = FirmSector(room.kind),
         .owners = {{.owner = founder.id, .shares = shares}},
         .bank = founder.bank});
    IndexEconomy();
    if (founder.credits < capital) {
        Withdraw(founder, capital - founder.credits);
    }
    Pay(founder.id, id, capital);
    // REQ-249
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
    // REQ-189
    for (const Organization& organization : state_.economy.organizations) {
        if (!IsOpen(organization) || organization.kind != OrganizationKind::Corporation ||
            (organization.sector != Sector::Venues && organization.sector != Sector::Delivery)) {
            continue;  // A husk is closed and never wound up again.
        }
        const bool runsOne = std::ranges::any_of(state_.city.buildings, [&](const Building& building) {
            return std::ranges::any_of(building.rooms, [&](const Room& room) {
                return room.owner == organization.id && IsFirmRoom(room.kind);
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
        // The firm is closed but stays in the economy as a husk (task Y): its
        // owners are cleared, it is no longer a shareholder anywhere, and its
        // vacant rooms keep it as owner until they reopen. It is never erased.
        // REQ-188
        firm.closedAt = state_.tick;
        firm.owners.clear();
        for (Organization& other : state_.economy.organizations) {
            std::erase_if(other.owners, [&](const Share& share) { return share.owner == id; });
        }
        Emit({.tick = state_.tick, .kind = EventKind::CorporationClosed, .account = id});
        std::erase_if(state_.economy.loans, [](const Loan& loan) { return loan.owed <= 0; });
        IndexEconomy();
    }
}

}  // namespace mechapunk::sim
