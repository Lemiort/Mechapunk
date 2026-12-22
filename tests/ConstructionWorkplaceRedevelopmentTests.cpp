// Task AI's owner's-rule tests, mirroring the habitat file: while jobs are
// short `World::ReviewWorkplaceRedevelopment` walks the workplaces oldest
// first; the first whose owner sees a wage payback goes down for a higher
// Work Yard, at most one a night.

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "mechapunk/sim/Careers.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Construction.hpp"
#include "mechapunk/sim/Economy.hpp"
#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/Land.hpp"
#include "mechapunk/sim/Save.hpp"
#include "mechapunk/sim/World.hpp"
#include "mechapunk/sim/architect/PlanRooms.hpp"

namespace sim = mechapunk::sim;

namespace {

// The hand-made blocks' numbers: the shift wage, the staff (one room, full),
// and the laid-off robots that keep the real days reading short.
constexpr std::uint32_t kWage = 20;
constexpr std::uint32_t kStaff = 50;
constexpr std::uint32_t kCapacity = 50;
constexpr std::size_t kLaidOff = 200;
constexpr std::size_t kLaidOffRobot = 100;  // Laid-off, in id order.
constexpr std::size_t kStaffRobot = 300;    // Staff, clear of them.

sim::World Load(sim::WorldState state) {
    auto world = sim::World::FromState(std::move(state));
    EXPECT_TRUE(world.has_value()) << world.error();
    return std::move(*world);
}

// The city's building with this id.
[[nodiscard]] const sim::Building* BuildingWithId(const sim::WorldState& state,
                                                  sim::EntityId id) {
    for (const sim::Building& building : state.city.buildings) {
        if (building.id == id) {
            return &building;
        }
    }
    return nullptr;
}

// True when `node` is `a` or stands on an edge with `a`.
[[nodiscard]] bool WithinOneHop(const sim::City& city, sim::NodeId a,
                                sim::NodeId b) {
    if (a == b) {
        return true;
    }
    for (const sim::CityEdge& edge : city.edges) {
        if ((edge.from == a && edge.to == b) || (edge.from == b && edge.to == a)) {
            return true;
        }
    }
    return false;
}

// The project of this kind and reason, if one stands.
[[nodiscard]] const sim::Project* ProjectOf(const std::vector<sim::Project>& projects,
                                            sim::ProjectKind kind,
                                            sim::ProjectReason reason) {
    for (const sim::Project& project : projects) {
        if (project.kind == kind && project.reason == reason) {
            return &project;
        }
    }
    return nullptr;
}

// Whether the chronicle holds this notable event for this account.
[[nodiscard]] bool Chronicked(const sim::WorldState& state, sim::EventKind kind,
                              sim::EntityId account) {
    return std::ranges::any_of(
        state.chronicle, [kind, account](const sim::ChronicleEntry& entry) {
            return entry.kind == kind && entry.account == account;
        });
}

// How much a city of `residents` rises in the middle (City.cpp).
[[nodiscard]] double UrbanityOf(std::uint32_t residents) {
    constexpr double kTownResidents = 500.0;
    constexpr double kCityResidents = 6000.0;
    return std::clamp((static_cast<double>(residents) - kTownResidents) /
                          (kCityResidents - kTownResidents),
                      0.0, 1.0);
}

// A whole number between `edge` and `central` by the centrality (City.cpp).
[[nodiscard]] std::uint32_t LerpOf(std::uint32_t edge, std::uint32_t central,
                                   double centrality) {
    return edge + static_cast<std::uint32_t>(
                      std::lround(static_cast<double>(central - edge) * centrality));
}

// Employs `robot` in `room`, pinned home for the nights: clean bill, resting
// in place, next action past them, so `Act` never sends it out.
void PinAtHome(sim::WorldState& state, sim::Robot& robot, sim::EntityId room) {
    robot.workspace = room;
    robot.jobLevel = 0;
    sim::SetCredits(state, robot, 200);
    robot.savings = 0;
    robot.rentOwed = 0;
    robot.activity = sim::RobotActivity::Resting;
    robot.location = robot.apartment;
    robot.destination = {};
    robot.patrol = {};
    robot.route.clear();
    robot.commuteAt = sim::kNoCommute;
    robot.nextActionAt = 10 * sim::kMinutesPerDay;
}

// A hand-made workplace on `frontage`: 3 floors, one workspace room of
// `kCapacity` owned by `owner`, paying `kWage`, `staff` employed in it and
// pinned home. Its ids are the highest there is: the block stands last.
struct Foundry {
    sim::EntityId id{};
    sim::EntityId room{};
};

Foundry PlaceFoundry(sim::WorldState& state, sim::EntityId owner,
                     const sim::Frontage& frontage, sim::NodeId entrance,
                     const std::string& name,
                     const std::vector<sim::Robot*>& staff) {
    Foundry foundry;
    foundry.id = state.ids.Allocate();
    foundry.room = state.ids.Allocate();
    state.city.buildings.push_back(sim::Building{
        .id = foundry.id,
        .name = name,
        .kind = sim::BuildingKind::Workplace,
        .entrance = entrance,
        .floors = 3,
        .shift = sim::Shift{.startMinute = 7 * 60, .lengthMinutes = 480,
                            .wage = kWage},
        .rooms = {sim::Room{
            .id = foundry.room,
            .name = "Foundry Floor",
            .kind = sim::RoomKind::Workspace,
            .floor = 0,
            .capacity = kCapacity,
            .rent = 0,
            .owner = owner,
        }},
        .frontage = frontage,
    });
    for (sim::Robot* robot : staff) {
        PinAtHome(state, *robot, foundry.room);
    }
    return foundry;
}

// What shaping a city for the tests hands back.
struct ShapedWorkplace {
    sim::EntityId owner{};        // The first industry corporation: the blocks' owner.
    sim::EntityId otherOwner{};   // The second: the split-ownership scene's.
    sim::EntityId block{};        // The hand-made 3-floor workplace.
    sim::EntityId blockRoom{};    // Its one workspace room.
    sim::Frontage frontage{};     // The block's frontage: generation writes no plots.
    sim::NodeId entrance{};       // `EntranceOf` its frontage.
    std::vector<sim::EntityId> staff;  // The robots employed in the room.
    sim::NodeId central{};        // The most central intersection.
};

// Shapes a generated city so the rule has exactly one workplace to read:
// hiring stands still, every generated workplace hands a workspace room to a
// robot owner (two hands disqualify, Property.cpp), 200 robots stand laid
// off, and the hand-made block rises nearest the middle, its owner topped up
// with created money (rule 2).
ShapedWorkplace ShapeCity(sim::WorldState& state) {
    ShapedWorkplace shaped;

    // Hiring stands still: `ReviewJobs` hires on a draw under the setting.
    state.settings.careers.hirePercent = 0;

    // The owners: the industry corporations. The first owns the hand-made
    // block, `payPercent` 100 so `PayOf` reads the shift wage; the top-up is
    // booked as created money.
    std::size_t industry = 0;
    for (sim::Organization& organization : state.economy.organizations) {
        if (organization.sector != sim::Sector::Industry) {
            continue;
        }
        ++industry;
        if (industry == 1) {
            shaped.owner = organization.id;
            organization.payPercent = 100;
            organization.credits += 20000;
            state.economy.created += 20000;
        } else if (industry == 2) {
            shaped.otherOwner = organization.id;
            break;
        }
    }
    EXPECT_GE(industry, 2U) << "the city has industry corporations";
    if (industry < 2) {
        return shaped;
    }

    // The middle: the most central intersection.
    double bestCentrality = -1.0;
    for (const sim::CityNode& node : state.city.nodes) {
        const double centrality = sim::CentralityOf(state.city, node.id);
        if (centrality > bestCentrality) {
            bestCentrality = centrality;
            shaped.central = node.id;
        }
    }

    // The surgery: every generated workplace hands a workspace room to a
    // robot owner, so the ownership gate disqualifies it (generated
    // workplaces stand older than the hand-made blocks). A vacant room is
    // taken where there is one; else the first goes and its hands are laid
    // off below, clear of the wage pass (`PayWage` needs an organization
    // owner in a staffed room). Hiring stands still: no hand moves back in.
    std::set<std::uint64_t> staffedRooms;
    for (const sim::Robot& robot : state.robots) {
        if (robot.workspace.IsValid()) {
            staffedRooms.insert(robot.workspace.value);
        }
    }
    const sim::EntityId robotOwner = state.robots.front().id;
    std::set<std::uint64_t> flipped;
    for (sim::Building& building : state.city.buildings) {
        if (building.kind != sim::BuildingKind::Workplace) {
            continue;
        }
        sim::Room* flip = nullptr;
        for (sim::Room& room : building.rooms) {
            if (room.kind != sim::RoomKind::Workspace) {
                continue;
            }
            if (!staffedRooms.contains(room.id.value)) {
                flip = &room;  // A vacant room: take it and stop.
                break;
            }
            if (flip == nullptr) {
                flip = &room;  // The first staffed room: the fallback.
            }
        }
        if (flip != nullptr) {
            flipped.insert(flip->id.value);
            flip->owner = robotOwner;
        }
    }
    // The hands in any flipped staffed room, laid off: the wage pass stays
    // clear of the robot-owned room.
    for (sim::Robot& robot : state.robots) {
        if (robot.workspace.IsValid() && flipped.contains(robot.workspace.value)) {
            robot.workspace = {};
            robot.jobLevel = 0;
            robot.commuteAt = sim::kNoCommute;
        }
    }

    // The block: the free land near the most central node (task X, step X7c2:
    // `FindFrontage` finds the frontage, `EntranceOf` where the block stands).
    const sim::LandMap land = sim::LandOf(state.city);
    const std::optional<sim::Frontage> frontage = sim::FindFrontage(
        state.city, land, shaped.central, 26, 22, 2);
    EXPECT_TRUE(frontage.has_value())
        << "the most central node has free land";
    if (!frontage.has_value()) {
        return shaped;
    }
    shaped.frontage = *frontage;
    shaped.entrance = sim::EntranceOf(state.city, *frontage, 26);

    std::vector<sim::Robot*> staff;
    for (std::size_t i = 0; i != kStaff; ++i) {
        staff.push_back(&state.robots[kStaffRobot + i]);
    }
    const Foundry foundry = PlaceFoundry(state, shaped.owner, shaped.frontage,
                                         shaped.entrance, "Foundry of the Middle",
                                         staff);
    shaped.block = foundry.id;
    shaped.blockRoom = foundry.room;
    for (const sim::Robot* robot : staff) {
        shaped.staff.push_back(robot->id);
    }

    // The laid-off: 200 robots without a job keep the real day one reading short.
    for (std::size_t i = 0; i != kLaidOff; ++i) {
        sim::Robot& robot = state.robots[kLaidOffRobot + i];
        robot.workspace = {};
        robot.commuteAt = sim::kNoCommute;
    }
    return shaped;
}

// Writes `streakNights` days of shortage by hand: `jobsShort` reads the last
// `streakNights` days. `residentsByClass` stays zero, so the habitat rule rests.
void FabricateHistory(sim::WorldState& state, std::int64_t unemployed) {
    const std::uint64_t streak =
        static_cast<std::uint64_t>(state.settings.construction.streakNights);
    for (std::uint64_t day = 1; day != streak + 1; ++day) {
        sim::DailyStats stats;
        stats.day = day;
        stats.counted = sim::DayCounters{};
        stats.population = static_cast<std::int64_t>(state.robots.size());
        stats.unemployed = unemployed;
        state.history.push_back(stats);
    }
}

// The estimate's floor-draw range at the block's entrance for a city of
// `residents` - the rule's own reading.
[[nodiscard]] std::pair<std::uint32_t, std::uint32_t> DrawRange(
    const sim::WorldState& state, const ShapedWorkplace& shaped,
    std::size_t residents) {
    const double here = sim::CentralityOf(state.city, shaped.entrance) *
                        UrbanityOf(static_cast<std::uint32_t>(residents));
    return std::pair{
        LerpOf(static_cast<std::uint32_t>(state.settings.city.minFloors),
               static_cast<std::uint32_t>(state.settings.city.minCentralFloors), here),
        LerpOf(static_cast<std::uint32_t>(state.settings.city.maxFloors),
               static_cast<std::uint32_t>(state.settings.city.maxCentralFloors), here)};
}

// The rule's cost for the hand-made block at a draw of `drawn` floors: the
// demolition's nights (one at the default rate for 3 floors), the site's
// nights and the bill lost over the draw and the notice.
[[nodiscard]] std::int64_t CostOf(const sim::WorldState& state,
                                  std::uint32_t drawn) {
    const std::int64_t rate =
        static_cast<std::int64_t>(state.settings.construction.demolishFloorsPerNight);
    const std::int64_t demolishNights = (3 + rate - 1) / rate;
    const std::int64_t now = static_cast<std::int64_t>(kStaff) * kWage;
    return demolishNights *
               static_cast<std::int64_t>(state.settings.construction.demolitionCostNight) +
           static_cast<std::int64_t>(drawn) *
               static_cast<std::int64_t>(state.settings.construction.siteSuppliesNight) +
           now * (static_cast<std::int64_t>(drawn) +
                  static_cast<std::int64_t>(state.settings.construction.noticeNights));
}

// The draw range at the block's entrance, and the check the full pass and the
// poor-owner scene share: the smallest draw's payback beats the largest cost.
std::pair<std::uint32_t, std::uint32_t> DrawRangeChecked(
    const sim::WorldState& state, const ShapedWorkplace& shaped) {
    const std::pair range = DrawRange(state, shaped, state.robots.size());
    const std::uint32_t deskArea = state.settings.city.deskAreaSquareMeters;
    std::uint32_t estMin = mechapunk::WorkplaceJobsEstimate(range.first + 1, deskArea);
    for (std::uint32_t floors = range.first + 2; floors != range.second + 2; ++floors) {
        estMin = std::min(estMin,
                          mechapunk::WorkplaceJobsEstimate(floors, deskArea));
    }
    const std::int64_t now = static_cast<std::int64_t>(kStaff) * kWage;
    const std::int64_t payback =
        (static_cast<std::int64_t>(estMin) * kWage - now) *
        static_cast<std::int64_t>(state.settings.construction.paybackNights);
    EXPECT_GT(payback, CostOf(state, range.second))
        << "the hand-made numbers must redevelop at every draw the range holds";
    return range;
}

}  // namespace

