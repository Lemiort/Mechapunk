// REQ-309: newcomers are chosen at midnight, with a home and perhaps a job kept
// for them, and come into the city off an intercity train.
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <set>
#include <string>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "mechapunk/sim/Body.hpp"
#include "mechapunk/sim/Construction.hpp"
#include "mechapunk/sim/Intercity.hpp"
#include "mechapunk/sim/Newcomers.hpp"
#include "mechapunk/sim/Save.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {

sim::World Load(sim::WorldState state) {
    auto world = sim::World::FromState(std::move(state));
    EXPECT_TRUE(world.has_value()) << world.error();
    return std::move(*world);
}

// The minute after a midnight at which `count` robots wore out, so that as many
// are expected.
sim::WorldState WithNewcomers(std::size_t count, sim::SimSettings settings = {}, std::uint64_t seed = 5) {
    sim::World start = sim::World::Generate({.seed = seed, .robots = 400, .settings = settings});
    start.RunFor((2 * sim::kMinutesPerDay) - 1);
    sim::WorldState state = start.State();
    for (std::size_t index = 0; index < count; ++index) {
        sim::Robot& doomed = state.robots.at(index * 5);
        doomed.wear = sim::kMaxWear - 1;
        sim::CapBody(doomed);
    }
    sim::World world = Load(std::move(state));
    world.RunFor(1);
    EXPECT_GE(world.State().expected.size(), count);
    return world.State();
}

// Trains that never come: whoever is expected goes on being expected.
sim::SimSettings NoTrains(sim::SimSettings settings) {
    settings.intercity.firstArrivalMinute = 2 * static_cast<std::int64_t>(sim::kMinutesPerDay);
    return settings;
}

// The rules a save keeps, for a world without trains.
std::string Broken(const sim::World& world) {
    sim::WorldState state = world.State();
    state.settings.intercity = {};
    sim::SeatNewcomers(state, sim::DayNumber(state.tick));
    const auto valid = sim::ValidateWorldState(state);
    return valid ? std::string{} : valid.error();
}

std::vector<const sim::Room*> FreeHomes(const sim::WorldState& state) {
    const auto taken = sim::HomesTaken(state);
    std::vector<const sim::Room*> free;
    for (const sim::Building& building : state.city.buildings) {
        for (const sim::Room& room : building.rooms) {
            if (room.kind == sim::RoomKind::Apartment && !taken.contains(room.id.value)) {
                free.push_back(&room);
            }
        }
    }
    return free;
}

}  // namespace

TEST(Newcomers, NobodyJoinsButOffATrain) {
    sim::World world = sim::World::Generate({.seed = 9, .robots = 400});
    const sim::EntityId station = world.State().city.centre->station;
    const auto arrivals = sim::IntercityArrivals(world.State().settings.intercity);
    std::set<std::uint64_t> known;
    for (const sim::Robot& robot : world.State().robots) {
        known.insert(robot.id.value);
    }
    std::size_t joined = 0;
    for (sim::Tick minute = 0; minute < 40 * sim::kMinutesPerDay; ++minute) {
        world.RunFor(1);
        for (auto robot = world.State().robots.rbegin(); robot != world.State().robots.rend() && !known.contains(robot->id.value);
             ++robot) {
            known.insert(robot->id.value);
            ++joined;
            EXPECT_TRUE(std::ranges::contains(arrivals, sim::MinuteOfDay(world.State().tick)));
            ASSERT_FALSE(robot->route.empty());
            EXPECT_EQ(robot->route.front().kind, sim::StepKind::Alight);
            EXPECT_EQ(robot->route.front().building, station);
            EXPECT_EQ(robot->location, robot->route.front().room);
            EXPECT_EQ(robot->destination, robot->apartment);
            EXPECT_TRUE(sim::Continuous(robot->route));
            const auto valid = sim::ValidateWorldState(world.State());
            ASSERT_TRUE(valid.has_value()) << valid.error();
        }
    }
    EXPECT_GT(joined, 3U);
}

