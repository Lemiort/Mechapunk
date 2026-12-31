// Rules of the city's plots and floors that no other test held: which lots and
// frontages a loaded city may have, empty units, a mall's stores, floors that
// hold what their shape allows, station track, and the night's random draws.

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/Land.hpp"
#include "mechapunk/sim/Random.hpp"
#include "mechapunk/sim/Venues.hpp"
#include "mechapunk/sim/World.hpp"
#include "mechapunk/sim/architect/BuildingPlan.hpp"
#include "mechapunk/sim/architect/KitPlan.hpp"
#include "mechapunk/sim/architect/LabPlan.hpp"
#include "mechapunk/sim/architect/PlanRooms.hpp"
#include "mechapunk/sim/architect/RoomUnits.hpp"

namespace sim = mechapunk::sim;

namespace {

sim::City Generate(std::uint64_t seed, std::uint32_t residents) {
    sim::Pcg32 random = sim::Pcg32::FromSeed(seed);
    sim::EntityIdAllocator ids;
    return sim::GenerateCity({.residents = residents}, random, ids);
}

sim::World Load(sim::WorldState state) {
    auto world = sim::World::FromState(std::move(state));
    EXPECT_TRUE(world.has_value()) << world.error();
    return std::move(*world);
}

std::string ErrorOf(const sim::WorldState& state) {
    const auto valid = sim::ValidateWorldState(state);
    return valid.has_value() ? std::string{} : valid.error();
}

}  // namespace

// A loaded building whose lot is a metre under its style's least or over its
// most is refused.
// REQ-121
TEST(CityRules, ALotOutsideItsStylesRangeIsRefused) {
    const sim::WorldState good = sim::World::Generate({.seed = 3, .robots = 100}).State();
    ASSERT_EQ(ErrorOf(good), "");
    // The building after City Hall, the station and the square, whose lots the centre fixes.
    const mechapunk::LotRange range = mechapunk::LotRangeOf(good.city.buildings.at(3));
    const auto errorWith = [&](int width, int depth) {
        sim::WorldState state = good;
        state.city.buildings.at(3).lotWidth = static_cast<std::uint32_t>(width);
        state.city.buildings.at(3).lotDepth = static_cast<std::uint32_t>(depth);
        return ErrorOf(state);
    };
    for (const auto& [width, depth] :
         {std::pair{range.minWidth - 1, range.minDepth}, std::pair{range.maxWidth + 1, range.minDepth},
          std::pair{range.minWidth, range.minDepth - 1}, std::pair{range.minWidth, range.maxDepth + 1}}) {
        EXPECT_NE(errorWith(width, depth).find("has a lot of"), std::string::npos)
            << width << " x " << depth;
    }
}

// REQ-169
TEST(CityRules, ABuildingWithoutAFrontageIsRefused) {
    sim::WorldState state = sim::World::Generate({.seed = 3, .robots = 100}).State();
    state.city.buildings.at(3).frontage = {};
    EXPECT_NE(ErrorOf(state).find("has no frontage"), std::string::npos) << ErrorOf(state);
}

// Streets are 22 m wide: a 16 m carriageway between two 3 m pavements. Every
// plot of a city begins on the street line, 11 m from the centre; the
// building's own wall stands its 1 m margin behind it.
// REQ-163
TEST(CityRules, EveryPlotBeginsElevenMetresFromTheStreetsCentre) {
    EXPECT_EQ(sim::kStreetWidthMeters, 22);
    EXPECT_EQ(sim::kPavementMeters, 3);
    EXPECT_EQ(sim::kStreetWidthMeters - (2 * sim::kPavementMeters), 16);
    const sim::City city = Generate(6, 300);
    for (const sim::Building& building : city.buildings) {
        const sim::LandRect lot =
            sim::LotRect(city, building.frontage, building.lotWidth, building.lotDepth);
        const sim::CityNode& from = city.nodes.at(building.frontage.from.value);
        const sim::CityNode& to = city.nodes.at(building.frontage.to.value);
        const bool alongX = from.z == to.z;
        const std::int32_t centre = alongX ? from.z : from.x;
        const std::int32_t low = (alongX ? lot.z0 : lot.x0) - sim::kLotMarginMeters;
        const std::int32_t high = (alongX ? lot.z1 : lot.x1) + sim::kLotMarginMeters;
        EXPECT_EQ(low > centre ? low - centre : centre - high, 11) << building.name;
    }
}