// The rule's gate (task AI): no redevelopment without the shortage. A
// history that reads none - nobody unemployed - one night: no project grows,
// no story is told, the workplace and its staff stand.
TEST(ConstructionWorkplaceRedevelopment, ANoJobsShortageRedevelopsNothing) {
    sim::WorldState state = sim::World::Generate({.seed = 5, .robots = 1000}).State();
    const ShapedWorkplace shaped = ShapeCity(state);
    ASSERT_EQ(shaped.staff.size(), kStaff);
    FabricateHistory(state, 0);
    sim::World world = Load(std::move(state));

    world.RunFor(sim::kMinutesPerDay);
    const sim::WorldState& after = world.State();
    EXPECT_TRUE(ProjectOf(after.projects, sim::ProjectKind::Demolish,
                          sim::ProjectReason::Redevelopment) == nullptr)
        << "nobody is unemployed: no shortage reads";
    EXPECT_FALSE(Chronicked(after, sim::EventKind::Redevelopment, shaped.owner));
    const sim::Building* standing = BuildingWithId(after, shaped.block);
    ASSERT_TRUE(standing != nullptr) << "the old workplace stands";
    EXPECT_EQ(standing->floors, 3U);
    for (const sim::Robot& robot : after.robots) {
        if (std::ranges::contains(shaped.staff, robot.id)) {
            EXPECT_EQ(robot.workspace.value, shaped.blockRoom.value)
                << robot.name << " lost the job without a notice";
        }
    }
}

