// The owner's-rule tests of task S7c (redevelopment), split off
// `ConstructionTests.cpp` to make room: `World::ReviewRedevelopment`
// (sim/src/ConstructionRedevelopment.cpp) reads the nightly shortage and,
// while homes are short, walks the habitats oldest first: the first whose
// owner sees a payback in rebuilding it - the new floors' nightly rent over
// the old one's, times `paybackNights`, against the demolition, the new
// site's supplies and the rent lost over the notice, with the owner holding
// twice the cost - goes down for a newer, higher one, at most one a night.
// When a redevelopment's demolition ends its nights, the Build site of the
// new floors starts on the frontage near where the erased building stood, the
// same pass (spec step 4; task X, steps X7c1 and X7c2). The tests hand-make
// the only city the rule can read: a generated city's habitats are made
// ineligible one room at a time, a 4-floor corporation-owned habitat is
// raised on the free land nearest the most central node with its homes full,
// and the nights run. The helpers the tests need - `Load`,
// `SectorOrganization`, `BuildingWithId` and the centrality the floor draw
// reads - are restated here the way they are in the sibling test files, so
// each file stands alone.

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <format>
#include <map>
#include <numbers>
#include <set>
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

namespace sim = mechapunk::sim;

namespace {

sim::World Load(sim::WorldState state) {
    auto world = sim::World::FromState(std::move(state));
    EXPECT_TRUE(world.has_value()) << world.error();
    return std::move(*world);
}

// The economy's organization of a sector, in the order `Economy` keeps them;
// the city has one Utilities organization, the power and water corporation
// (Founding.cpp), which the hand-made block's owner is.
[[nodiscard]] const sim::Organization* SectorOrganization(
    const sim::WorldState& state, sim::Sector sector) {
    for (const sim::Organization& organization : state.economy.organizations) {
        if (organization.sector == sector) {
            return &organization;
        }
    }
    return nullptr;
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

// True when `node` is `a` or stands on an edge with `a` - within one hop of
// it on the street grid.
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

// How close an intersection is to the middle of the grid (City.cpp, not
// exported): 1 at the middle, 0 at the corners.
[[nodiscard]] double CentralityOf(sim::NodeId node, std::uint32_t gridSize) {
    const double half = (static_cast<double>(gridSize) - 1.0) / 2.0;
    if (half <= 0.0) {
        return 1.0;
    }
    const double dx = static_cast<double>(node.value % gridSize) - half;
    const double dz = static_cast<double>(node.value / gridSize) - half;
    return std::clamp(1.0 - (std::sqrt((dx * dx) + (dz * dz)) /
                             (half * std::numbers::sqrt2)),
                      0.0, 1.0);
}

// How much a city of `residents` rises in the middle (City.cpp).
[[nodiscard]] double UrbanityOf(std::uint32_t residents) {
    constexpr double kTownResidents = 500.0;
    constexpr double kCityResidents = 6000.0;
    return std::clamp((static_cast<double>(residents) - kTownResidents) /
                          (kCityResidents - kTownResidents),
                      0.0, 1.0);
}

// A whole number between `edge` and `central` by the corner's centrality
// (City.cpp's `Lerp`).
[[nodiscard]] std::uint32_t LerpOf(std::uint32_t edge, std::uint32_t central,
                                   double centrality) {
    return edge + static_cast<std::uint32_t>(
                      std::lround(static_cast<double>(central - edge) * centrality));
}

// What shaping a city for the tests hands back.
struct ShapedCity {
    sim::EntityId owner{};        // The Utilities corporation: the block's owner.
    sim::EntityId block{};        // The hand-made 4-floor habitat.
    sim::Frontage frontage{};     // The frontage the block stands on (task X,
                                  // step X7c2): generation writes no plots, so
                                  // the land, not a corner, decides where.
    sim::NodeId entrance{};       // The block's entrance: `EntranceOf` its
                                  // frontage, the edge end nearer the lot.
    std::vector<sim::EntityId> blockRooms;  // Its 16 apartment rooms.
    std::set<std::uint64_t> blockRoomIds;   // The same, for quick reading.
    std::vector<sim::EntityId> tenants;     // The 16 robots living in them.
    // Who lives where after the shaping, for the fabricated days: the dorm
    // beds first, then the four market classes.
    std::array<std::int64_t, 5> residents{};
    std::uint32_t gridSize = 0;
    sim::NodeId central{};        // The most central intersection.
};

// Shapes a generated city so the rule has exactly one habitat to read:
// - every market apartment room takes one robot, so the homes are full and
//   `homesShort` reads a shortage once the streak of nights is there;
// - every generated habitat hands one of its occupied apartment rooms to a
//   robot owner, so its rooms are owned by two hands and the rule never
//   reads it (a robot-bought room disqualifies a building, Property.cpp);
// - the free land near the most central node takes a hand-made 4-floor
//   habitat of 16 studios the corporation owns, 16 tenants pinned at home
//   for the notice's nights (task X, step X7c2: a frontage on the land, not
//   a plot, and the entrance `EntranceOf` puts on it);
// - the corporation's credits are topped up, and `economy.created` with
//   them, so the money still adds up (rule 2) and the owner holds twice the
//   cost the rule reads.
ShapedCity ShapeCity(sim::WorldState& state) {
    ShapedCity shaped;

    // The owner: the city's one Utilities organization (Founding.cpp). The
    // rule reads a cost of at most `demolitionCostNight` + 12 x
    // `siteSuppliesNight` + the old rent x 15 - some 14600 credits - and the
    // owner must hold twice it; the top-up is booked as created money.
    sim::Organization* ownerOrganization = nullptr;
    for (sim::Organization& organization : state.economy.organizations) {
        if (organization.sector == sim::Sector::Utilities) {
            ownerOrganization = &organization;
            break;
        }
    }
    EXPECT_TRUE(ownerOrganization != nullptr)
        << "the city has a power and water corporation";
    if (ownerOrganization == nullptr) {
        return shaped;
    }
    shaped.owner = ownerOrganization->id;
    ownerOrganization->credits += 18500;
    state.economy.created += 18500;

    // The grid and its middle: the nodes fill a square grid, and the most
    // central intersection is the one the estimate's draw reads highest.
    shaped.gridSize = static_cast<std::uint32_t>(
        std::llround(std::sqrt(static_cast<double>(state.city.nodes.size()))));
    double bestCentrality = -1.0;
    for (const sim::CityNode& node : state.city.nodes) {
        const double centrality = CentralityOf(node.id, shaped.gridSize);
        if (centrality > bestCentrality) {
            bestCentrality = centrality;
            shaped.central = node.id;
        }
    }

    // The shaping: every market apartment room, in city order, takes one
    // robot - the robots in id order, one a room - so every home the market
    // sells is let and the dorm beds stay free for the eviction.
    std::vector<sim::EntityId> marketRooms;
    for (const sim::Building& building : state.city.buildings) {
        for (const sim::Room& room : building.rooms) {
            if (room.kind == sim::RoomKind::Apartment &&
                room.apartmentClass >= sim::ApartmentClass::Studio) {
                marketRooms.push_back(room.id);
            }
        }
    }
    EXPECT_LE(marketRooms.size(), state.robots.size())
        << "there are robots enough to fill the market";
    std::size_t robot = 0;
    for (const sim::EntityId room : marketRooms) {
        if (robot == state.robots.size()) {
            break;
        }
        state.robots[robot].apartment = room;
        state.robots[robot].location = room;
        ++robot;
    }

    // The surgery: every generated habitat hands one apartment room to a
    // robot owner - an occupied one where there is one, so no sale can give
    // it back (TradeProperty sells only vacant rooms, Property.cpp). The
    // rooms of a generated habitat then stand in two hands, and the rule's
    // candidate check skips the building whatever the economy holds.
    std::set<std::uint64_t> occupied;
    for (const sim::Robot& resident : state.robots) {
        occupied.insert(resident.apartment.value);
    }
    const sim::EntityId robotOwner = state.robots.front().id;
    for (sim::Building& building : state.city.buildings) {
        if (building.kind != sim::BuildingKind::Habitat) {
            continue;
        }
        sim::Room* flip = nullptr;
        for (sim::Room& room : building.rooms) {
            if (room.kind != sim::RoomKind::Apartment) {
                continue;
            }
            if (flip == nullptr) {
                flip = &room;
            }
            if (occupied.contains(room.id.value)) {
                flip = &room;
                break;
            }
        }
        if (flip != nullptr) {
            flip->owner = robotOwner;
        }
    }

    // The hand-made block: the free land near the most central node takes a
    // 4-floor Habitat of 16 studios - 4 a floor, rent 50, the corporation the
    // owner (task X, step X7c2: generation writes no plots, so `FindFrontage`
    // finds a frontage the block's default 26 by 22 lot fits on the land, and
    // the block stands where `EntranceOf` puts it - the edge end nearer the
    // lot). The allocator's ids are the highest there is, so the block stands
    // at the end of `city.buildings`, still sorted by id, and its rooms
    // ascend within it.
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

    shaped.block = state.ids.Allocate();
    std::vector<sim::Room> rooms;
    std::uint32_t home = 0;
    for (std::uint32_t floor = 0; floor != 4; ++floor) {
        for (std::uint32_t unit = 0; unit != 4; ++unit) {
            ++home;
            rooms.push_back(sim::Room{
                .id = state.ids.Allocate(),
                .name = std::format("Home {}", home),
                .kind = sim::RoomKind::Apartment,
                .floor = floor,
                .capacity = 1,
                .rent = 50,
                .owner = shaped.owner,
                .apartmentClass = sim::ApartmentClass::Studio,
            });
            shaped.blockRooms.push_back(rooms.back().id);
            shaped.blockRoomIds.insert(rooms.back().id.value);
        }
    }
    state.city.buildings.push_back(sim::Building{
        .id = shaped.block,
        .name = "Redevelopment Block",
        .kind = sim::BuildingKind::Habitat,
        .entrance = shaped.entrance,
        .floors = 4,
        .rooms = std::move(rooms),
        .frontage = shaped.frontage,
    });

    // The tenants: 16 robots, one a room, pinned at home for the notice's
    // nights - a clean bill and little money (the move-up threshold is 500),
    // resting where they stand, no commute planned, and the next action at a
    // time past the five nights the tests run, so `Act` never sends them
    // out and the eviction is the only way they leave.
    std::size_t tenantRobot = marketRooms.size();
    for (std::size_t i = 0; i != shaped.blockRooms.size(); ++i) {
        if (tenantRobot + i >= state.robots.size()) {
            break;
        }
        sim::Robot& robot = state.robots[tenantRobot + i];
        robot.apartment = shaped.blockRooms[i];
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
        shaped.tenants.push_back(robot.id);
    }

    // Who lives where after the shaping, for the fabricated days.
    std::map<std::uint64_t, sim::ApartmentClass> classOf;
    for (const sim::Building& building : state.city.buildings) {
        for (const sim::Room& room : building.rooms) {
            if (room.kind == sim::RoomKind::Apartment) {
                classOf[room.id.value] = room.apartmentClass;
            }
        }
    }
    for (const sim::Robot& resident : state.robots) {
        const auto found = classOf.find(resident.apartment.value);
        if (found == classOf.end()) {
            continue;
        }
        const std::size_t index = static_cast<std::size_t>(found->second);
        if (index >= 1 && index <= 4) {
            shaped.residents[index - 1] += 1;
        }
    }
    return shaped;
}

// Writes `streakNights` days of full homes by hand: generation leaves no
// history, and `homesShort` reads the last `streakNights` days before it
// will say homes are short. The real day one follows the fabricated ones at
// the first midnight and must read the same - the market is full then too.
void FabricateFullHomes(sim::WorldState& state, const ShapedCity& shaped) {
    const std::uint64_t streak =
        static_cast<std::uint64_t>(state.settings.construction.streakNights);
    for (std::uint64_t day = 1; day != streak + 1; ++day) {
        sim::DailyStats stats;
        stats.day = day;
        stats.counted = sim::DayCounters{};
        stats.population = static_cast<std::int64_t>(state.robots.size());
        stats.unemployed = 0;
        stats.residentsByClass = shaped.residents;
        state.history.push_back(stats);
    }
}

}  // namespace

// The owner's rule on a hand-made city (task S7c): a 4-floor habitat owned
// by the power and water corporation stands on the free land nearest the most
// central node, its homes full, and homes have been short for the streak. The
// night the rule
// runs it picks the block - the only habitat it may read - and pushes a
// Demolish project with the notice standing. The notice's nights run: the
// tenants move out the way an eviction moves them, the notice counts down,
// and the night it reaches 0 and the block holds nobody, the floors come
// down all at once (the default rate takes 4 floors a night) and the Build
// site of the new floors starts on the very node the block stood on, the
// chronicle telling of it the same pass. The site's first floor goes up the
// night after, and the city stays valid and savable throughout.
TEST(Construction, ARedevelopmentTearsDownAnOldHabitatAndRaisesANewOneOnItsPlot) {
    sim::WorldState state = sim::World::Generate({.seed = 5, .robots = 1000}).State();
    const ShapedCity shaped = ShapeCity(state);
    ASSERT_EQ(shaped.blockRooms.size(), 16U);
    ASSERT_EQ(shaped.tenants.size(), 16U);
    FabricateFullHomes(state, shaped);

    const std::uint32_t notice =
        static_cast<std::uint32_t>(state.settings.construction.noticeNights);
    ASSERT_GE(notice, 1U) << "the default notice gives the tenants nights to move";
    sim::World world = Load(std::move(state));

    // The floors the new site draws: the corner's centrality over the city's
    // urbanity, the range generation gives for it - the same range the
    // estimate's draw reads and the site's own floors.
    const sim::WorldState& start = world.State();
    const double centrality =
        CentralityOf(shaped.central, shaped.gridSize) *
        UrbanityOf(static_cast<std::uint32_t>(start.robots.size()));
    const std::uint32_t drawnLow = LerpOf(
        static_cast<std::uint32_t>(start.settings.city.minFloors),
        static_cast<std::uint32_t>(start.settings.city.minCentralFloors),
        centrality);
    const std::uint32_t drawnHigh = LerpOf(
        static_cast<std::uint32_t>(start.settings.city.maxFloors),
        static_cast<std::uint32_t>(start.settings.city.maxCentralFloors),
        centrality);
    ASSERT_LE(drawnLow, drawnHigh);

    // Night 1: the rule reads the shortage and picks the block. The
    // demolition's nights are ceil(4 / the rate) - one at the default - and
    // the notice stands whole: the project is pushed after the night's walk,
    // so nothing has counted yet. A HomesShort site may start the same night
    // (homes are short); the readings below name the Redevelopment projects.
    world.RunFor(sim::kMinutesPerDay);
    {
        const sim::WorldState& after = world.State();
        const sim::Project* going =
            ProjectOf(after.projects, sim::ProjectKind::Demolish,
                      sim::ProjectReason::Redevelopment);
        ASSERT_TRUE(going != nullptr) << "the owner's rule picks the old habitat";
        EXPECT_EQ(going->building, shaped.block);
        EXPECT_EQ(going->owner, shaped.owner);
        EXPECT_EQ(going->daysLeft, 1U)
            << "the default rate takes a 4-floor block down in one night";
        EXPECT_EQ(going->noticeLeft, notice);
        EXPECT_FALSE(Chronicked(after, sim::EventKind::Redevelopment, shaped.owner))
            << "the decision alone tells no story yet";
    }

    // Night 2: the move-out. Every tenant's apartment is out of the block -
    // the eviction moves them to the cheapest free bed, the dormitories -
    // and the notice counts down. The block still stands.
    world.RunFor(sim::kMinutesPerDay);
    {
        const sim::WorldState& after = world.State();
        for (const sim::Robot& robot : after.robots) {
            EXPECT_FALSE(shaped.blockRoomIds.contains(robot.apartment.value))
                << "night 2: " << robot.name << " still calls the block home";
        }
        const sim::Project* going =
            ProjectOf(after.projects, sim::ProjectKind::Demolish,
                      sim::ProjectReason::Redevelopment);
        ASSERT_TRUE(going != nullptr);
        EXPECT_EQ(going->noticeLeft, notice - 1);
        const sim::Building* standing = BuildingWithId(after, shaped.block);
        ASSERT_TRUE(standing != nullptr) << "night 2: the block still stands";
        EXPECT_EQ(standing->floors, 4U);
    }

    // Night 3: the notice runs down; the block waits, holding nobody.
    world.RunFor(sim::kMinutesPerDay);
    {
        const sim::WorldState& after = world.State();
        const sim::Project* going =
            ProjectOf(after.projects, sim::ProjectKind::Demolish,
                      sim::ProjectReason::Redevelopment);
        ASSERT_TRUE(going != nullptr);
        EXPECT_EQ(going->noticeLeft, notice - 2);
        const sim::Building* standing = BuildingWithId(after, shaped.block);
        ASSERT_TRUE(standing != nullptr) << "night 3: the block still stands";
        EXPECT_EQ(standing->floors, 4U);
    }

    // Night 4: the notice reaches 0 and the block holds nobody: the floors
    // come down, the building is gone, and the Build site of the new floors
    // starts on the frontage near where the block stood - the block's own
    // frontage when the new lot fits it, a frontage `FindFrontage` finds near
    // the old entrance otherwise - not the nearest free land - the same pass,
    // its ground floor finished and its nights drawn. The chronicle tells of
    // it, the account the owner.
    world.RunFor(sim::kMinutesPerDay);
    std::uint32_t drawn = 0;
    {
        const sim::WorldState& after = world.State();
        EXPECT_TRUE(BuildingWithId(after, shaped.block) == nullptr)
            << "night 4: the notice ran and the block holds nobody";
        EXPECT_TRUE(ProjectOf(after.projects, sim::ProjectKind::Demolish,
                              sim::ProjectReason::Redevelopment) == nullptr)
            << "the demolition ends with its building";
        const sim::Project* rising =
            ProjectOf(after.projects, sim::ProjectKind::Build,
                      sim::ProjectReason::Redevelopment);
        ASSERT_TRUE(rising != nullptr)
            << "night 4: the new site starts on the old node";
        drawn = rising->daysLeft;
        EXPECT_GE(drawn, drawnLow);
        EXPECT_LE(drawn, drawnHigh);
        const sim::Building* site = BuildingWithId(after, rising->building);
        ASSERT_TRUE(site != nullptr);
        // The new site stands where the old block stood (task X, step X7c2):
        // on a frontage near the old entrance, and its entrance is where
        // `EntranceOf` puts it - the edge end nearer the lot - not the old
        // entrance node itself.
        EXPECT_TRUE(site->frontage.IsSet()) << "the new site has a frontage";
        EXPECT_EQ(site->entrance,
                  sim::EntranceOf(after.city, site->frontage, site->lotWidth))
            << "the entrance at the edge end nearer the lot";
        EXPECT_TRUE(WithinOneHop(after.city, site->frontage.from, shaped.entrance) ||
                    WithinOneHop(after.city, site->frontage.to, shaped.entrance))
            << "the new site stands where the old block stood";
        EXPECT_EQ(site->floors, 1U);
        EXPECT_EQ(rising->floorsDone, 1U);
        EXPECT_EQ(rising->owner, shaped.owner);
        EXPECT_EQ(rising->costSoFar, 0) << "nothing paid yet: the walk ran before";
        EXPECT_TRUE(Chronicked(after, sim::EventKind::Redevelopment, shaped.owner))
            << "the chronicle tells of the block coming down";
    }

    // Night 5: the site's first floor goes up. No second redevelopment: the
    // rule fires at most once a night, and the habitats it may read are gone.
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
            << "the rule reads no habitat it may take down";
    }