TEST(Newcomers, TheirSavingsAreMadeWhenTheyArrive) {
    const sim::WorldState chosen = WithNewcomers(6);
    sim::World world = Load(chosen);
    std::unordered_map<std::uint64_t, std::int64_t> brings;
    for (const sim::Newcomer& newcomer : chosen.expected) {
        EXPECT_GT(newcomer.credits, 0);
        EXPECT_EQ(newcomer.robot.credits, 0);
        brings[newcomer.robot.id.value] = newcomer.credits;
    }
    std::size_t made = 0;
    while (!world.State().expected.empty()) {
        const std::size_t before = world.State().expected.size();
        const std::size_t emissions = world.State().economy.emissions.size();
        world.RunFor(1);
        const auto& log = world.State().economy.emissions;
        std::size_t now = 0;
        for (std::size_t index = std::min(emissions, log.size()); index < log.size(); ++index) {
            now += log[index].reason == sim::EmissionReason::NewcomerSavings ? 1 : 0;
        }
        EXPECT_EQ(now, before - world.State().expected.size());
        made += now;
    }
    EXPECT_EQ(made, brings.size());
}

TEST(Newcomers, EachHasAHomeOfItsOwn) {
    const sim::WorldState state = WithNewcomers(60);
    std::unordered_set<std::uint64_t> homes;
    for (const sim::Robot& robot : state.robots) {
        homes.insert(robot.apartment.value);
    }
    for (const sim::Newcomer& newcomer : state.expected) {
        EXPECT_TRUE(homes.insert(newcomer.robot.apartment.value).second) << newcomer.robot.name;
    }
    EXPECT_EQ(homes, sim::HomesTaken(state));
}

// The homes kept are those everyone would move to, buy or be sent to, for weeks.
TEST(Newcomers, NobodyMovesIntoAHomeKeptForThem) {
    sim::SimSettings settings;
    settings.economy.buyPercent = 100;
    settings.economy.sellVacantPercent = 100;
    sim::WorldState state = WithNewcomers(60, settings);
    std::vector<const sim::Room*> free = FreeHomes(state);
    std::ranges::sort(free, {}, [](const sim::Room* room) { return std::pair{room->apartmentClass, room->id.value}; });
    ASSERT_GT(free.size(), 60U);
    // Every other of them keeps a home of the market's in place of its dorm's.
    for (std::size_t index = 0; index < state.expected.size(); index += 2) {
        state.expected[index].robot.apartment = free[free.size() - 1 - (index / 2)]->id;
    }
    for (std::size_t index = 0; index < state.robots.size(); ++index) {
        sim::Robot& robot = state.robots[index];
        if (index % 3 == 0) {
            robot.rentOwed = 1000000;  // Sent to the cheapest home there is.
        }
    }
    sim::World world = Load(std::move(state));
    world.SetSettings(NoTrains(world.State().settings));
    std::set<std::pair<std::uint64_t, std::uint64_t>> kept;
    for (const sim::Newcomer& newcomer : world.State().expected) {
        kept.emplace(newcomer.robot.id.value, newcomer.robot.apartment.value);
    }
    for (int night = 0; night < 21; ++night) {
        world.RunFor(sim::kMinutesPerDay);
        ASSERT_EQ(Broken(world), "") << "night " << night;
    }
    for (const sim::Newcomer& newcomer : world.State().expected) {
        kept.erase({newcomer.robot.id.value, newcomer.robot.apartment.value});
    }
    EXPECT_TRUE(kept.empty());
}

TEST(Newcomers, AKeptHomeIsNotVacant) {
    sim::World world = Load(WithNewcomers(30));
    world.SetSettings(NoTrains(world.State().settings));
    world.RunFor(sim::kMinutesPerDay);
    EXPECT_EQ(world.State().history.back().vacantApartments, static_cast<std::int64_t>(FreeHomes(world.State()).size()));
}