// The payback test (decision 7): the gain - the new bill over the old, times
// `paybackNights` - must beat the cost. The room holds more jobs than any
// draw the range can make, so the gain is negative everywhere: the rule skips.
TEST(ConstructionWorkplaceRedevelopment, APaybackTooSmallRedevelopsNothing) {
    sim::WorldState state = sim::World::Generate({.seed = 5, .robots = 1000}).State();
    ShapedWorkplace shaped = ShapeCity(state);
    ASSERT_EQ(shaped.staff.size(), kStaff);
    const auto [low, high] = DrawRange(state, shaped, state.robots.size());
    ASSERT_LE(low, high);
    const std::uint32_t deskArea = state.settings.city.deskAreaSquareMeters;
    std::uint32_t estHigh = mechapunk::WorkplaceJobsEstimate(low + 1, deskArea);
    for (std::uint32_t floors = low + 2; floors != high + 2; ++floors) {
        estHigh = std::max(estHigh,
                           mechapunk::WorkplaceJobsEstimate(floors, deskArea));
    }
    ASSERT_GT(estHigh, 0U) << "the probe reads the jobs a tower holds";
    // A room taller than any draw holds: the new bill reads under the old
    // one's at every draw.
    for (sim::Building& building : state.city.buildings) {
        if (building.id != shaped.block) {
            continue;
        }
        for (sim::Room& room : building.rooms) {
            if (room.id == shaped.blockRoom) {
                room.capacity = estHigh + 50;
            }
        }
    }
    FabricateHistory(state, static_cast<std::int64_t>(state.robots.size()) / 2);
    sim::World world = Load(std::move(state));

    world.RunFor(sim::kMinutesPerDay);
    const sim::WorldState& after = world.State();
    EXPECT_TRUE(ProjectOf(after.projects, sim::ProjectKind::Demolish,
                          sim::ProjectReason::Redevelopment) == nullptr)
        << "the new bill reads under the old one's: no payback";
    const sim::Building* standing = BuildingWithId(after, shaped.block);
    ASSERT_TRUE(standing != nullptr) << "the old workplace stands";
    EXPECT_EQ(standing->floors, 3U);
}

