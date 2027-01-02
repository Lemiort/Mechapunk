#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "mechapunk/sim/Body.hpp"
#include "mechapunk/sim/Construction.hpp"
#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/Save.hpp"
#include "mechapunk/sim/Social.hpp"
#include "mechapunk/sim/Venues.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

namespace {
sim::World Load(sim::WorldState state) {
    auto world = sim::World::FromState(std::move(state));
    EXPECT_TRUE(world.has_value()) << world.error();
    return std::move(*world);
}

bool Remembers(const sim::Robot& robot, sim::MemoryKind kind,
               sim::EntityId other = {}) {
    return std::ranges::any_of(robot.memories, [&](const sim::Memory& memory) {
        return memory.kind == kind && (!other.IsValid() || memory.robot == other);
    });
}

// The housing trust: the organization that owns a habitat's homes and pays
// what a habitat site costs a night.
sim::EntityId HousingTrust(const sim::WorldState& state) {
    for (const sim::Organization& organization : state.economy.organizations) {
        if (organization.sector == sim::Sector::Housing) {
            return organization.id;
        }
    }
    return {};
}

// Puts a building on a site: a project raises it for `nights` more nights,
// owned by `owner`. The cities these tests write have no project yet - the
// shortage that starts one is read off seven saved days - so the list stays
// sorted by building id, as validation asks.
void Raise(sim::WorldState& state, sim::EntityId building, sim::EntityId owner,
           std::uint32_t nights) {
    state.projects.push_back({
        .building = building,
        .owner = owner,
        .daysLeft = nights,
        .floorsDone = 1,
    });
}

// A habitat building with a home nobody lives in: one a test can put on a
// site and still expect free homes in it.
sim::EntityId HabitatWithFreeHome(const sim::WorldState& state) {
    std::set<std::uint64_t> homes;
    for (const sim::Robot& robot : state.robots) {
        homes.insert(robot.apartment.value);
    }
    for (const sim::Building& building : state.city.buildings) {
        if (building.kind != sim::BuildingKind::Habitat) {
            continue;
        }
        for (const sim::Room& room : building.rooms) {
            if (room.kind == sim::RoomKind::Apartment && !homes.contains(room.id.value)) {
                return building.id;
            }
        }
    }
    return {};
}

// True when `room` is one of the rooms of `building`; an invalid room id,
// such as a robot with no job, answers false.
bool InBuilding(const sim::WorldState& state, sim::EntityId building, sim::EntityId room) {
    for (const sim::Building& each : state.city.buildings) {
        if (each.id != building) {
            continue;
        }
        return std::ranges::any_of(
            each.rooms, [room](const sim::Room& held) { return held.id == room; });
    }
    return false;
}
}  // namespace

TEST(LifeCycle, WearGrowsWithAgeAndCapsCondition) {
    EXPECT_EQ(sim::WearAtAge(0), 0);
    EXPECT_LT(sim::WearAtAge(100), sim::WearAtAge(200));
    // Older robots wear faster.
    EXPECT_LT(sim::WearAtAge(100) - sim::WearAtAge(50),
              sim::WearAtAge(350) - sim::WearAtAge(300));
    EXPECT_EQ(sim::WearAtAge(5000), sim::kMaxWear);

    sim::World world = sim::World::Generate({.seed = 4, .robots = 120});
    world.RunFor(3 * sim::kMinutesPerDay);
    for (const sim::Robot& robot : world.State().robots) {
        EXPECT_LE(robot.needs.condition, sim::kMaxWear - robot.wear) << robot.name;
    }
}