// Rents, and what is built and rebuilt, read one count of the homes that are let.
TEST(Newcomers, AKeptHomeHoldsUpTheRents) {
    sim::WorldState state = WithNewcomers(60);
    std::array<std::vector<const sim::Room*>, 6> free;
    for (const sim::Room* home : FreeHomes(state)) {
        free.at(static_cast<std::size_t>(home->apartmentClass)).push_back(home);
    }
    // The dearest class with so few free homes that newcomers can take them all.
    std::size_t kind = free.size() - 1;
    while (kind >= 2 && (free[kind].empty() || free[kind].size() > state.expected.size())) {
        --kind;
    }
    ASSERT_GE(kind, 2U);
    state.settings.venues.tightVacancyPercent = 1;
    state.settings.venues.looseVacancyPercent = 1;
    state.economy.rentPercent.at(kind - 2) = 100;
    const auto rentAfter = [&](sim::WorldState city) {
        sim::World world = Load(std::move(city));
        world.SetSettings(NoTrains(world.State().settings));
        world.RunFor(sim::kMinutesPerDay);
        return world.State().economy.rentPercent.at(kind - 2);
    };
    const std::int64_t without = rentAfter(state);
    for (std::size_t index = 0; index < free[kind].size(); ++index) {
        state.expected[index].robot.apartment = free[kind][index]->id;
    }
    EXPECT_GT(rentAfter(state), without);
}

TEST(Newcomers, KeptJobsKeepAWorkspaceOpen) {
    // The first city with a workspace on its ground floor whose staff is at home;
    // a warehouse closes by a rule of its own (REQ-330).
    sim::WorldState state;
    sim::Room* shop = nullptr;
    for (std::uint64_t seed = 5; shop == nullptr && seed < 25; ++seed) {
        state = WithNewcomers(60, {}, seed);
        for (sim::Building& building : state.city.buildings) {
            for (sim::Room& room : building.rooms) {
                if (room.floor == 0 && room.kind == sim::RoomKind::Workspace && !sim::IsWarehouse(room) &&
                    sim::JobsAt(room) <= state.expected.size() && std::ranges::none_of(state.robots, [&](const sim::Robot& robot) {
                        return robot.workspace == room.id && robot.activity != sim::RobotActivity::Resting;
                    })) {
                    shop = &room;
                }
            }
        }
    }
    for (sim::Newcomer& newcomer : state.expected) {
        newcomer.robot.workspace = {};
    }
    ASSERT_NE(shop, nullptr);
    for (sim::Robot& robot : state.robots) {
        if (robot.workspace == shop->id) {
            robot.workspace = {};
            robot.jobLevel = 0;
            robot.commuteAt = sim::kNoCommute;
        }
    }
    // All of its jobs are kept, so nobody else is hired.
    for (std::size_t index = 0; index < sim::JobsAt(*shop); ++index) {
        state.expected[index].robot.workspace = shop->id;
    }
    shop->quietNights = 1;
    const sim::EntityId id = shop->id;
    sim::World world = Load(std::move(state));
    world.SetSettings(NoTrains(world.State().settings));
    world.RunFor(sim::kMinutesPerDay);
    EXPECT_EQ(world.Rooms().Find(id)->room->quietNights, 0U);
}

TEST(Newcomers, NobodySetsOffBeforeTheDoorsAreOpen) {
    sim::World world = Load(WithNewcomers(3));
    const sim::EntityId id = world.State().expected.front().robot.id;
    for (sim::Tick minute = 0; minute < sim::kMinutesPerDay && world.State().robots.back().id < id; ++minute) {
        world.RunFor(1);
    }
    const auto robot = std::ranges::find(world.State().robots, id, &sim::Robot::id);
    ASSERT_NE(robot, world.State().robots.end());
    const sim::RouteStep& alight = robot->route.front();
    ASSERT_EQ(alight.kind, sim::StepKind::Alight);
    const double open = alight.starts + sim::kIntercityDoorMinutes;
    const auto train = sim::IntercityTrainAt(*world.State().city.intercity, world.State().settings.intercity,
                                             std::fmod(open + 1e-6, static_cast<double>(sim::kMinutesPerDay)));
    ASSERT_TRUE(train.has_value());
    EXPECT_GT(train->doors, 0.999);
    // What is left is time enough to walk the way.
    EXPECT_GE(alight.ends - open, sim::AlightMeters(alight.car, alight.place) / sim::kWalkingMetersPerMinute * 0.99);
}