// The owner's hold (decision 7): the owner must hold at least half the cost.
// The full pass's numbers with the owner made poor: its staffed generated
// rooms go to the second corporation (no wage, no supply share overnight) and
// its credits are drained (rule 2). `credits * 2 < cost` and the rule skips.
TEST(ConstructionWorkplaceRedevelopment, AnOwnerHoldingLessThanTwiceTheCostRedevelopsNothing) {
    sim::WorldState state = sim::World::Generate({.seed = 5, .robots = 1000}).State();
    const ShapedWorkplace shaped = ShapeCity(state);
    ASSERT_EQ(shaped.staff.size(), kStaff);

    DrawRangeChecked(state, shaped);

    // The owner's income is the supply market's share of the wages it pays;
    // hands its staffed rooms away it pays none, earns no share, stays poor.
    for (sim::Building& building : state.city.buildings) {
        for (sim::Room& room : building.rooms) {
            if (room.owner == shaped.owner && room.id != shaped.blockRoom) {
                room.owner = shaped.otherOwner;
            }
        }
    }

    // The drain: what the owner held is money destroyed (rule 2).
    for (sim::Organization& organization : state.economy.organizations) {
        if (organization.id == shaped.owner) {
            state.economy.destroyed += organization.credits;
            organization.credits = 0;
            break;
        }
    }
    FabricateHistory(state, static_cast<std::int64_t>(state.robots.size()) / 2);
    sim::World world = Load(std::move(state));

    world.RunFor(sim::kMinutesPerDay);
    const sim::WorldState& after = world.State();
    EXPECT_TRUE(ProjectOf(after.projects, sim::ProjectKind::Demolish,
                          sim::ProjectReason::Redevelopment) == nullptr)
        << "the owner holds less than twice the cost";
    const sim::Building* standing = BuildingWithId(after, shaped.block);
    ASSERT_TRUE(standing != nullptr) << "the old workplace stands";
    EXPECT_EQ(standing->floors, 3U);
}