// The shop units no store took stand as empty, ownerless rooms that hold
// nobody, and a city with them loads; any other room must hold someone.
// REQ-129
TEST(CityRules, ShopUnitsNobodyTookStandEmptyAndOwnerless) {
    std::size_t empty = 0;
    std::size_t stores = 0;
    for (std::uint64_t seed = 1; seed <= 4; ++seed) {
        const sim::WorldState state = sim::World::Generate({.seed = seed, .robots = 400}).State();
        EXPECT_EQ(ErrorOf(state), "");
        for (const sim::Building& building : state.city.buildings) {
            if (building.kind != sim::BuildingKind::Habitat) {
                continue;
            }
            for (const sim::Room& room : building.rooms) {
                stores += sim::IsVenue(room.kind) ? 1 : 0;
                if (room.kind != sim::RoomKind::VacantStore) {
                    continue;
                }
                ++empty;
                EXPECT_EQ(room.name, "Empty Unit");
                EXPECT_EQ(room.floor, 0U);
                EXPECT_EQ(room.capacity, 0U);
                EXPECT_FALSE(room.owner.IsValid());
            }
        }
    }
    EXPECT_GT(empty, 0U);
    EXPECT_GT(stores, 0U);

    sim::WorldState state = sim::World::Generate({.seed = 1, .robots = 100}).State();
    for (sim::Building& building : state.city.buildings) {
        for (sim::Room& room : building.rooms) {
            if (sim::IsVenue(room.kind)) {
                room.capacity = 0;
            }
        }
    }
    EXPECT_NE(ErrorOf(state).find("floor or capacity"), std::string::npos) << ErrorOf(state);
}

// A mall has one store for every shop and kiosk unit of its plan, each of a
// size its kind may have, and a supermarket in the hall at its end; its jobs
// are the few its staff need, not its guests.
// REQ-176 REQ-336
TEST(CityRules, AMallOpensEveryShopAndKioskUnitAsAStore) {
    std::size_t malls = 0;
    for (std::uint64_t seed = 1; seed <= 12 && malls < 3; ++seed) {
        const sim::City city = Generate(seed, 2000);
        for (const sim::Building& building : city.buildings) {
            if (building.style != sim::BuildingStyle::Mall) {
                continue;
            }
            ++malls;
            std::set<std::pair<std::uint32_t, std::uint32_t>> units;
            std::pair<std::uint32_t, std::uint32_t> supermarket{99, 99};
            for (const mechapunk::LabFloorPlan& plan :
                 mechapunk::PlanInterior(mechapunk::WorkplacePlanParams(building)).floors) {
                for (std::size_t unit = 0; unit < plan.units.size(); ++unit) {
                    const mechapunk::LabSpace space = plan.units[unit].kind;
                    if (mechapunk::IsShop(space) || space == mechapunk::LabSpace::Kiosk) {
                        units.emplace(plan.floor, static_cast<std::uint32_t>(unit));
                    }
                    if (mechapunk::IsSupermarket(plan.units[unit])) {
                        supermarket = {plan.floor, static_cast<std::uint32_t>(unit)};
                        units.insert(supermarket);
                    }
                }
            }
            EXPECT_FALSE(units.empty());
            std::set<std::pair<std::uint32_t, std::uint32_t>> stores;
            for (const sim::Room& room : building.rooms) {
                const sim::VenueRules* rules = sim::FindVenueRules(room.kind);
                ASSERT_NE(rules, nullptr) << room.name;
                EXPECT_TRUE(stores.emplace(room.floor, room.unit).second) << room.name;
                if (std::pair{room.floor, room.unit} == supermarket) {
                    EXPECT_EQ(room.kind, sim::RoomKind::Shop);
                    EXPECT_GT(room.capacity, rules->maxCapacity) << room.name;
                    EXPECT_LE(room.capacity, 40U) << room.name;
                    continue;
                }
                EXPECT_GE(room.capacity, rules->minCapacity) << room.name;
                EXPECT_LE(room.capacity, rules->maxCapacity) << room.name;
            }
            EXPECT_EQ(supermarket.first, 0U) << "no supermarket";
            EXPECT_EQ(stores, units);
        }
    }
    EXPECT_GT(malls, 0U);
}

