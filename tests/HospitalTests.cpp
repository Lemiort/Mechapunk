// Hospitals and clinics in the city (specs/023-care-and-malls): how many wards
// a city gets and that it never loses the last ones.
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "../sim/src/CityFitOut.hpp"
#include "mechapunk/sim/Body.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/Venues.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {

std::uint32_t Beds(const sim::City& city, std::optional<sim::RoomKind> kind = {}) {
    std::uint32_t beds = 0;
    for (const sim::Building& building : city.buildings) {
        for (const sim::Room& room : building.rooms) {
            beds += sim::IsWard(room.kind) && (!kind || room.kind == *kind) ? room.capacity : 0;
        }
    }
    return beds;
}

}  // namespace

// REQ-369
TEST(Hospitals, FiveRoomsInSevenArePatientsWards) {
    for (std::size_t rooms = 2; rooms < 40; ++rooms) {
        const std::vector<sim::RoomKind> kinds = sim::city_build::HospitalRooms(rooms);
        ASSERT_EQ(kinds.size(), rooms);
        const auto treatment = std::ranges::count(kinds, sim::RoomKind::Ward);
        const auto outpatients = std::ranges::count(kinds, sim::RoomKind::RepairWard);
        EXPECT_EQ(treatment + outpatients, std::max<std::ptrdiff_t>(2, (static_cast<std::ptrdiff_t>(rooms) * 5 + 6) / 7));
        EXPECT_GE(outpatients, 1);
        EXPECT_GE(treatment, outpatients);
        EXPECT_LE(treatment, (2 * outpatients) + 1);
    }
}

// Enough beds for its robots and not many more, one hospital at least, and no
// ward or repair shop anywhere else.
// REQ-369 REQ-370
TEST(Hospitals, ACityGetsTheBedsItsRobotsNeed) {
    for (const std::uint32_t robots : {300U, 2000U, 5000U}) {
        const sim::World world = sim::World::Generate({.seed = 4, .robots = robots});
        const sim::City& city = world.State().city;
        const std::uint32_t beds = Beds(city);
        EXPECT_GE(beds, robots / 7);
        EXPECT_LE(beds, (robots / 7) + 400);
        EXPECT_GT(Beds(city, sim::RoomKind::Ward), 0U);
        EXPECT_GT(Beds(city, sim::RoomKind::RepairWard), 0U);
        EXPECT_GE(world.Rooms().RoomsOfKind(sim::RoomKind::Clinic).size(), std::max(1U, robots / 2500));
        for (const sim::Building& building : city.buildings) {
            for (const sim::Room& room : building.rooms) {
                EXPECT_TRUE(!sim::IsWard(room.kind) || building.style == sim::BuildingStyle::Hospital) << building.name;
            }
        }
    }
}

// One stay in a treatment ward mends the whole body; the small repair only hands
// and legs.
// REQ-065 REQ-369
TEST(Hospitals, ATreatmentMendsTheWholeBody) {
    const auto after = [](sim::RoomKind ward) {
        sim::Robot robot;
        for (const sim::BodyPart part : {sim::BodyPart::Head, sim::BodyPart::Torso, sim::BodyPart::LeftHand, sim::BodyPart::RightHand, sim::BodyPart::Legs}) {
            sim::Part(robot.body, part).condition = part == sim::BodyPart::Legs ? 400 : 500;
        }
        sim::MendParts(robot, ward, 20);
        return robot.body;
    };
    sim::Body treated = after(sim::RoomKind::Ward);
    sim::Body small = after(sim::RoomKind::RepairWard);
    EXPECT_EQ(sim::Part(treated, sim::BodyPart::Head).condition, 520);
    EXPECT_EQ(sim::Part(treated, sim::BodyPart::Torso).condition, 520);
    EXPECT_EQ(sim::Part(treated, sim::BodyPart::Legs).condition, 420);
    EXPECT_EQ(sim::Part(small, sim::BodyPart::Head).condition, 500);
    EXPECT_EQ(sim::Part(small, sim::BodyPart::Legs).condition, 420);
}