// The density gate (decision 4): a workplace as high as the least its land
// holds is not rebuilt. Jobs short and every reading in its favour, the block
// stands as high as a central workplace is ever drawn: no project grows. The
// draw is made before the gate, so the stream moves the same everywhere (rule 1).
TEST(ConstructionWorkplaceRedevelopment, AWorkplaceAsHighAsItsLandHoldsIsNotRedeveloped) {
    sim::WorldState state = sim::World::Generate({.seed = 5, .robots = 1000}).State();
    const ShapedWorkplace shaped = ShapeCity(state);
    ASSERT_EQ(shaped.staff.size(), kStaff);
    for (sim::Building& building : state.city.buildings) {
        if (building.id == shaped.block) {
            building.floors = static_cast<std::uint32_t>(
                state.settings.city.maxCentralFloors) + 1;
        }
    }
    FabricateHistory(state, static_cast<std::int64_t>(state.robots.size()) / 2);
    sim::World world = Load(std::move(state));

    world.RunFor(2 * sim::kMinutesPerDay);
    const sim::WorldState& after = world.State();
    EXPECT_TRUE(ProjectOf(after.projects, sim::ProjectKind::Demolish,
                          sim::ProjectReason::Redevelopment) == nullptr)
        << "a workplace as high as its land holds stands";
    const sim::Building* standing = BuildingWithId(after, shaped.block);
    ASSERT_TRUE(standing != nullptr);
    EXPECT_EQ(standing->floors,
              static_cast<std::uint32_t>(state.settings.city.maxCentralFloors) + 1);
    for (const sim::Robot& robot : after.robots) {
        if (std::ranges::contains(shaped.staff, robot.id)) {
            EXPECT_TRUE(robot.workspace.IsValid())
                << robot.name << " lost the job without a notice";
        }
    }
}