// A smaller floor holds fewer workspaces and homes, and a floor too small for
// the home asked for is cut into smaller ones, not left empty.
// REQ-094
TEST(CityRules, ASmallerFloorHoldsFewerRooms) {
    sim::Building office{.id = sim::EntityId{7},
                         .kind = sim::BuildingKind::Workplace,
                         .floors = 20,
                         .style = sim::BuildingStyle::PointTower};
    EXPECT_GT(mechapunk::WorkspacesOnFloor(office, 1), 0U);
    office.style = sim::BuildingStyle::Setback;
    EXPECT_LT(mechapunk::WorkspacesOnFloor(office, 19), mechapunk::WorkspacesOnFloor(office, 1));

    const auto homesOn = [](std::uint32_t width, const std::array<std::uint16_t, 4>& demand) {
        sim::Building block{.id = sim::EntityId{7},
                            .kind = sim::BuildingKind::Habitat,
                            .floors = 5,
                            .style = sim::BuildingStyle::Slab};
        const mechapunk::LotRange range = mechapunk::LotRangeOf(block);
        block.lotWidth = std::clamp(width, static_cast<std::uint32_t>(range.minWidth),
                                    static_cast<std::uint32_t>(range.maxWidth));
        block.lotDepth = 16U;
        const mechapunk::LabInterior interior =
            mechapunk::PlanInterior(mechapunk::HabitatPlanParams(block, demand));
        std::vector<sim::ApartmentClass> homes;
        for (const auto& [unit, kind] : mechapunk::HomesOfFloor(block, interior.floors.at(2), 2)) {
            homes.push_back(kind);
        }
        return homes;
    };
    const std::array<std::uint16_t, 4> studios{100, 0, 0, 0};
    EXPECT_LT(homesOn(0, studios).size(), homesOn(400, studios).size());
    // Three-bedroom homes only: what is left of the floor still becomes homes.
    const std::vector<sim::ApartmentClass> large = homesOn(0, {0, 0, 0, 100});
    EXPECT_FALSE(large.empty());
    EXPECT_TRUE(std::ranges::any_of(large, [](sim::ApartmentClass kind) {
        return kind != sim::ApartmentClass::Penthouse;
    }));
}

// The stairs and lifts stand at one place on every floor, the ground floor is
// full, and a floor of machines has no workspace.
// REQ-096
TEST(CityRules, TheCoreStandsAtOnePlaceOnEveryFloor) {
    const sim::City city = Generate(6, 600);
    std::size_t checked = 0;
    for (const sim::Building& building : city.buildings) {
        if (building.kind != sim::BuildingKind::Habitat) {
            continue;
        }
        const mechapunk::LabInterior interior =
            mechapunk::PlanInterior(mechapunk::HabitatPlanParams(building, {30, 30, 12, 4}));
        ASSERT_FALSE(interior.floors.empty()) << building.name;
        const mechapunk::LabRect& core = interior.floors.front().core;
        // A tower's core stands in the middle of its floors with homes all
        // round it, so it has no lobby on the street wall, and its walls may
        // cut into the core where the top steps back: the shafts still go on
        // through the same place.
        if (building.style == sim::BuildingStyle::PointTower ||
            building.style == sim::BuildingStyle::TwinTowers) {
            for (const mechapunk::LabFloorPlan& plan : interior.floors) {
                constexpr float kWall = 0.31F;  // LabParams::wallThickness, 0.3 m.
                EXPECT_NEAR(plan.core.x0, core.x0, kWall) << building.name << " floor " << plan.floor;
                EXPECT_NEAR(plan.core.x1, core.x1, kWall) << building.name << " floor " << plan.floor;
                EXPECT_NEAR(plan.core.z0, core.z0, kWall) << building.name << " floor " << plan.floor;
                EXPECT_NEAR(plan.core.z1, core.z1, kWall) << building.name << " floor " << plan.floor;
            }
            ++checked;
            continue;
        }
        for (const mechapunk::LabFloorPlan& plan : interior.floors) {
            EXPECT_EQ(plan.core.x0, core.x0) << building.name << " floor " << plan.floor;
            EXPECT_EQ(plan.core.x1, core.x1) << building.name << " floor " << plan.floor;
            EXPECT_EQ(plan.core.z0, std::max(core.z0, plan.inside.z0))
                << building.name << " floor " << plan.floor;
            EXPECT_EQ(plan.core.z1, core.z1) << building.name << " floor " << plan.floor;
        }
        // The ground floor has its lobby on the street wall; on deck access the
        // core itself stands there.
        const mechapunk::LabFloorPlan& ground = interior.floors.front();
        const auto lobby = std::ranges::find(ground.units, mechapunk::LabSpace::Lobby,
                                             &mechapunk::LabUnit::kind);
        EXPECT_EQ(lobby != ground.units.end() ? lobby->rect.z1 : ground.core.z1, ground.inside.z1)
            << building.name;
        ++checked;
    }
    EXPECT_GT(checked, 0U);

    const sim::Building tower{.id = sim::EntityId{7},
                              .kind = sim::BuildingKind::Workplace,
                              .floors = 40,
                              .style = sim::BuildingStyle::Skyscraper};
    EXPECT_EQ(mechapunk::WorkspacesOnFloor(tower, 11), 0U) << "a floor of machines";
    EXPECT_GT(mechapunk::WorkspacesOnFloor(tower, 10), 0U);
    EXPECT_GE(mechapunk::WorkspacesOnFloor(tower, 0), mechapunk::WorkspacesOnFloor(tower, 39));
}