// However small the city is.
// REQ-370
TEST(Hospitals, EveryCityHasAClinic) {
    for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        for (const std::uint32_t robots : {30U, 50U, 100U, 200U}) {
            const sim::World world = sim::World::Generate({.seed = seed, .robots = robots});
            EXPECT_FALSE(world.Rooms().RoomsOfKind(sim::RoomKind::Clinic).empty()) << robots << " robots, seed " << seed;
            EXPECT_FALSE(world.Rooms().RoomsOfKind(sim::RoomKind::Ward).empty());
        }
    }
}

// Quiet for weeks, every other venue on a street closes; the last ward of each
// kind and the last clinic stay.
// REQ-369 REQ-370
TEST(Hospitals, TheLastWardsAndTheLastClinicNeverClose) {
    sim::WorldState state = sim::World::Generate({.seed = 4, .robots = 300}).State();
    // Nobody can get better or pay for it.
    const std::uint32_t before = Beds(state.city);
    state.settings.venues.closeAfterNights = 1;
    state.settings.venues.quietPricePercent = 800;
    state.settings.venues.openUnitPercent = 0;
    // No night shift either, which would keep a ward open.
    state.settings.careers.hirePercent = 0;
    const sim::RoomIndex rooms(state.city);
    for (sim::Robot& robot : state.robots) {
        if (robot.workspace.IsValid() && sim::IsWard(rooms.Find(robot.workspace)->room->kind)) {
            robot.workspace = {};
            robot.commuteAt = sim::kNoCommute;
        }
    }
    auto world = sim::World::FromState(std::move(state));
    ASSERT_TRUE(world.has_value()) << world.error();
    for (int day = 0; day < 20; ++day) {
        world->RunFor(sim::kMinutesPerDay);
        for (const sim::RoomKind kind : {sim::RoomKind::Ward, sim::RoomKind::RepairWard, sim::RoomKind::Clinic}) {
            EXPECT_FALSE(world->Rooms().RoomsOfKind(kind).empty());
        }
    }
    // The others closed, upstairs as well.
    EXPECT_LT(Beds(world->State().city), before);
    EXPECT_TRUE(sim::ValidateWorldState(world->State()));
}

// A hospital whose wards all stand empty opens them again, as wards, with the
// beds they had.
// REQ-369
TEST(Hospitals, EmptyWardsOpenAgain) {
    sim::WorldState state = sim::World::Generate({.seed = 4, .robots = 1000}).State();
    state.settings.venues.openUnitPercent = 100;
    for (sim::Building& building : state.city.buildings) {
        for (sim::Room& room : building.rooms) {
            if (sim::IsWard(room.kind)) {
                room.kind = sim::RoomKind::VacantStore;
            }
        }
    }
    for (sim::Robot& robot : state.robots) {
        const sim::RoomIndex rooms(state.city);
        if (robot.workspace.IsValid() && rooms.Find(robot.workspace)->room->kind == sim::RoomKind::VacantStore) {
            robot.workspace = {};
            robot.commuteAt = sim::kNoCommute;
        }
    }
    // A few robots with the money to open one, out of the richest purse.
    sim::Organization& rich = *std::ranges::max_element(state.economy.organizations, {}, &sim::Organization::credits);
    for (std::size_t robot = 0; robot < 10; ++robot) {
        state.robots.at(robot).credits += 8000;
        rich.credits -= 8000;
    }
    auto world = sim::World::FromState(std::move(state));
    ASSERT_TRUE(world.has_value()) << world.error();
    world->RunFor(5 * sim::kMinutesPerDay);
    EXPECT_GT(Beds(world->State().city, sim::RoomKind::Ward), 0U);
    EXPECT_GT(Beds(world->State().city, sim::RoomKind::RepairWard), 0U);
    EXPECT_TRUE(sim::ValidateWorldState(world->State()));
}