    // The city stands valid, and saves and loads with the new site standing
    // and the old block gone.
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

// The rule's gate (task S7c): homes short reads the last `streakNights` days
// of history, and generation leaves none. The same hand-made city,
// redevelopment-ready in every other respect - the corporation's homes full,
// the owner holding twice the cost - runs four nights on its own record:
// four days, fewer than the streak, however full the homes. Without the
// streak the rule returns before it reads a candidate: no project of any
// kind grows, no chronicle line is told, and the old block stands.
TEST(Construction, RedevelopmentWaitsUntilHomesHaveBeenShortForTheStreak) {
    sim::WorldState state = sim::World::Generate({.seed = 5, .robots = 1000}).State();
    const ShapedCity shaped = ShapeCity(state);
    ASSERT_EQ(shaped.blockRooms.size(), 16U);
    // No fabricated history: the city writes its own days, and four nights
    // write four - fewer than the streak `homesShort` reads.
    sim::World world = Load(std::move(state));

    for (std::uint32_t night = 1; night != 5; ++night) {
        world.RunFor(sim::kMinutesPerDay);
        const sim::WorldState& after = world.State();
        EXPECT_TRUE(ProjectOf(after.projects, sim::ProjectKind::Demolish,
                              sim::ProjectReason::Redevelopment) == nullptr)
            << "night " << night << ": homes have not been short for the streak";
    }

    const sim::WorldState& after = world.State();
    EXPECT_LT(after.history.size(),
              static_cast<std::size_t>(after.settings.construction.streakNights))
        << "the city wrote its own days, fewer than the streak";
    EXPECT_TRUE(after.projects.empty())
        << "no shortage reads the streak: no site starts, no rule runs";
    EXPECT_FALSE(Chronicked(after, sim::EventKind::Redevelopment, shaped.owner));
    const sim::Building* standing = BuildingWithId(after, shaped.block);
    ASSERT_TRUE(standing != nullptr) << "the old block stands";
    EXPECT_EQ(standing->floors, 4U);
    EXPECT_EQ(standing->rooms.size(), 16U);
    for (const sim::Robot& robot : after.robots) {
        EXPECT_TRUE(shaped.blockRoomIds.contains(robot.apartment.value) ||
                    !std::ranges::contains(shaped.tenants, robot.id))
            << robot.name << " left the block without a notice";
    }
}

// A habitat that stands as high as the least its land now holds is not torn
// down, however a lucky estimate reads (the owner's rule, `LeastHabitatFloors`
// in ConstructionRules.hpp): the same hand-made block, homes full and short
// for the streak, stands as high as the highest a central habitat is ever
// drawn, and the night the rule runs it pushes no Demolish project. Without
// the floor, a new block rose at `habitatFloors` and came down the week it
// stood for a taller one.
TEST(Construction, AHabitatAsHighAsItsLandHoldsIsNotRedeveloped) {
    sim::WorldState state = sim::World::Generate({.seed = 5, .robots = 1000}).State();
    const ShapedCity shaped = ShapeCity(state);
    ASSERT_EQ(shaped.blockRooms.size(), 16U);
    for (sim::Building& building : state.city.buildings) {
        if (building.id == shaped.block) {
            building.floors = static_cast<std::uint32_t>(state.settings.city.maxCentralFloors) + 1;
        }
    }
    FabricateFullHomes(state, shaped);
    sim::World world = Load(std::move(state));
    world.RunFor(2 * sim::kMinutesPerDay);
    EXPECT_EQ(ProjectOf(world.State().projects, sim::ProjectKind::Demolish,
                        sim::ProjectReason::Redevelopment),
              nullptr)
        << "a block as high as its land holds stands";
}