// A tall tower asks for two lifts; one whose floors have no room for that core
// takes one lift, and still has a core.
// REQ-175
TEST(CityRules, ASlimTowerTakesACoreOfOneLift) {
    // On the lots of today the tower's share of its lot leaves room for two; a
    // slimmer one does not.
    std::set<std::uint32_t> lifts;
    for (const float share : {0.6F, 0.9F}) {
        const mechapunk::StyleRules& rules = mechapunk::RulesOf(mechapunk::LabStyle::PointTower);
        mechapunk::KitParams params = mechapunk::DefaultsOf(mechapunk::LabStyle::PointTower);
        params.lotWidth = rules.minWidth;
        params.lotDepth = rules.minDepth;
        params.floors = 20;
        params.towerShare = share;
        const mechapunk::LabInterior interior = mechapunk::PlanInterior(mechapunk::Clamped(params));
        ASSERT_GT(interior.floors.size(), 8U);
        lifts.insert(interior.lifts);
        const mechapunk::LabFloorPlan& plan = interior.floors.at(5);
        EXPECT_GT(plan.core.Width(), 0.0F) << "no core at a share of " << share;
    }
    EXPECT_TRUE(lifts.contains(1U)) << "no tower was too slim for two lifts";
    EXPECT_TRUE(lifts.contains(2U)) << "no tower had room for two lifts";
}

// City Hall pays for every block of track to a station; one it cannot pay for
// stands unconnected and is tried again the next night.
// REQ-074
TEST(CityRules, AStationWaitsUntilCityHallCanPayForItsTrack) {
    sim::WorldState state =
        sim::World::Generate({.seed = 2, .robots = 30, .settings = sim::TownSettings()}).State();
    ASSERT_TRUE(state.city.stations.empty());
    state.settings.metro.minBuildings = 1000;  // The planner builds nothing itself.
    // Two stations at the ends of one street.
    const sim::CityEdge street = state.city.edges.front();
    state.city.stations.push_back({.node = street.from, .name = "First"});
    state.city.stations.push_back({.node = street.to, .name = "Second"});
    const auto hallOf = [](sim::WorldState& of) -> sim::Organization& {
        return *std::ranges::find(of.economy.organizations, sim::OrganizationKind::Government,
                                  &sim::Organization::kind);
    };
    state.settings.metro.trackCostPerBlock = 100000;
    ASSERT_LT(hallOf(state).credits, 100000);
    sim::World poor = Load(state);
    poor.RunFor(2 * sim::kMinutesPerDay);
    EXPECT_TRUE(poor.State().city.lines.empty());
    EXPECT_EQ(poor.State().city.stations.size(), 2U);

    // The same city, its waiting station now within City Hall's means.
    sim::WorldState waiting = poor.State();
    waiting.settings.metro.trackCostPerBlock = 7;
    ASSERT_GT(hallOf(waiting).credits, 1000) << "City Hall has nothing to build with";
    const auto spendingWith = [&](std::int64_t cost) {
        sim::WorldState at = waiting;
        at.settings.metro.trackCostPerBlock = cost;
        sim::World world = Load(std::move(at));
        world.RunFor(sim::kMinutesPerDay);
        EXPECT_EQ(world.State().city.lines.size(), 1U);
        return world.State().today.publicSpending;
    };
    // Seven credits a block more on the one block between them.
    EXPECT_EQ(spendingWith(14) - spendingWith(7), 7);
}