// The ownership gate (decision 3): all the candidate's workspace rooms must
// be owned by one organization; a second room in the other's hands disqualifies.
// REQ-230
TEST(ConstructionWorkplaceRedevelopment, ASplitOwnershipRedevelopsNothing) {
    sim::WorldState state = sim::World::Generate({.seed = 5, .robots = 1000}).State();
    const ShapedWorkplace shaped = ShapeCity(state);
    ASSERT_EQ(shaped.staff.size(), kStaff);
    for (sim::Building& building : state.city.buildings) {
        if (building.id != shaped.block) {
            continue;
        }
        const sim::EntityId secondRoom = state.ids.Allocate();
        building.rooms.push_back(sim::Room{
            .id = secondRoom,
            .name = "Second Foundry Floor",
            .kind = sim::RoomKind::Workspace,
            .floor = 1,
            .capacity = 20,
            .rent = 0,
            .owner = shaped.otherOwner,
        });
        break;
    }
    FabricateHistory(state, static_cast<std::int64_t>(state.robots.size()) / 2);
    sim::World world = Load(std::move(state));

    world.RunFor(sim::kMinutesPerDay);
    const sim::WorldState& after = world.State();
    EXPECT_TRUE(ProjectOf(after.projects, sim::ProjectKind::Demolish,
                          sim::ProjectReason::Redevelopment) == nullptr)
        << "the rooms stand in two hands";
    const sim::Building* standing = BuildingWithId(after, shaped.block);
    ASSERT_TRUE(standing != nullptr) << "the old workplace stands";
    EXPECT_EQ(standing->rooms.size(), 2U);
}

// At most one workplace redevelops a night, the oldest first (decision 2):
// two eligible blocks near the middle, the first allocated the older. The
// rule picks it; the younger stands with its staff.
// REQ-226
TEST(ConstructionWorkplaceRedevelopment, TwoEligibleWorkplacesRedevelopTheOlderOneOnly) {
    sim::WorldState state = sim::World::Generate({.seed = 5, .robots = 1000}).State();
    ShapedWorkplace shaped = ShapeCity(state);
    ASSERT_EQ(shaped.staff.size(), kStaff);

    // The younger block: the land map now reads the older one's lot, so the
    // second frontage stands elsewhere near the middle.
    const sim::LandMap land = sim::LandOf(state.city);
    const std::optional<sim::Frontage> frontage = sim::FindFrontage(
        state.city, land, shaped.central, 26, 22, 2);
    ASSERT_TRUE(frontage.has_value()) << "the most central node has free land";
    std::vector<sim::Robot*> youngerStaff;
    for (std::size_t i = 0; i != kStaff; ++i) {
        youngerStaff.push_back(&state.robots[kStaffRobot + kStaff + i]);
    }
    const Foundry younger = PlaceFoundry(state, shaped.owner, *frontage,
                                         sim::EntranceOf(state.city, *frontage, 26),
                                         "Foundry of the East", youngerStaff);

    FabricateHistory(state, static_cast<std::int64_t>(state.robots.size()) / 2);
    sim::World world = Load(std::move(state));

    world.RunFor(sim::kMinutesPerDay);
    const sim::WorldState& after = world.State();
    const sim::Project* going =
        ProjectOf(after.projects, sim::ProjectKind::Demolish,
                  sim::ProjectReason::Redevelopment);
    ASSERT_TRUE(going != nullptr) << "the rule picks the older block";
    EXPECT_EQ(going->building, shaped.block) << "the older of the two goes down";
    EXPECT_EQ(going->owner, shaped.owner);
    // At most one a night: the younger stands with its staff.
    const sim::Building* standing = BuildingWithId(after, younger.id);
    ASSERT_TRUE(standing != nullptr) << "night 1: the younger block stands";
    EXPECT_EQ(standing->floors, 3U);
    EXPECT_EQ(standing->rooms.size(), 1U);
    for (const sim::Robot& robot : after.robots) {
        if (std::ranges::contains(shaped.staff, robot.id)) {
            EXPECT_TRUE(robot.workspace.IsValid());
        }
    }
}