// A robot staying in a treatment ward loses wear while it is there.
// REQ-369
TEST(LifeCycle, TreatmentWardsTakeWearAway) {
    sim::World world = sim::World::Generate({.seed = 9, .robots = 300});
    world.RunFor(sim::kMinutesPerDay + (8 * 60));  // Day 2, 08:00.
    std::optional<std::size_t> patient;
    for (int search = 0; search < 24 && !patient; ++search) {
        world.RunFor(30);
        const auto& robots = world.State().robots;
        for (std::size_t index = 0; index < robots.size(); ++index) {
            const auto room = world.Rooms().Find(robots[index].location);
            if (robots[index].activity == sim::RobotActivity::Visiting &&
                room && room->room->kind == sim::RoomKind::Ward) {
                patient = index;
                break;
            }
        }
    }
    ASSERT_TRUE(patient) << "nobody visited a treatment ward";
    sim::WorldState state = world.State();
    sim::Robot& robot = state.robots[*patient];
    robot.wear = 500;
    // The wear is hand-written, so the head and the torso get the cap the game
    // applies wherever wear grows (step L3a). Without it the torso this test
    // leaves alone is under the cap only by luck: it sits at or below 500
    // because this patient's wear had already reached 500 in the run that
    // chose it, and step L2b6 refuses a state above `kMaxWear - wear`.
    sim::CapBody(robot);
    // Both parts are damaged well below what the wear allows, so the clinic's
    // mend can be told apart from the cap rising: the head follows the wear
    // away, the legs do not (step L12 is what fits a leg).
    sim::Part(robot.body, sim::BodyPart::Head).condition = 100;
    sim::Part(robot.body, sim::BodyPart::Legs).condition = 300;
    robot.nextActionAt = state.tick + 120;  // Stays two more hours.
    const sim::EntityId id = robot.id;
    // The clinic also mends the head by itself (step L12), which would hide
    // the head following the wear, so that mend is off here.
    state.settings.body.mendPerPeriod = 0;
    sim::World clinic = Load(std::move(state));
    clinic.RunFor(60);
    const sim::Robot* patientRobot = clinic.FindRobot(id);
    ASSERT_TRUE(patientRobot != nullptr);
    const std::int32_t wearTaken = 500 - patientRobot->wear;
    EXPECT_GT(wearTaken, 0) << "the ward took no wear";
    EXPECT_LE(sim::Part(patientRobot->body, sim::BodyPart::Head).condition,
              sim::kMaxWear - patientRobot->wear)
        << "the mend went above the cap";
    EXPECT_EQ(sim::Part(patientRobot->body, sim::BodyPart::Head).condition, 100 + wearTaken)
        << "the head did not follow the wear the ward took away";
    EXPECT_EQ(sim::Part(patientRobot->body, sim::BodyPart::Legs).condition, 300)
        << "a ward mended a part it does not mend";
}

// A robot worn out completely is scrapped at night: it leaves the city,
// its friends remember losing it, and a newcomer moves into the city.
TEST(LifeCycle, WornOutRobotsAreScrappedAndReplaced) {
    sim::World start = sim::World::Generate({.seed = 7, .robots = 150});
    start.RunFor(sim::kMinutesPerDay + (23 * 60));  // Day 2, 23:00.
    sim::WorldState state = start.State();
    sim::Robot& doomed = state.robots[10];
    sim::Robot& mourner = state.robots[20];
    doomed.wear = sim::kMaxWear - 1;
    // A hand-written wear caps the head and the torso the way the game caps
    // them wherever wear grows (step L3a): they come to 1, the midnight one
    // minute later than this test runs lands them on 0 and step L3b scraps
    // the robot, and step L2b6 refuses a state that skips the cap.
    sim::CapBody(doomed);
    mourner.bonds = {{.robot = doomed.id,
                      .affinity = 50,
                      .level = sim::BondLevel::Friend}};
    const sim::EntityId doomedId = doomed.id;
    const std::string doomedName = doomed.name;
    const sim::EntityId mournerId = mourner.id;
    const std::uint64_t lastId = state.robots.back().id.value;
    const std::size_t population = state.robots.size();

    sim::World world = Load(std::move(state));
    std::uint64_t scrappedEvents = 0;
    std::string farewell;
    world.SetEventSink([&](const sim::SimEvent& event) {
        if (event.kind == sim::EventKind::Scrapped && event.robot == doomedId) {
            ++scrappedEvents;
        }
        if (event.kind == sim::EventKind::Remembered &&
            event.memory == sim::MemoryKind::LostFriend && event.robot == mournerId) {
            farewell = world.Describe(event);
        }
    });
    world.RunFor(90);  // Past midnight.

    EXPECT_EQ(scrappedEvents, 1U);
    EXPECT_EQ(world.FindRobot(doomedId), nullptr);
    EXPECT_EQ(world.NameOf(doomedId), doomedName);
    const sim::Robot& friendLeft = *world.FindRobot(mournerId);
    EXPECT_TRUE(Remembers(friendLeft, sim::MemoryKind::LostFriend, doomedId));
    EXPECT_TRUE(std::ranges::none_of(friendLeft.bonds, [&](const sim::Bond& bond) {
        return bond.robot == doomedId;
    }));
    EXPECT_NE(farewell.find(doomedName), std::string::npos) << farewell;

    // Same population once the first train is in, with a newcomer at the end.
    // REQ-309
    EXPECT_EQ(world.State().robots.size() + world.State().expected.size(), population);
    world.RunFor(8 * 60);
    ASSERT_EQ(world.State().robots.size(), population);
    const sim::Robot& newcomer = world.State().robots.back();
    EXPECT_GT(newcomer.id.value, lastId);
    EXPECT_TRUE(Remembers(newcomer, sim::MemoryKind::ArrivedInCity));
    EXPECT_LT(newcomer.wear, sim::kMaxWear / 2);
    EXPECT_TRUE(sim::ValidateWorldState(world.State()));
}

