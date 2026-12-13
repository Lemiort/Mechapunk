// Claims about the homes of generated cities (moved here 2026-12-13 from
// Housing.CitiesHaveEveryClassOfHome, which ran the one seed of 40 that
// passed best).

#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <map>
#include <set>
#include <string>

#include "Functional.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/World.hpp"
#include "mechapunk/sim/architect/PlanRooms.hpp"

namespace sim = mechapunk::sim;

namespace {

constexpr std::uint64_t kSeeds = 20;
constexpr std::uint32_t kRobots = 3000;

struct Homes {
    std::map<sim::ApartmentClass, std::uint64_t> beds, rent, count;
};

// The homes of a generated city of kRobots, by class; \`problems\` notes any
// room that breaks the plan its building was cut from.
Homes HomesOf(const sim::World& world, functional::Problems& problems) {
    // The demand a generated habitat's plan reads (task S5b): the share of
    // homes cut of each market class, studio to three bedrooms.
    const std::array<std::uint16_t, 4> demand{40, 30, 20, 10};
    Homes homes;
    for (const sim::Building& building : world.State().city.buildings) {
        std::map<std::uint32_t, std::size_t> perFloor;
        for (const sim::Room& room : building.rooms) {
            if (room.kind != sim::RoomKind::Apartment) {
                problems.Check(room.apartmentClass == sim::ApartmentClass::None,
                               room.name + " has a class but is no home");
                continue;
            }
            problems.Check(room.apartmentClass != sim::ApartmentClass::None, room.name + " has no class");
            problems.Check(room.capacity == sim::Sleeps(room.apartmentClass), room.name + " sleeps the wrong number");
            ++perFloor[room.floor];
            homes.beds[room.apartmentClass] += room.capacity;
            homes.rent[room.apartmentClass] += room.rent;
            ++homes.count[room.apartmentClass];
        }
        if (perFloor.empty()) {
            continue;
        }
        // The interior the building's rooms were read off (task S5b): the
        // params \`MakeHabitat\` plans with, a dormitory's read as the lab's dorm.
        mechapunk::KitParams plan = mechapunk::HabitatPlanParams(building, demand);
        if (building.name.starts_with("Dormitory")) {
            plan.style = mechapunk::LabStyle::Dorm;
            plan = mechapunk::Clamped(plan);
        }
        const mechapunk::LabInterior interior = mechapunk::PlanInterior(plan);
        for (const auto& [floor, count] : perFloor) {
            const std::size_t held =
                floor < interior.floors.size()
                    ? mechapunk::HomesOfFloor(building, interior.floors[floor], floor).size()
                    : 0;
            problems.Check(count == held, building.name + " floor " + std::to_string(floor) + " has " +
                                              std::to_string(count) + " homes, its plan " + std::to_string(held));
        }
    }
    return homes;
}

constexpr std::array kClasses{sim::ApartmentClass::Dorm, sim::ApartmentClass::Studio,
                              sim::ApartmentClass::OneBedroom, sim::ApartmentClass::TwoBedroom,
                              sim::ApartmentClass::Penthouse};

}  // namespace

// Every home is the class its plan cut, and sleeps what its class sleeps: a
// rule of generation, so it holds on every city.
TEST(CityHousing, EveryHomeIsWhatItsPlanCut) {
    functional::ExpectHoldsOn("every home is what its plan cut", kSeeds, kSeeds, [](std::uint64_t seed) {
        const sim::World world = sim::World::Generate({.seed = seed, .robots = kRobots});
        functional::Problems problems;
        (void)HomesOf(world, problems);
        return problems;
    });
}

// A new city has a dorm bed for every robot and market homes for most of
// them (task K).
TEST(CityHousing, ADormBedForEveryRobotAndHomesForMost) {
    functional::ExpectHoldsOn("a dorm bed for every robot, market beds for 60%", kSeeds, kSeeds, [](std::uint64_t seed) {
        const sim::World world = sim::World::Generate({.seed = seed, .robots = kRobots});
        functional::Problems ignored, problems;
        Homes homes = HomesOf(world, ignored);
        const std::uint64_t market = homes.beds[sim::ApartmentClass::Studio] +
                                     homes.beds[sim::ApartmentClass::OneBedroom] +
                                     homes.beds[sim::ApartmentClass::TwoBedroom] +
                                     homes.beds[sim::ApartmentClass::Penthouse];
        problems.Check(homes.beds[sim::ApartmentClass::Dorm] >= kRobots,
                       std::to_string(homes.beds[sim::ApartmentClass::Dorm]) + " dorm beds");
        problems.Check(market * 100 >= kRobots * 60, std::to_string(market) + " market beds");
        return problems;
    });
}

// A big city has every class of home, penthouses among them, and each class
// is bigger and dearer than the one before.
TEST(CityHousing, EveryClassOfHomeEachDearerThanTheLast) {
    functional::ExpectHoldsOn("every class of home, each dearer than the last", kSeeds, kSeeds, [](std::uint64_t seed) {
        const sim::World world = sim::World::Generate({.seed = seed, .robots = kRobots});
        functional::Problems ignored, problems;
        Homes homes = HomesOf(world, ignored);
        std::uint64_t lastRent = 0;
        std::uint32_t lastArea = 0;
        for (const sim::ApartmentClass kind : kClasses) {
            const std::string name{sim::ApartmentClassName(kind)};
            if (homes.count[kind] == 0) {
                problems.Check(false, "no " + name);
                continue;
            }
            const std::uint64_t average = homes.rent[kind] / homes.count[kind];
            problems.Check(average > lastRent, name + " rent " + std::to_string(average));
            problems.Check(sim::AreaOf(kind) > lastArea, name + " area");
            lastRent = average;
            lastArea = sim::AreaOf(kind);
        }
        return problems;
    });
}