TEST(Newcomers, NobodyIsHiredIntoAJobKeptForThem) {
    sim::SimSettings settings;
    settings.careers.hirePercent = 100;
    sim::WorldState state = WithNewcomers(60, settings);
    // Half the city is out of work and looks for it at once.
    for (std::size_t index = 0; index < state.robots.size(); index += 2) {
        sim::Robot& robot = state.robots[index];
        if (robot.activity == sim::RobotActivity::Resting) {
            robot.workspace = {};
            robot.jobLevel = 0;
            robot.commuteAt = sim::kNoCommute;
        }
    }
    sim::World world = Load(std::move(state));
    world.SetSettings(NoTrains(world.State().settings));
    const auto working = std::ranges::count_if(world.State().expected, [](const sim::Newcomer& each) { return each.robot.workspace.IsValid(); });
    ASSERT_GT(working, 30);
    for (int night = 0; night < 7; ++night) {
        world.RunFor(sim::kMinutesPerDay);
        ASSERT_EQ(Broken(world), "") << "night " << night;
    }
}

TEST(Newcomers, AJobInAUnitThatClosesIsDropped) {
    sim::WorldState state = WithNewcomers(3);
    // A venue closes because its building is to be taken down.
    const sim::Building* going = nullptr;
    sim::EntityId unit;
    for (const sim::Building& building : state.city.buildings) {
        for (const sim::Room& room : building.rooms) {
            // One that is shut at midnight, when a unit closes: a bar has guests then.
            if (building.kind == sim::BuildingKind::Habitat && sim::IsVenue(room.kind) && sim::JobsAt(room) > 0 &&
                !sim::IsOpen(*sim::FindVenueRules(room.kind), 0) &&
                std::ranges::any_of(state.robots, [&](const sim::Robot& robot) {
                    return robot.workspace == room.id && robot.activity == sim::RobotActivity::Resting;
                })) {
                going = &building;
                unit = room.id;
            }
        }
    }
    ASSERT_NE(going, nullptr);
    for (sim::Robot& robot : state.robots) {
        if (robot.workspace == unit && robot.activity == sim::RobotActivity::Resting) {
            robot.workspace = {};
            robot.jobLevel = 0;
            robot.commuteAt = sim::kNoCommute;
        }
    }
    const sim::EntityId id = state.expected.front().robot.id;
    state.expected.front().robot.workspace = unit;
    state.projects.push_back({.building = going->id,
                              .owner = going->rooms.back().owner,
                              .daysLeft = 100,
                              .floorsDone = going->floors,
                              .kind = sim::ProjectKind::Demolish,
                              .noticeLeft = 50});
    std::ranges::sort(state.projects, {}, &sim::Project::building);
    sim::World world = Load(std::move(state));
    world.SetSettings(NoTrains(world.State().settings));
    // A venue with somebody in it closes another night.
    for (int night = 0; night < 10 && world.Rooms().Find(unit)->room->kind != sim::RoomKind::VacantStore; ++night) {
        world.RunFor(sim::kMinutesPerDay);
    }
    ASSERT_EQ(world.Rooms().Find(unit)->room->kind, sim::RoomKind::VacantStore);
    const auto newcomer = std::ranges::find(world.State().expected, id, [](const sim::Newcomer& each) { return each.robot.id; });
    ASSERT_NE(newcomer, world.State().expected.end());
    EXPECT_FALSE(newcomer->robot.workspace.IsValid());
    EXPECT_EQ(Broken(world), "");
}

TEST(Newcomers, AClerksPlaceThatIsGoneIsDropped) {
    sim::WorldState state = WithNewcomers(3);
    const sim::Building& hall = *state.city.FindBuilding(state.city.centre->cityHall);
    // An office no clerk is asked for in a city this small.
    sim::EntityId office;
    for (const sim::Room& room : hall.rooms) {
        const bool staffed = std::ranges::contains(state.robots, room.id, &sim::Robot::workspace);
        office = room.kind == sim::RoomKind::CivicOffice && !staffed && sim::JobsAt(room) > 0 ? room.id : office;
    }
    ASSERT_TRUE(office.IsValid());
    state.expected.front().robot.workspace = office;
    sim::World world = Load(std::move(state));
    world.SetSettings(NoTrains(world.State().settings));
    world.RunFor(sim::kMinutesPerDay);
    EXPECT_FALSE(world.State().expected.front().robot.workspace.IsValid());
}