// Wear grows every night and a clinic takes it away again; the head and the
// torso follow it both ways, so in a running city no robot has a basic part
// whose condition disagrees with `kMaxWear - wear`. Step L3b scraps on those
// parts instead of on the wear number and needs this to land on the same night
// (task L, step L3a).
TEST(LifeCycle, TheBasicPartsFollowTheWearBothWays) {
    // Injuries (fights, dodgy parts) hurt a basic part below its cap and are
    // off here: this test is about wear alone.
    sim::SimSettings settings;
    settings.body.badPartDamage = 0;
    settings.crime.fightPartDamage = 0;
    settings.crime.robberyDamage = 0;
    // And so is torso surgery (step L12), which leaves the head below the cap.
    settings.body.surgeryPrice = 1000000;
    sim::World world = sim::World::Generate({.seed = 9, .robots = 300, .settings = settings});
    for (int nights = 0; nights < 4; ++nights) {
        world.RunFor(10 * sim::kMinutesPerDay);
        EXPECT_TRUE(sim::ValidateWorldState(world.State()));
        for (const sim::Robot& robot : world.State().robots) {
            const std::int32_t cap = std::max(0, sim::kMaxWear - robot.wear);
            for (const sim::BodyPart part : {sim::BodyPart::Head, sim::BodyPart::Torso}) {
                EXPECT_EQ(sim::Part(robot.body, part).condition, cap)
                    << robot.name << " at wear " << robot.wear;
            }
        }
    }
}

// The two basic parts decide life (decision 1 of task L, step L3b): a robot
// whose torso or whose head has no condition left is scrapped at the next
// midnight even at half wear, on the very minute a robot whose `wear` runs out
// is scrapped - the two rules pick the same robots, which is why the headless
// log stays byte-identical.
// REQ-058
TEST(LifeCycle, DestroyedHeadOrTorsoScrapsAtMidnight) {
    sim::World start = sim::World::Generate({.seed = 7, .robots = 150});
    start.RunFor(sim::kMinutesPerDay + (23 * 60));  // Day 2, 23:00.
    sim::WorldState state = start.State();
    // Three robots at rest (one walking carries steps that must arrive when
    // it acts again), from the 10th, 20th and 30th on. Re-picked in S0, when
    // two styles left and the town changed.
    const auto resting = [&](std::size_t from) -> sim::Robot& {
        for (std::size_t index = from;; ++index) {
            if (state.robots.at(index).route.empty()) {
                return state.robots.at(index);
            }
        }
    };
    sim::Robot& brokenTorso = resting(10);
    sim::Robot& brokenHead = resting(20);
    sim::Robot& wornOut = resting(30);
    for (sim::Robot* robot : {&brokenTorso, &brokenHead, &wornOut}) {
        // Stay where they are until after the midnight: a robot that reached a
        // clinic would have its head and its torso mended, and the test could
        // no longer tell which of the two rules killed it.
        robot->nextActionAt = state.tick + 240;
    }
    brokenTorso.wear = sim::kMaxWear / 2;
    brokenHead.wear = sim::kMaxWear / 2;
    wornOut.wear = sim::kMaxWear - 1;
    // The three wear numbers are hand-written, so their heads and their torsos
    // get the cap the game applies wherever wear grows (step L3a): the basic
    // part that survives of each broken robot sits at the cap (500), not whole,
    // and step L2b6 refuses a state whose basic parts sit above it.
    for (sim::Robot* robot : {&brokenTorso, &brokenHead, &wornOut}) {
        sim::CapBody(*robot);
    }
    sim::Part(brokenTorso.body, sim::BodyPart::Torso).condition = 0;
    sim::Part(brokenHead.body, sim::BodyPart::Head).condition = 0;
    // The other basic part of each of these two robots sits at the cap, whole
    // as far as the wear allows, so it is the destroyed part that kills them.
    EXPECT_GT(sim::Part(brokenTorso.body, sim::BodyPart::Head).condition, 0);
    EXPECT_GT(sim::Part(brokenHead.body, sim::BodyPart::Torso).condition, 0);

    const sim::EntityId torsoId = brokenTorso.id;
    const sim::EntityId headId = brokenHead.id;
    const sim::EntityId wearId = wornOut.id;

    sim::World world = Load(std::move(state));
    std::vector<sim::Tick> deathMinutes;
    world.SetEventSink([&](const sim::SimEvent& event) {
        if (event.kind == sim::EventKind::Scrapped &&
            (event.robot == torsoId || event.robot == headId || event.robot == wearId)) {
            deathMinutes.push_back(event.tick);
        }
    });
    world.RunFor(90);  // Past midnight.

    ASSERT_EQ(deathMinutes.size(), 3U) << "not all three robots died";
    EXPECT_EQ(std::ranges::min(deathMinutes), std::ranges::max(deathMinutes))
        << "the part rule and the wear rule picked different minutes";
    EXPECT_TRUE(world.FindRobot(torsoId) == nullptr) << "a robot with a destroyed torso lived on";
    EXPECT_TRUE(world.FindRobot(headId) == nullptr) << "a robot with a destroyed head lived on";
    EXPECT_TRUE(world.FindRobot(wearId) == nullptr) << "a worn out robot lived on";
    EXPECT_TRUE(sim::ValidateWorldState(world.State()));
}