// Once jobs have been short for the streak, the night draws a height for every
// plain workplace of one owner, whether or not it is rebuilt; a night before that it
// draws nothing.
// REQ-231
TEST(CityRules, TheRedevelopmentDrawsBeginWhenJobsHaveBeenShortForTheStreak) {
    sim::WorldState base = sim::World::Generate({.seed = 5, .robots = 1000}).State();
    const auto streak = static_cast<std::uint64_t>(base.settings.construction.streakNights);
    ASSERT_EQ(streak, 7U);
    // Too many out of work today as well: the day just ended counts.
    for (std::size_t robot = 0; robot < 300; ++robot) {
        base.robots.at(robot).workspace = {};
        base.robots.at(robot).commuteAt = sim::kNoCommute;
    }
    base.settings.careers.hirePercent = 0;
    // Nothing pays for itself, so no workplace is chosen and all are looked at.
    base.settings.construction.paybackNights = 30;
    base.settings.construction.demolitionCostNight = 1000000;
    const auto randomAfter = [&](std::uint64_t shortNights) {
        sim::WorldState state = base;
        for (std::uint64_t day = 1; day <= streak; ++day) {
            sim::DailyStats stats;
            stats.day = day;
            stats.counted = sim::DayCounters{};
            stats.population = static_cast<std::int64_t>(state.robots.size());
            stats.unemployed = day + shortNights > streak ? stats.population / 2 : 0;
            state.history.push_back(stats);
        }
        sim::World day = Load(std::move(state));
        day.RunFor(sim::kMinutesPerDay - 1);
        // Nobody acts in the minute of midnight: what robots draw after the
        // night's rules would count as the rules' own.
        sim::WorldState evening = day.State();
        for (sim::Robot& robot : evening.robots) {
            if (robot.activity != sim::RobotActivity::Walking) {
                robot.nextActionAt = std::max(robot.nextActionAt, evening.tick + 10);
            }
        }
        sim::World world = Load(std::move(evening));
        world.RunFor(1);
        return world.State().random;
    };
    // How many numbers after "from" the stream stands at "to".
    const auto drawsBetween = [](sim::Pcg32 from, const sim::Pcg32& to) -> std::optional<std::size_t> {
        for (std::size_t draws = 0; draws != 10000; ++draws) {
            if (from.state == to.state) {
                return draws;
            }
            static_cast<void>(from.NextU32());
        }
        return std::nullopt;
    };
    std::size_t workplaces = 0;
    for (const sim::Building& building : base.city.buildings) {
        const bool special = building.style == sim::BuildingStyle::MiniMarket ||
                             building.style == sim::BuildingStyle::PoliceStation ||
                             building.style == sim::BuildingStyle::Hospital ||
                             building.style == sim::BuildingStyle::Warehouse ||
                             building.style == sim::BuildingStyle::Factory;
        workplaces += building.kind == sim::BuildingKind::Workplace && !special &&
                              std::ranges::any_of(building.rooms, [](const sim::Room& room) {
                                  return room.kind == sim::RoomKind::Workspace;
                              })
                          ? 1
                          : 0;
    }
    ASSERT_GT(workplaces, 3U);
    const sim::Pcg32 calm = randomAfter(0);
    // Tonight's day is the last of the streak, so six nights before it make seven.
    EXPECT_EQ(drawsBetween(calm, randomAfter(streak - 2)), std::optional<std::size_t>{0});
    const std::optional<std::size_t> draws = drawsBetween(calm, randomAfter(streak));
    ASSERT_TRUE(draws.has_value());
    // One for each, and one for the new workplace's own height.
    EXPECT_GE(*draws, workplaces);
}

// The architect's files name nothing of the app or its maths library, so the
// simulation builds without either.
// REQ-119
TEST(CityRules, TheArchitectNeedsNothingOfTheApp) {
    const std::filesystem::path root = MECHAPUNK_SOURCE_DIR;
    std::size_t files = 0;
    for (const char* folder : {"sim/include/mechapunk/sim/architect", "sim/src/architect"}) {
        for (const auto& entry : std::filesystem::directory_iterator(root / folder)) {
            std::ifstream file(entry.path());
            ++files;
            for (std::string line; std::getline(file, line);) {
                if (!line.starts_with("#include")) {
                    continue;
                }
                EXPECT_EQ(line.find("glm"), std::string::npos) << entry.path() << ": " << line;
                EXPECT_EQ(line.find("app/"), std::string::npos) << entry.path() << ": " << line;
                // In quotes: the simulation's own headers, by full path or beside the file.
                const std::size_t quote = line.find('"');
                if (quote != std::string::npos) {
                    const std::string name = line.substr(quote + 1, line.rfind('"') - quote - 1);
                    EXPECT_TRUE(name.starts_with("mechapunk/sim/") ||
                                std::filesystem::exists(entry.path().parent_path() / name) ||
                                std::filesystem::exists(root / "sim/src" / name))
                        << entry.path() << ": " << line;
                }
            }
        }
    }
    EXPECT_GT(files, 10U);
}