TEST(Newcomers, ImmigrantsStopWhenTheBedsAreKept) {
    sim::SimSettings settings;
    sim::WorldState state = WithNewcomers(5, settings);
    // Beds for all but a few are gone, and there is work for everybody.
    std::size_t beds = 0;
    const auto taken = sim::HomesTaken(state);
    for (sim::Building& building : state.city.buildings) {
        for (sim::Room& room : building.rooms) {
            if (room.apartmentClass == sim::ApartmentClass::Dorm && !taken.contains(room.id.value) && ++beds > 4) {
                room.apartmentClass = sim::ApartmentClass::Studio;
            }
        }
    }
    ASSERT_GT(beds, 4U);
    for (sim::Robot& robot : state.robots) {
        if (robot.activity == sim::RobotActivity::Resting) {
            robot.workspace = {};
            robot.jobLevel = 0;
            robot.commuteAt = sim::kNoCommute;
        }
    }
    state.settings.population.immigration = 1;
    state.settings.careers.hirePercent = 1;
    sim::World world = Load(std::move(state));
    world.RunFor(sim::kMinutesPerDay - sim::MinuteOfDay(world.State().tick));
    std::size_t studios = 0;
    for (const sim::Newcomer& newcomer : world.State().expected) {
        studios += world.Rooms().Find(newcomer.robot.apartment)->room->apartmentClass != sim::ApartmentClass::Dorm ? 1 : 0;
    }
    EXPECT_FALSE(world.State().expected.empty());
    EXPECT_EQ(studios, 0U);
}

TEST(Newcomers, AHomeThatIsTakenDownIsChangedForAnother) {
    // The building of a kept home goes, and its tenants look for the cheapest
    // homes there are, many of them kept.
    sim::WorldState state = WithNewcomers(60);
    const sim::EntityId home = state.expected.front().robot.apartment;
    const sim::Building* going = nullptr;
    for (const sim::Building& building : state.city.buildings) {
        if (std::ranges::contains(building.rooms, home, &sim::Room::id)) {
            going = &building;
        }
    }
    ASSERT_NE(going, nullptr);
    const sim::EntityId id = going->id;
    state.projects.push_back({.building = id,
                              .owner = going->rooms.back().owner,
                              .daysLeft = 10,
                              .floorsDone = going->floors,
                              .kind = sim::ProjectKind::Demolish});
    std::ranges::sort(state.projects, {}, &sim::Project::building);
    sim::World world = Load(std::move(state));
    world.SetSettings(NoTrains(world.State().settings));
    world.RunFor(sim::kMinutesPerDay);
    const sim::Building* left = world.State().city.FindBuilding(id);
    for (const sim::Newcomer& newcomer : world.State().expected) {
        EXPECT_TRUE(left == nullptr || !std::ranges::contains(left->rooms, newcomer.robot.apartment, &sim::Room::id));
    }
    EXPECT_EQ(Broken(world), "");
}

TEST(Newcomers, ThoseWithoutASeatComeTheNextDay) {
    sim::WorldState state;
    state.settings.intercity.trainsPerDay = 2;
    std::uint32_t places = 0;
    for (const std::uint32_t seats : sim::kIntercitySeats) {
        places += seats;
    }
    for (std::uint64_t id = 1; id <= (3 * places) + 5; ++id) {
        state.expected.push_back({});
        state.expected.back().robot.id = sim::EntityId{id};
    }
    sim::SeatNewcomers(state, 7);
    std::set<std::tuple<sim::Tick, std::uint32_t, std::uint32_t, std::uint32_t>> seats;
    std::pair<sim::Tick, std::uint32_t> last{7, 0};
    for (std::size_t index = 0; index < state.expected.size(); ++index) {
        const sim::Newcomer& each = state.expected[index];
        EXPECT_EQ(each.day, index < 2 * places ? 7U : 8U);
        EXPECT_LT(each.train, 2U);
        EXPECT_LT(each.place, sim::kIntercitySeats.at(each.car));
        EXPECT_TRUE(seats.emplace(each.day, each.train, each.car, each.place).second);
        // Ids and trains rise together.
        EXPECT_LE(last, (std::pair{each.day, each.train}));
        last = {each.day, each.train};
    }
    // A few are spread over the day.
    state.expected.resize(2);
    sim::SeatNewcomers(state, 8);
    EXPECT_EQ(state.expected[0].train, 0U);
    EXPECT_EQ(state.expected[1].train, 1U);
}