// A hand or the legs at 0 takes work and walking away but never ends a life
// (decision 2 of task L): only the head and the torso scrap a robot, so a robot
// with both hands and its legs gone lives on (a repair may mend them since
// step L12).
// REQ-058
TEST(LifeCycle, BrokenHandsAndLegsDoNotScrap) {
    sim::World start = sim::World::Generate({.seed = 7, .robots = 150});
    start.RunFor(sim::kMinutesPerDay + (23 * 60));  // Day 2, 23:00.
    sim::WorldState state = start.State();
    sim::Robot& crippled = state.robots[10];
    for (const sim::BodyPart part :
        {sim::BodyPart::LeftHand, sim::BodyPart::RightHand, sim::BodyPart::Legs}) {
        sim::Part(crippled.body, part).condition = 0;
    }
    const sim::EntityId id = crippled.id;
    EXPECT_LT(crippled.wear, sim::kMaxWear / 2) << "the robot would die of wear";

    sim::World world = Load(std::move(state));
    world.RunFor(2 * sim::kMinutesPerDay);  // Past two midnights.
    const sim::Robot* living = world.FindRobot(id);
    ASSERT_TRUE(living != nullptr) << "a robot with broken hands and legs was scrapped";
    // The parts may have been mended at a repair since (step L12); a part
    // never falls below 0.
    for (const sim::BodyPart part :
        {sim::BodyPart::LeftHand, sim::BodyPart::RightHand, sim::BodyPart::Legs}) {
        EXPECT_GE(sim::Part(living->body, part).condition, 0);
    }
    EXPECT_TRUE(sim::ValidateWorldState(world.State()));
}

// Over months robots wear out and newcomers replace them; the city keeps
// its size, black markets now and then sell a dodgy part, and only scrapped
// robots someone remembers are kept.
TEST(LifeCycle, TheCityRenewsItself) {
    sim::World world = sim::World::Generate({.seed = 9, .robots = 300});
    std::uint64_t scrapped = 0;
    std::uint64_t arrived = 0;
    std::uint64_t badParts = 0;
    world.SetEventSink([&](const sim::SimEvent& event) {
        scrapped += event.kind == sim::EventKind::Scrapped ? 1 : 0;
        arrived += event.kind == sim::EventKind::Arrived ? 1 : 0;
        badParts += event.kind == sim::EventKind::Remembered &&
                            event.memory == sim::MemoryKind::GotBadPart
                        ? 1
                        : 0;
    });
    for (int month = 0; month < 3; ++month) {
        world.RunFor(30 * sim::kMinutesPerDay);
        EXPECT_EQ(world.State().robots.size() + world.State().expected.size(), 300U);
        EXPECT_TRUE(sim::ValidateWorldState(world.State()));
    }
    // About ten in this city, half of what it was before hospitals did the
    // repairs; the exact count moves with the random stream.
    EXPECT_GT(scrapped, 4U);
    EXPECT_EQ(arrived + world.State().expected.size(), scrapped);
    EXPECT_GT(badParts, 0U);

    std::set<std::uint64_t> remembered;
    for (const sim::Robot& robot : world.State().robots) {
        for (const sim::Memory& memory : robot.memories) {
            remembered.insert(memory.robot.value);
        }
    }
    for (const sim::DepartedRobot& departed : world.State().departed) {
        EXPECT_TRUE(remembered.contains(departed.id.value)) << departed.name;
    }
    // The departed survive a save (the version 82 fixture's town scrapped
    // nobody in its twenty days, so the round trip with names in it is here).
    ASSERT_FALSE(world.State().departed.empty());
    const auto json = sim::SerializeWorld(world.State());
    ASSERT_TRUE(json.has_value()) << json.error();
    const auto loaded = sim::DeserializeWorld(*json);
    ASSERT_TRUE(loaded.has_value()) << loaded.error();
    ASSERT_EQ(loaded->departed.size(), world.State().departed.size());
    for (std::size_t index = 0; index < loaded->departed.size(); ++index) {
        EXPECT_EQ(loaded->departed[index].id, world.State().departed[index].id);
        EXPECT_EQ(loaded->departed[index].name, world.State().departed[index].name);
        EXPECT_EQ(loaded->departed[index].scrappedAt, world.State().departed[index].scrappedAt);
    }
}