// The owner's rule on a hand-made city (task AI): jobs short for the streak, a
// 3-floor workplace nearest the middle stands with its staff employed. The rule
// picks it; the staff go over the notice, the floors come down, a higher Work
// Yard rises on the old node. The city stays valid and savable.
// REQ-228
TEST(ConstructionWorkplaceRedevelopment, ARedevelopmentTearsDownAnOldWorkplaceAndRaisesANewWorkYardOnItsNode) {
    sim::WorldState state = sim::World::Generate({.seed = 5, .robots = 1000}).State();
    const ShapedWorkplace shaped = ShapeCity(state);
    ASSERT_EQ(shaped.staff.size(), kStaff);

    // The margin at every draw the corner's range holds (shared check).
    const auto [low, high] = DrawRangeChecked(state, shaped);

    const std::uint32_t notice =
        static_cast<std::uint32_t>(state.settings.construction.noticeNights);
    ASSERT_GE(notice, 1U) << "the default notice gives the staff nights' notice";
    FabricateHistory(state, static_cast<std::int64_t>(state.robots.size()) / 2);
    sim::World world = Load(std::move(state));

    // Night 1: the rule picks the workplace; the project is pushed after the
    // night's walk, so the notice stands whole and the staff keep their jobs.
    world.RunFor(sim::kMinutesPerDay);
    {
        const sim::WorldState& after = world.State();
        const sim::Project* going =
            ProjectOf(after.projects, sim::ProjectKind::Demolish,
                      sim::ProjectReason::Redevelopment);
        ASSERT_TRUE(going != nullptr) << "the owner's rule picks the old workplace";
        EXPECT_EQ(going->building, shaped.block);
        EXPECT_EQ(going->owner, shaped.owner);
        EXPECT_EQ(going->daysLeft, 1U)
            << "the default rate takes a 3-floor workplace down in one night";
        EXPECT_EQ(going->noticeLeft, notice);
        EXPECT_FALSE(Chronicked(after, sim::EventKind::Redevelopment, shaped.owner))
            << "the decision alone tells no story yet";
        const sim::Building* standing = BuildingWithId(after, shaped.block);
        ASSERT_TRUE(standing != nullptr) << "night 1: the workplace still stands";
        EXPECT_EQ(standing->floors, 3U);
        for (const sim::Robot& robot : after.robots) {
            if (std::ranges::contains(shaped.staff, robot.id)) {
                EXPECT_TRUE(robot.workspace.IsValid())
                    << "night 1: " << robot.name << " laid off before the walk";
            }
        }
    }

    // Night 2: the workspaces close (`CloseUnit`, Units.cpp), the notice counts
    // down, the workplace still stands.
    world.RunFor(sim::kMinutesPerDay);
    {
        const sim::WorldState& after = world.State();
        for (const sim::Robot& robot : after.robots) {
            if (std::ranges::contains(shaped.staff, robot.id)) {
                EXPECT_FALSE(robot.workspace.IsValid())
                    << "night 2: " << robot.name << " still holds the job";
            }
        }
        const sim::Project* going =
            ProjectOf(after.projects, sim::ProjectKind::Demolish,
                      sim::ProjectReason::Redevelopment);
        ASSERT_TRUE(going != nullptr);
        EXPECT_EQ(going->noticeLeft, notice - 1);
        const sim::Building* standing = BuildingWithId(after, shaped.block);
        ASSERT_TRUE(standing != nullptr) << "night 2: the workplace still stands";
        EXPECT_EQ(standing->floors, 3U);
    }

    // Night 3: the notice runs down; the workplace waits, holding nobody.
    world.RunFor(sim::kMinutesPerDay);
    {
        const sim::WorldState& after = world.State();
        const sim::Project* going =
            ProjectOf(after.projects, sim::ProjectKind::Demolish,
                      sim::ProjectReason::Redevelopment);
        ASSERT_TRUE(going != nullptr);
        EXPECT_EQ(going->noticeLeft, notice - 2);
        const sim::Building* standing = BuildingWithId(after, shaped.block);
        ASSERT_TRUE(standing != nullptr) << "night 3: the workplace still stands";
        EXPECT_EQ(standing->floors, 3U);
    }

    // Night 4: the notice reaches 0, the floors come down, a new Work Yard site
    // starts on the old node, its nights drawn. (Population and centrality stand:
    // the draw range does not move.)
    world.RunFor(sim::kMinutesPerDay);
    std::uint32_t drawn = 0;
    {
        const sim::WorldState& after = world.State();
        EXPECT_TRUE(BuildingWithId(after, shaped.block) == nullptr)
            << "night 4: the notice ran and the workplace holds nobody";
        EXPECT_TRUE(ProjectOf(after.projects, sim::ProjectKind::Demolish,
                              sim::ProjectReason::Redevelopment) == nullptr)
            << "the demolition ends with its building";
        const sim::Project* rising =
            ProjectOf(after.projects, sim::ProjectKind::Build,
                      sim::ProjectReason::Redevelopment);
        ASSERT_TRUE(rising != nullptr)
            << "night 4: the new site starts on the old node";
        drawn = rising->daysLeft;
        EXPECT_GE(drawn, low);
        EXPECT_LE(drawn, high);
        const sim::Building* site = BuildingWithId(after, rising->building);
        ASSERT_TRUE(site != nullptr);
        // The Work Yard rises as the workplace stood (task AI): on a frontage
        // near the old entrance, its entrance where `EntranceOf` puts it.
        EXPECT_EQ(site->kind, sim::BuildingKind::Workplace);
        EXPECT_TRUE(site->frontage.IsSet()) << "the new site has a frontage";
        EXPECT_EQ(site->entrance,
                  sim::EntranceOf(after.city, site->frontage, site->lotWidth))
            << "the entrance at the edge end nearer the lot";
        EXPECT_TRUE(WithinOneHop(after.city, site->frontage.from, shaped.entrance) ||
                    WithinOneHop(after.city, site->frontage.to, shaped.entrance))
            << "the new site stands where the old workplace stood";
        EXPECT_EQ(site->floors, 1U);
        EXPECT_EQ(rising->floorsDone, 1U);
        EXPECT_EQ(rising->owner, shaped.owner);
        EXPECT_EQ(rising->costSoFar, 0) << "nothing paid yet: the walk ran before";
        EXPECT_TRUE(Chronicked(after, sim::EventKind::Redevelopment, shaped.owner))
            << "the chronicle tells of the workplace coming down";
        EXPECT_GE(after.today.projectsStarted, 1)
            << "the day counts the site it started";
    }

    // Night 5: the site's first floor goes up. No second redevelopment: the
    // old workplace is gone, the new site stands under its project, and the
    // generated workplaces stand in two hands.
    world.RunFor(sim::kMinutesPerDay);
    {
        const sim::WorldState& after = world.State();
        const sim::Project* rising =
            ProjectOf(after.projects, sim::ProjectKind::Build,
                      sim::ProjectReason::Redevelopment);
        ASSERT_TRUE(rising != nullptr);
        EXPECT_EQ(rising->daysLeft, drawn - 1);
        const sim::Building* site = BuildingWithId(after, rising->building);
        ASSERT_TRUE(site != nullptr);
        EXPECT_EQ(site->floors, 2U);
        EXPECT_EQ(rising->floorsDone, 2U);
        EXPECT_TRUE(ProjectOf(after.projects, sim::ProjectKind::Demolish,
                              sim::ProjectReason::Redevelopment) == nullptr)
            << "the rule reads no workplace it may take down";
    }

    // The city stands valid, and saves and loads with the new site standing.
    const sim::WorldState& after = world.State();
    EXPECT_TRUE(sim::ValidateWorldState(after).has_value())
        << sim::ValidateWorldState(after).error();
    auto json = sim::SerializeWorld(after);
    ASSERT_TRUE(json.has_value());
    auto loaded = sim::DeserializeWorld(*json);
    ASSERT_TRUE(loaded.has_value()) << loaded.error();
    auto resumed = sim::World::FromState(std::move(*loaded));
    ASSERT_TRUE(resumed.has_value()) << resumed.error();
    EXPECT_TRUE(BuildingWithId(resumed->State(), shaped.block) == nullptr);
    EXPECT_TRUE(ProjectOf(resumed->State().projects, sim::ProjectKind::Build,
                          sim::ProjectReason::Redevelopment) != nullptr);
}