TEST(Newcomers, ASaveWithThemAboardGoesOn) {
    sim::World world = Load(WithNewcomers(12));
    world.RunFor(418);  // The first train is on its way in.
    ASSERT_FALSE(world.State().expected.empty());
    const auto json = sim::SerializeWorld(world.State());
    ASSERT_TRUE(json.has_value()) << json.error();
    auto state = sim::DeserializeWorld(*json);
    ASSERT_TRUE(state.has_value()) << state.error();
    sim::World loaded = Load(std::move(*state));
    for (const sim::Tick minutes : {sim::Tick{4}, 2 * sim::kMinutesPerDay}) {
        world.RunFor(minutes);
        loaded.RunFor(minutes);
        EXPECT_EQ(*sim::SerializeWorld(world.State()), *sim::SerializeWorld(loaded.State()));
    }
}

TEST(Newcomers, ACityNobodyComesToStillHasItsTrains) {
    sim::SimSettings settings;
    settings.population.immigration = 0;
    sim::World world = sim::World::Generate({.seed = 3, .robots = 100, .settings = settings});
    world.RunFor(430);
    EXPECT_TRUE(world.State().expected.empty());
    const auto train = sim::IntercityTrainAt(*world.State().city.intercity, settings.intercity, 430.0);
    ASSERT_TRUE(train.has_value());
    EXPECT_EQ(train->phase, sim::IntercityTrain::Phase::Standing);
}

TEST(Newcomers, ABrokenListIsRefused) {
    const sim::WorldState good = WithNewcomers(3);
    ASSERT_TRUE(sim::ValidateNewcomers(good).has_value());
    const auto refused = [&](auto&& spoil) {
        sim::WorldState state = good;
        spoil(state);
        return !sim::ValidateNewcomers(state).has_value();
    };
    EXPECT_TRUE(refused([](sim::WorldState& state) { state.expected[0].robot.apartment = state.robots[0].apartment; }));
    EXPECT_TRUE(refused([](sim::WorldState& state) { state.expected[1].robot.apartment = state.expected[0].robot.apartment; }));
    EXPECT_TRUE(refused([](sim::WorldState& state) { state.expected[0].robot.workspace = state.robots[0].apartment; }));
    EXPECT_TRUE(refused([](sim::WorldState& state) { state.expected[0].robot.id = state.robots[0].id; }));
    EXPECT_TRUE(refused([](sim::WorldState& state) { std::swap(state.expected[0], state.expected[1]); }));
    EXPECT_TRUE(refused([](sim::WorldState& state) { state.expected[0].robot.credits = 5; }));
    EXPECT_TRUE(refused([](sim::WorldState& state) { state.expected[0].robot.daysOff = 127; }));
    EXPECT_TRUE(refused([](sim::WorldState& state) { state.expected[0].robot.needs.fun = -1; }));
    EXPECT_TRUE(refused([](sim::WorldState& state) { state.expected[0].robot.wear = sim::kMaxWear + 1; }));
    EXPECT_TRUE(refused([](sim::WorldState& state) { state.expected[0].robot.bank = state.robots[0].id; }));
    EXPECT_TRUE(refused([](sim::WorldState& state) { state.expected[0].robot.route.emplace_back(); }));
    EXPECT_TRUE(refused([](sim::WorldState& state) { state.expected[0].robot.memories.emplace_back(); }));
    EXPECT_TRUE(refused([](sim::WorldState& state) { state.expected[0].day = 1; }));
    EXPECT_TRUE(refused([](sim::WorldState& state) { state.expected[0].place = 30; }));
}