// A home in a building a project is still raising is not a free home: the
// newcomer that replaces a scrapped robot moves into a finished one even
// when the site's empty homes are the city's only free dorms, which is what
// a newcomer reaches for first.
TEST(LifeCycle, NewcomersSkipSiteHomes) {
    sim::World start = sim::World::Generate({.seed = 7, .robots = 200});
    start.RunFor(sim::kMinutesPerDay + (23 * 60));  // Day 2, 23:00.
    sim::WorldState state = start.State();
    const sim::EntityId site = HabitatWithFreeHome(state);
    const sim::EntityId trust = HousingTrust(state);
    ASSERT_TRUE(site.IsValid());
    ASSERT_TRUE(trust.IsValid());
    Raise(state, site, trust, 30);  // Still going up all week.
    // The site's empty homes are the city's only free dorms, and every other
    // free home is off that list: without the skip the newcomer therefore
    // moves onto the site for sure, and with it it takes a finished home.
    std::set<std::uint64_t> homes;
    for (const sim::Robot& robot : state.robots) {
        homes.insert(robot.apartment.value);
    }
    std::uint32_t freeFinished = 0;
    for (sim::Building& building : state.city.buildings) {
        for (sim::Room& room : building.rooms) {
            if (room.kind != sim::RoomKind::Apartment || homes.contains(room.id.value)) {
                continue;
            }
            if (building.id == site) {
                room.apartmentClass = sim::ApartmentClass::Dorm;
                continue;
            }
            if (room.apartmentClass == sim::ApartmentClass::Dorm) {
                room.apartmentClass = sim::ApartmentClass::Studio;
            }
            ++freeFinished;
        }
    }
    ASSERT_GT(freeFinished, 0U) << "the city has a finished free home";
    // One robot wears out at the next midnight: its place goes and a
    // newcomer moves into the city.
    sim::Robot& doomed = state.robots[10];
    doomed.wear = sim::kMaxWear - 1;
    // A hand-written wear caps the head and the torso the way the game caps
    // them wherever wear grows (step L3a): step L2b6 refuses a state whose
    // basic parts sit above `kMaxWear - wear`, and this robot dies at this
    // midnight whichever way the cap leaves it.
    sim::CapBody(doomed);
    const std::uint64_t lastId = state.robots.back().id.value;

    sim::World world = Load(std::move(state));
    world.RunFor(10 * 60);  // Past midnight, the first train and the way home.
    const sim::WorldState& after = world.State();
    std::uint32_t arrivals = 0;
    for (const sim::Robot& robot : after.robots) {
        if (robot.id.value <= lastId) {
            continue;
        }
        ++arrivals;
        EXPECT_TRUE(robot.apartment.IsValid()) << "the newcomer got no home";
        EXPECT_FALSE(InBuilding(after, site, robot.apartment)) << "a newcomer moved onto a site";
        EXPECT_TRUE(Remembers(robot, sim::MemoryKind::ArrivedInCity));
    }
    EXPECT_GT(arrivals, 0U) << "the scrapped robot was not replaced";
    EXPECT_FALSE(after.projects.empty()) << "the site is still going up";
    EXPECT_TRUE(sim::ValidateWorldState(after));
}
