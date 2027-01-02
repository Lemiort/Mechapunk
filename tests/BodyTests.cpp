#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <functional>
#include <set>
#include <string>
#include <utility>

#include "mechapunk/sim/Body.hpp"
#include "mechapunk/sim/Save.hpp"
#include "mechapunk/sim/Wardrobe.hpp"
#include "mechapunk/sim/World.hpp"

namespace sim = mechapunk::sim;

// A part's condition in this robot's body, by which part it is.
int Condition(const sim::Robot& robot, sim::BodyPart part) {
    return sim::Part(robot.body, part).condition;
}

// The steps of the walk a test says a robot is in the middle of. A load now
// refuses a walking robot that has no steps of its trip (task O, step O3b),
// while these tests read only what the walk wears of the robot's legs, which
// the simulation takes from `departedAt` and the minute the walk ends: one
// street step, from the city's first node to that same node, spans the walk.
void WalksForAWhile(sim::Robot& robot, const sim::City& city) {
    robot.route = {sim::RouteStep{.kind = sim::StepKind::Street,
                                  .starts = static_cast<double>(robot.departedAt),
                                  .ends = static_cast<double>(robot.nextActionAt),
                                  .fromNode = city.nodes.front().id,
                                  .toNode = city.nodes.front().id}};
}

// REQ-057
TEST(Body, CapBodyCapsHeadTorsoAndTheRobotsCondition) {
    sim::Robot robot;
    robot.wear = 400;
    for (sim::PartState& part : robot.body.parts) {
        part.condition = 1000;
    }
    // The head is worse than the cap allows, the torso already better: the
    // cap holds neither of them up.
    sim::Part(robot.body, sim::BodyPart::Head).condition = 800;
    sim::Part(robot.body, sim::BodyPart::Torso).condition = 500;
    sim::Part(robot.body, sim::BodyPart::Legs).lost = true;
    robot.body.dominantHand = sim::BodyPart::LeftHand;
    robot.needs.condition = 900;

    sim::CapBody(robot);

    EXPECT_EQ(robot.needs.condition, 600);
    robot.needs.condition = 100;  // Worse than the cap: it stays.
    sim::CapBody(robot);
    EXPECT_EQ(robot.needs.condition, 100);

    EXPECT_EQ(Condition(robot, sim::BodyPart::Head), 600);
    EXPECT_EQ(Condition(robot, sim::BodyPart::Torso), 500);
    // Hands and legs can be lost and replaced, so wear does not cap them.
    EXPECT_EQ(Condition(robot, sim::BodyPart::LeftHand), 1000);
    EXPECT_EQ(Condition(robot, sim::BodyPart::RightHand), 1000);
    EXPECT_EQ(Condition(robot, sim::BodyPart::Legs), 1000);
    // The cap touches nothing else about the body.
    EXPECT_TRUE(sim::Part(robot.body, sim::BodyPart::Legs).lost);
    EXPECT_EQ(robot.body.dominantHand, sim::BodyPart::LeftHand);
}

TEST(Body, WornOutRobotHasDestroyedHeadAndTorso) {
    sim::Robot robot;
    robot.wear = sim::kMaxWear;
    sim::CapBody(robot);
    EXPECT_EQ(Condition(robot, sim::BodyPart::Head), 0);
    EXPECT_EQ(Condition(robot, sim::BodyPart::Torso), 0);
    EXPECT_EQ(Condition(robot, sim::BodyPart::Legs), 1000);
}

// A clinic that takes lasting damage away gives the head and the torso back
// exactly as much condition as wear it took, never above the cap; a part
// damaged beyond what the wear explains is mended only by that much, and a
// hand or a leg is not mended by wear at all (step L12 fits those).
// REQ-057
TEST(Body, MendBodyFollowsTheWearItTook) {
    sim::Robot robot;
    for (sim::PartState& part : robot.body.parts) {
        part.condition = 1000;
    }
    robot.wear = 600;
    sim::CapBody(robot);
    EXPECT_EQ(Condition(robot, sim::BodyPart::Head), 400);
    EXPECT_EQ(Condition(robot, sim::BodyPart::Torso), 400);
    // The clinic took 150 of the wear away: the parts follow the cap exactly.
    robot.wear = 450;
    sim::MendBody(robot, 150);
    EXPECT_EQ(Condition(robot, sim::BodyPart::Head), 550);
    EXPECT_EQ(Condition(robot, sim::BodyPart::Torso), 550);
    // A head cut down to 50 by something the clinic has not reached is mended
    // by the 20 it works, and stays below the cap.
    sim::Part(robot.body, sim::BodyPart::Head).condition = 50;
    robot.wear = 430;
    sim::MendBody(robot, 20);
    EXPECT_EQ(Condition(robot, sim::BodyPart::Head), 70);
    EXPECT_EQ(Condition(robot, sim::BodyPart::Torso), 570);
    EXPECT_EQ(Condition(robot, sim::BodyPart::Legs), 1000);
    EXPECT_EQ(Condition(robot, sim::BodyPart::LeftHand), 1000);
}

TEST(Body, MendBodyNeverGoesAboveTheCap) {
    sim::Robot robot;
    robot.wear = 300;
    // More wear than the robot has: the mend stops at the cap.
    sim::MendBody(robot, 900);
    EXPECT_EQ(Condition(robot, sim::BodyPart::Head), sim::kMaxWear - 300);
    EXPECT_EQ(Condition(robot, sim::BodyPart::Torso), sim::kMaxWear - 300);
    // Nothing the robot has left to take away mends nothing at all.
    sim::Part(robot.body, sim::BodyPart::Head).condition = 50;
    sim::MendBody(robot, 0);
    EXPECT_EQ(Condition(robot, sim::BodyPart::Head), 50);
}

// REQ-056
TEST(Body, TheFivePartsAreEachTheirOwn) {
    sim::Body body;
    for (const sim::BodyPart part :
         {sim::BodyPart::Head, sim::BodyPart::Torso, sim::BodyPart::LeftHand,
          sim::BodyPart::RightHand, sim::BodyPart::Legs}) {
        sim::Part(body, part).condition =
            1 + static_cast<int>(static_cast<std::uint8_t>(part));
    }
    EXPECT_EQ(sim::Part(body, sim::BodyPart::Head).condition, 1);
    EXPECT_EQ(sim::Part(body, sim::BodyPart::Torso).condition, 2);
    EXPECT_EQ(sim::Part(body, sim::BodyPart::LeftHand).condition, 3);
    EXPECT_EQ(sim::Part(body, sim::BodyPart::RightHand).condition, 4);
    EXPECT_EQ(sim::Part(body, sim::BodyPart::Legs).condition, 5);
}

TEST(Body, NewCityRobotsHaveCappedBodies) {
    const sim::World world = sim::World::Generate({.seed = 3, .robots = 60});
    std::uint32_t leftHanded = 0;
    for (const sim::Robot& robot : world.State().robots) {
        // New, but no better than its age's wear allows.
        EXPECT_EQ(Condition(robot, sim::BodyPart::Head),
                  sim::kMaxWear - robot.wear)
            << robot.name;
        EXPECT_EQ(Condition(robot, sim::BodyPart::Torso),
                  sim::kMaxWear - robot.wear)
            << robot.name;
        for (const sim::BodyPart part :
             {sim::BodyPart::LeftHand, sim::BodyPart::RightHand,
              sim::BodyPart::Legs}) {
            EXPECT_EQ(Condition(robot, part), 1000) << robot.name;
            EXPECT_FALSE(sim::Part(robot.body, part).lost) << robot.name;
        }
        // The hand it works with follows its id, so no random draw moved.
        const bool left = robot.id.value % 10 == 0;
        EXPECT_EQ(robot.body.dominantHand,
                  left ? sim::BodyPart::LeftHand : sim::BodyPart::RightHand)
            << robot.name;
        leftHanded += left ? 1U : 0U;
    }
    EXPECT_GT(leftHanded, 0U);
}

TEST(Body, BodySurvivesASaveRoundTrip) {
    sim::WorldState state =
        sim::World::Generate({.seed = 5, .robots = 20}).State();
    ASSERT_GT(state.robots.size(), 1U);
    // Wear a robot down in a way a new city never starts with, so the round
    // trip proves the numbers and the flags travel, not just the defaults.
    sim::Robot& worn = state.robots.front();
    // A new city already pins the head and the torso to `kMaxWear - wear`
    // (step L3a), and step L2b6 refuses a save whose basic parts sit above that
    // cap, so every number below stays under it. This robot is 136 days old,
    // so its wear is `WearAtAge(136)` = 302 and the cap 698: the cap is read
    // from the robot, not trusted from that number, and the test says so if a
    // future change to generation makes the robot too worn for these values.
    const std::int32_t cap = sim::kMaxWear - worn.wear;
    ASSERT_GT(cap, 400)
        << "the front robot's wear leaves no room under the cap";
    worn.body.parts[0].condition = 300;  // the head, worn and under the cap
    worn.body.parts[1].condition = 0;    // the torso, destroyed, not scrapped
    worn.body.parts[2].lost = true;      // a hand this robot has lost
    worn.body.parts[2].condition = 0;    // a lost part has no condition
    worn.body.parts[4].condition = 300;  // legs worn; hands and legs uncapped
    worn.body.dominantHand = sim::BodyPart::LeftHand;

    auto encoded = sim::SerializeWorld(state);
    ASSERT_TRUE(encoded.has_value()) << encoded.error();
    const std::string json = *encoded;
    auto loaded = sim::DeserializeWorld(json);
    ASSERT_TRUE(loaded.has_value()) << loaded.error();
    ASSERT_EQ(loaded->robots.size(), state.robots.size());
    for (std::size_t index = 0; index < state.robots.size(); ++index) {
        EXPECT_EQ(loaded->robots[index].body, state.robots[index].body)
            << index;
    }
    EXPECT_TRUE(loaded->robots.front().body.parts[2].lost);
    // The part names are spelled out in the save, not numbered.
    EXPECT_NE(json.find("\"leftHand\""), std::string::npos);

    // The new keys do not keep a world from loading or validating.
    auto world = sim::World::FromState(std::move(*loaded));
    ASSERT_TRUE(world.has_value()) << world.error();
    EXPECT_TRUE(sim::ValidateWorldState(world->State()));
}

// Walking wears the legs: one condition point for every hundred minutes on
// the way (step L4). Nothing reads leg condition yet, so the walk is the only
// thing the test needs to see.
// REQ-059
TEST(Body, WalkingWearsTheLegs) {
    // A new city starts at tick 0, too early for a walk of 1000 minutes.
    sim::World city = sim::World::Generate({.seed = 5, .robots = 20});
    city.RunFor(1500);
    sim::WorldState state = city.State();
    ASSERT_GE(state.tick, 1000U);
    ASSERT_EQ(state.settings.body.legWearPerHundredMinutes, 1);
    sim::Robot& walker = state.robots.front();
    const sim::EntityId id = walker.id;
    walker.activity = sim::RobotActivity::Walking;
    walker.destination = walker.apartment;
    walker.nextActionAt = state.tick + 1;
    walker.departedAt = walker.nextActionAt - 1000;  // A walk of 1000 minutes.
    WalksForAWhile(walker, state.city);
    sim::Part(walker.body, sim::BodyPart::Legs).condition = 5;  // To see the floor.
    sim::Robot& second = state.robots[1];
    const sim::EntityId secondId = second.id;
    second.activity = sim::RobotActivity::Walking;
    second.destination = second.apartment;
    second.nextActionAt = state.tick + 1;
    second.departedAt = second.nextActionAt - 1000;
    WalksForAWhile(second, state.city);

    auto world = sim::World::FromState(std::move(state));
    ASSERT_TRUE(world.has_value()) << world.error();
    world->RunFor(2);
    const sim::Robot* first = world->FindRobot(id);
    const sim::Robot* other = world->FindRobot(secondId);
    ASSERT_TRUE(first != nullptr && other != nullptr);
    // 1000 minutes cost 10; a walk that ends a minute late may cost 11.
    EXPECT_GE(Condition(*other, sim::BodyPart::Legs), 989);
    EXPECT_LE(Condition(*other, sim::BodyPart::Legs), 990);
    EXPECT_EQ(Condition(*first, sim::BodyPart::Legs), 0) << "legs went below 0 or not worn";
    // The head and the torso are not the legs.
    EXPECT_EQ(Condition(*other, sim::BodyPart::LeftHand), 1000);
}

// Work wears the hands, the dominant one more (step L5): after ten nights of a
// town at work, every robot with a job has lost more in its dominant hand than
// in the other, and robots without a job lost nothing.
// REQ-059
TEST(Body, WorkWearsTheDominantHandMore) {
    // Injuries (fights, dodgy parts, robberies) hurt a hand too, so they are
    // off here.
    sim::SimSettings settings;
    settings.body.badPartDamage = 0;
    settings.crime.fightPartDamage = 0;
    settings.crime.robberyDamage = 0;
    sim::World city = sim::World::Generate({.seed = 5, .robots = 200, .settings = settings});
    city.RunFor(10 * 1440);
    std::size_t workers = 0;
    for (const sim::Robot& robot : city.State().robots) {
        const sim::BodyPart other = robot.body.dominantHand == sim::BodyPart::LeftHand
                                        ? sim::BodyPart::RightHand
                                        : sim::BodyPart::LeftHand;
        const int dominant = Condition(robot, robot.body.dominantHand);
        EXPECT_LE(dominant, Condition(robot, other)) << robot.id.value;
        if (dominant < 1000) {
            ++workers;
        }
    }
    EXPECT_GT(workers, 20U) << "nobody finished a shift in ten nights";
}

// An injury takes condition from the one part `(id + tick) % 5` names, never
// below 0, and a lost part has nothing to hurt (step L6).
// REQ-060
TEST(Body, HurtBodyHurtsOnePartPickedWithoutADraw) {
    sim::Robot robot;
    robot.id = sim::EntityId{7};
    // 7 + 3 = 10, so the head (part 0) takes the blow.
    sim::HurtBody(robot, 150, 3);
    EXPECT_EQ(Condition(robot, sim::BodyPart::Head), 850);
    for (const sim::BodyPart part : {sim::BodyPart::Torso, sim::BodyPart::LeftHand,
                                     sim::BodyPart::RightHand, sim::BodyPart::Legs}) {
        EXPECT_EQ(Condition(robot, part), 1000);
    }
    // 7 + 7 = 14: the legs, which cannot fall below 0.
    sim::HurtBody(robot, 5000, 7);
    EXPECT_EQ(Condition(robot, sim::BodyPart::Legs), 0);
    // The legs hurt to 0 are lost, and the blow says so.
    EXPECT_TRUE(sim::Part(robot.body, sim::BodyPart::Legs).lost);
    // 7 + 6 = 13: the right hand (part 3), already lost: nothing to hurt.
    sim::Part(robot.body, sim::BodyPart::RightHand).lost = true;
    sim::Part(robot.body, sim::BodyPart::RightHand).condition = 0;
    EXPECT_FALSE(sim::HurtBody(robot, 100, 6));
    EXPECT_EQ(Condition(robot, sim::BodyPart::RightHand), 0);
    EXPECT_TRUE(sim::Part(robot.body, sim::BodyPart::RightHand).lost);
    // A head hurt to 0 is not lost: the robot is scrapped instead.
    sim::Robot head;
    head.id = sim::EntityId{5};
    sim::Part(head.body, sim::BodyPart::Head).condition = 50;
    EXPECT_FALSE(sim::HurtBody(head, 500, 0));  // 5 + 0 = 5: part 0, the head.
    EXPECT_EQ(Condition(head, sim::BodyPart::Head), 0);
    EXPECT_FALSE(sim::Part(head.body, sim::BodyPart::Head).lost);
}

// A robot with lost legs crawls to a hospital or a clinic and goes nowhere else for its
// outings (step L8); a town of healthy robots visits every kind of venue.
// REQ-061
TEST(Body, RobotsWithoutLegsOnlyGoWhereTheyGetNewOnes) {
    sim::WorldState state = sim::World::Generate({.seed = 5, .robots = 1000}).State();
    for (sim::Robot& robot : state.robots) {
        sim::PartState& legs = sim::Part(robot.body, sim::BodyPart::Legs);
        legs.lost = true;
        legs.condition = 0;
    }
    auto crawling = sim::World::FromState(std::move(state));
    ASSERT_TRUE(crawling.has_value()) << crawling.error();
    // A clinic fits new legs (step L12), so only the first venue of each robot
    // is a crawl: after it the robot walks wherever it likes.
    std::set<std::uint64_t> seen;
    std::size_t clinicVisits = 0;
    std::size_t otherVisits = 0;
    crawling->SetEventSink([&](const sim::SimEvent& event) {
        if (event.kind != sim::EventKind::ArrivedAtVenue || !seen.insert(event.robot.value).second) {
            return;
        }
        const auto room = crawling->Rooms().Find(event.room);
        ASSERT_TRUE(room.has_value());
        ++(room->room->kind == sim::RoomKind::Clinic || room->room->kind == sim::RoomKind::Ward ? clinicVisits : otherVisits);
    });
    crawling->RunFor(3 * sim::kMinutesPerDay);
    EXPECT_EQ(otherVisits, 0U);
    EXPECT_GT(clinicVisits, 0U);

    sim::World healthy = sim::World::Generate({.seed = 5, .robots = 1000});
    std::size_t healthyOther = 0;
    healthy.SetEventSink([&](const sim::SimEvent& event) {
        if (event.kind == sim::EventKind::ArrivedAtVenue &&
            healthy.Rooms().Find(event.room)->room->kind != sim::RoomKind::Clinic) {
            ++healthyOther;
        }
    });
    healthy.RunFor(3 * sim::kMinutesPerDay);
    EXPECT_GT(healthyOther, 0U);
}

// Hands hold things (step L9): a working hand holds one item.
TEST(Body, FreeHandsAreWorkingHandsMinusWhatIsHeld) {
    const sim::BodySettings settings;
    sim::Robot robot;
    EXPECT_EQ(sim::FreeHands(robot, settings), 2U);
    robot.held.push_back(sim::HeldItem::Shopping);
    EXPECT_EQ(sim::FreeHands(robot, settings), 1U);
    // A hand in broken condition holds nothing, and a lost one is gone.
    sim::Part(robot.body, sim::BodyPart::LeftHand).condition =
        static_cast<std::int32_t>(settings.brokenHandCondition);
    EXPECT_EQ(sim::FreeHands(robot, settings), 0U);
    robot.held.clear();
    EXPECT_EQ(sim::FreeHands(robot, settings), 1U);
    sim::Part(robot.body, sim::BodyPart::RightHand).lost = true;
    EXPECT_EQ(sim::FreeHands(robot, settings), 0U);
    // More held than hands never wraps round.
    robot.held = {sim::HeldItem::Tool, sim::HeldItem::Baton, sim::HeldItem::Parcel};
    EXPECT_EQ(sim::FreeHands(robot, settings), 0U);
}

// What a robot holds is saved, written by name, and a robot cannot hold more
// than it has hands.
TEST(Body, HeldItemsSurviveASaveAndCannotOutnumberTheHands) {
    sim::WorldState state = sim::World::Generate({.seed = 5, .robots = 20}).State();
    state.robots.front().held = {sim::HeldItem::Parcel, sim::HeldItem::Baton};
    auto encoded = sim::SerializeWorld(state);
    ASSERT_TRUE(encoded.has_value()) << encoded.error();
    EXPECT_NE(encoded->find("\"parcel\""), std::string::npos);
    auto loaded = sim::DeserializeWorld(*encoded);
    ASSERT_TRUE(loaded.has_value()) << loaded.error();
    EXPECT_EQ(loaded->robots.front().held, state.robots.front().held);
    auto world = sim::World::FromState(std::move(*loaded));
    ASSERT_TRUE(world.has_value()) << world.error();

    state.robots.front().held.push_back(sim::HeldItem::Tool);
    auto refused = sim::World::FromState(state);
    ASSERT_FALSE(refused.has_value());
    EXPECT_NE(refused.error().find("holds 3 items with 2 hands"), std::string::npos)
        << refused.error();
    state.robots.front().held.pop_back();
    sim::Part(state.robots.front().body, sim::BodyPart::LeftHand).lost = true;
    sim::Part(state.robots.front().body, sim::BodyPart::LeftHand).condition = 0;
    EXPECT_FALSE(sim::World::FromState(state).has_value());
}

// Things in the hands (step L10): shopping and parcels come home with the
// robot and are put down there, a baton or a tool never sits in the hands of
// a robot at rest, and nobody holds more than it has hands. (A generated city
// of this size has no police station, so the baton is tested by PickUp below.)
TEST(Body, RobotsPickThingsUpAndPutThemDown) {
    sim::SimSettings settings;
    sim::World city = sim::World::Generate({.seed = 5, .robots = 1500, .settings = settings});
    bool shopping = false;
    for (int tenMinutes = 0; tenMinutes < 3 * 144; ++tenMinutes) {
        city.RunFor(10);
        for (const sim::Robot& robot : city.State().robots) {
            ASSERT_LE(robot.held.size(), 2U);
            for (const sim::HeldItem item : robot.held) {
                if (item == sim::HeldItem::Baton || item == sim::HeldItem::Tool) {
                    EXPECT_NE(robot.activity, sim::RobotActivity::Resting)
                        << "a tool of the job held at home";
                }
                shopping = shopping || item == sim::HeldItem::Shopping ||
                           item == sim::HeldItem::Parcel;
                if (robot.activity == sim::RobotActivity::Resting) {
                    EXPECT_NE(item, sim::HeldItem::Shopping);
                    EXPECT_NE(item, sim::HeldItem::Parcel);
                }
            }
        }
    }
    EXPECT_TRUE(shopping);
    EXPECT_TRUE(sim::ValidateWorldState(city.State()));
}

// REQ-064
TEST(Body, PickUpFillsFreeHandsAndPutDownEmptiesTheNamedItems) {
    const sim::BodySettings settings;
    sim::Robot robot;
    sim::PickUp(robot, sim::HeldItem::Baton, settings);
    sim::PickUp(robot, sim::HeldItem::Shopping, settings);
    sim::PickUp(robot, sim::HeldItem::Parcel, settings);  // No third hand.
    ASSERT_EQ(robot.held.size(), 2U);
    sim::PutDown(robot, sim::HeldItem::Shopping, sim::HeldItem::Parcel);
    ASSERT_EQ(robot.held.size(), 1U);
    EXPECT_EQ(robot.held.front(), sim::HeldItem::Baton);
    sim::PutDown(robot, sim::HeldItem::Baton, sim::HeldItem::Tool);
    EXPECT_TRUE(robot.held.empty());
}

// A job that needs two hands, done with one, goes badly (step L11): a town of
// robots that each lost a hand loses far more jobs in a week than the same
// town with its hands, and a job that needs one does not mind. The jobs lost
// are counted, not the robots still out of work at the end: a town with
// openings hires the fired back within days (task X, X8: denser towns have
// them), which says nothing about the rule.
// REQ-062
TEST(Body, OneHandedWorkersLoseTheirJobsInWorkshops) {
    const auto jobsLost = [](bool loseAHand) {
        sim::WorldState state = sim::World::Generate({.seed = 5, .robots = 600}).State();
        // A lost hand stays lost: no part is affordable (step L12 fits them).
        state.settings.body.newPartPrice = 100000;
        state.settings.body.usedPartPrice = 100000;
        for (sim::Robot& robot : state.robots) {
            if (loseAHand) {
                sim::PartState& hand = sim::Part(robot.body, sim::BodyPart::LeftHand);
                hand.lost = true;
                hand.condition = 0;
            }
        }
        auto world = sim::World::FromState(std::move(state));
        EXPECT_TRUE(world.has_value());
        std::size_t lost = 0;
        world->SetEventSink([&](const sim::SimEvent& event) {
            lost += event.kind == sim::EventKind::Remembered && event.memory == sim::MemoryKind::LostJob ? 1 : 0;
        });
        world->RunFor(8 * sim::kMinutesPerDay);
        return lost;
    };
    EXPECT_GT(jobsLost(true), jobsLost(false) + 20);
}

namespace {
// The same town twice: whole, and with some damage applied to every robot.
sim::World Town(const std::function<void(sim::Robot&)>& damage) {
    sim::WorldState state = sim::World::Generate({.seed = 5, .robots = 600}).State();
    for (sim::Robot& robot : state.robots) {
        damage(robot);
    }
    auto world = sim::World::FromState(std::move(state));
    EXPECT_TRUE(world.has_value()) << world.error();
    return std::move(*world);
}

void WearOut(sim::Robot& robot, sim::BodyPart part) {
    // Low, but not destroyed: a head or a torso at 0 would scrap the robot.
    std::int32_t& condition = sim::Part(robot.body, part).condition;
    condition = std::min(condition, 100);
}
}  // namespace

// The torso is the power (step L11): a robot with a damaged torso runs its
// battery down faster, so the town's average charge after a day is lower.
// REQ-063
TEST(Body, ADamagedTorsoDrainsTheBatteryFaster) {
    sim::World whole = Town([](sim::Robot&) {});
    sim::World damaged = Town([](sim::Robot& robot) { WearOut(robot, sim::BodyPart::Torso); });
    whole.RunFor(20 * 60);
    damaged.RunFor(20 * 60);
    const auto average = [](const sim::World& world) {
        std::int64_t total = 0;
        for (const sim::Robot& robot : world.State().robots) {
            total += robot.needs.charge;
        }
        return total / static_cast<std::int64_t>(world.State().robots.size());
    };
    EXPECT_LT(average(damaged), average(whole));
}

// The head is the talker and the clock (step L11): with damaged heads the
// town's bonds end the days worse and more robots clock in late.
// REQ-063
TEST(Body, ADamagedHeadTalksWorseAndComesLate) {
    sim::World whole = Town([](sim::Robot&) {});
    sim::World damaged = Town([](sim::Robot& robot) { WearOut(robot, sim::BodyPart::Head); });
    whole.RunFor(3 * sim::kMinutesPerDay);
    damaged.RunFor(3 * sim::kMinutesPerDay);
    const auto affinity = [](const sim::World& world) {
        std::int64_t total = 0;
        for (const sim::Robot& robot : world.State().robots) {
            for (const sim::Bond& bond : robot.bonds) {
                total += bond.affinity;
            }
        }
        return total;
    };
    const auto late = [](const sim::World& world) {
        std::uint64_t total = 0;
        for (const sim::DailyStats& day : world.State().history) {
            total += day.counted.lateArrivals;
        }
        return total;
    };
    EXPECT_LT(affinity(damaged), affinity(whole));
    EXPECT_GT(late(damaged), late(whole));
}

namespace {
// A town one minute before its first robot walks into a venue of this kind,
// with the robot made to need it: `prepare` edits the robot (and its credits).
struct Visit {
    sim::World world;
    sim::EntityId robot;
    sim::EntityId venue;
};

Visit AtAVenue(sim::RoomKind kind, const std::function<void(sim::WorldState&, sim::Robot&)>& prepare) {
    sim::World start = sim::World::Generate({.seed = 5, .robots = 1000});
    sim::WorldState state = start.State();
    const auto venues = start.Rooms().RoomsOfKind(kind);
    EXPECT_FALSE(venues.empty());
    sim::Robot& robot = state.robots.front();
    robot.activity = sim::RobotActivity::Walking;
    robot.destination = venues.front().room->id;
    robot.departedAt = state.tick;
    robot.nextActionAt = state.tick + 1;
    WalksForAWhile(robot, state.city);
    prepare(state, robot);
    const sim::EntityId id = robot.id;
    auto world = sim::World::FromState(std::move(state));
    EXPECT_TRUE(world.has_value()) << world.error();
    return {std::move(*world), id, venues.front().room->id};
}
}  // namespace

// A hospital fits a lost hand as good as new, for the price (step L12), and the
// money adds up.
// REQ-065 REQ-369
TEST(Body, AHospitalFitsANewHand) {
    Visit visit = AtAVenue(sim::RoomKind::Ward, [](sim::WorldState& state, sim::Robot& robot) {
        sim::SetCredits(state, robot, 5000);
        sim::Part(robot.body, sim::BodyPart::RightHand).lost = true;
        sim::Part(robot.body, sim::BodyPart::RightHand).condition = 0;
        robot.wear = 0;
        sim::CapBody(robot);
    });
    visit.world.RunFor(2);
    const sim::Robot* robot = visit.world.FindRobot(visit.robot);
    ASSERT_TRUE(robot != nullptr);
    EXPECT_FALSE(sim::Part(robot->body, sim::BodyPart::RightHand).lost);
    EXPECT_EQ(Condition(*robot, sim::BodyPart::RightHand), 1000);
    EXPECT_EQ(visit.world.State().today.partsFitted, 1);
    EXPECT_TRUE(sim::ValidateEconomy(visit.world.State()));
}

// The black market sells a used part, cheaper and worn from the start, and a
// clinic fits it for its fee.
// REQ-370
TEST(Body, AClinicFitsTheHandBoughtAtTheBlackMarket) {
    Visit visit = AtAVenue(sim::RoomKind::BlackMarket, [](sim::WorldState& state, sim::Robot& robot) {
        sim::SetCredits(state, robot, 5000);
        sim::Part(robot.body, sim::BodyPart::LeftHand).lost = true;
        sim::Part(robot.body, sim::BodyPart::LeftHand).condition = 0;
        // A hand off a scrapped robot of its own style lies in the market.
        const auto worn = std::ranges::find_if(state.items, [&](const sim::Item& item) {
            const auto design = std::ranges::find(sim::Designs(), item.design, &sim::Design::name);
            return item.where == robot.id && design != sim::Designs().end() &&
                   design->slot == sim::WardrobeSlot::LeftHand;
        });
        ASSERT_NE(worn, state.items.end());
        sim::Item used = *worn;
        used.id = state.itemIds.Allocate();
        used.place = sim::ItemPlace::Room;
        used.where = robot.destination;
        used.owner = {};
        used.condition = 700;
        state.items.push_back(used);
    });
    visit.world.RunFor(2);
    const sim::Robot* robot = visit.world.FindRobot(visit.robot);
    ASSERT_TRUE(robot != nullptr);
    EXPECT_TRUE(sim::Part(robot->body, sim::BodyPart::LeftHand).lost) << "the market fits nothing";
    const auto kept = [](const sim::World& world) {
        return std::ranges::count(world.State().items, sim::ItemPlace::Kept, &sim::Item::place);
    };
    EXPECT_EQ(kept(visit.world), 1);
    EXPECT_TRUE(sim::ValidateEconomy(visit.world.State()));
    EXPECT_TRUE(sim::ValidateWorldState(visit.world.State()));

    sim::WorldState state = visit.world.State();
    sim::Robot& patient = *std::ranges::find(state.robots, visit.robot, &sim::Robot::id);
    const sim::Room& clinic = *visit.world.Rooms().RoomsOfKind(sim::RoomKind::Clinic).front().room;
    patient.activity = sim::RobotActivity::Walking;
    patient.destination = clinic.id;
    patient.departedAt = state.tick;
    patient.nextActionAt = state.tick + 1;
    WalksForAWhile(patient, state.city);
    const std::int64_t before = patient.credits + patient.savings;
    auto world = sim::World::FromState(std::move(state));
    ASSERT_TRUE(world.has_value()) << world.error();
    world->RunFor(2);
    const sim::Robot& fitted = *world->FindRobot(visit.robot);
    EXPECT_FALSE(sim::Part(fitted.body, sim::BodyPart::LeftHand).lost);
    EXPECT_EQ(Condition(fitted, sim::BodyPart::LeftHand), 700);
    EXPECT_EQ(kept(*world), 0);
    EXPECT_LT(before - fitted.credits - fitted.savings, sim::BodySettings{}.newPartPrice) << "only the fee";
    EXPECT_TRUE(sim::ValidateEconomy(world->State()));
    EXPECT_TRUE(sim::ValidateWorldState(world->State()));
}

// Without a part of its own the robot gets one of the clinic's few, for more
// than a new one costs in a hospital; a whole robot gets nothing and pays
// nothing.
// REQ-370
TEST(Body, AClinicSellsFromItsReserve) {
    EXPECT_GT(sim::BodySettings{}.reservePartPrice, sim::BodySettings{}.newPartPrice);
    for (const bool lost : {true, false}) {
        std::int64_t before = 0;
        Visit visit = AtAVenue(sim::RoomKind::Clinic, [&](sim::WorldState& state, sim::Robot& robot) {
            sim::SetCredits(state, robot, 5000);
            sim::Part(robot.body, sim::BodyPart::LeftHand) = {.condition = lost ? 0 : 900, .lost = lost};
            before = robot.credits + robot.savings;
        });
        visit.world.RunFor(2);
        const sim::Robot& robot = *visit.world.FindRobot(visit.robot);
        const std::int64_t paid = before - robot.credits - robot.savings;
        EXPECT_FALSE(sim::Part(robot.body, sim::BodyPart::LeftHand).lost);
        EXPECT_EQ(visit.world.State().today.partsFitted, lost ? 1 : 0);
        EXPECT_EQ(paid > sim::BodySettings{}.reservePartPrice, lost) << paid;
        EXPECT_EQ(paid == 0, !lost) << paid;
        EXPECT_TRUE(sim::ValidateEconomy(visit.world.State()));
    }
}

// A worn robot that can pay has its torso exchanged: wear falls by what the
// surgery removes, the torso is as good as the new wear allows, the head keeps
// its condition, and the visit takes the surgery's minutes.
TEST(Body, TorsoSurgeryGivesANewTorso) {
    Visit visit = AtAVenue(sim::RoomKind::Ward, [](sim::WorldState& state, sim::Robot& robot) {
        sim::SetCredits(state, robot, 5000);
        robot.wear = 800;
        sim::CapBody(robot);
    });
    visit.world.RunFor(2);
    const sim::Robot* robot = visit.world.FindRobot(visit.robot);
    ASSERT_TRUE(robot != nullptr);
    EXPECT_LE(robot->wear, 300 + 10) << "surgery took no wear away";
    EXPECT_GE(Condition(*robot, sim::BodyPart::Torso), sim::kMaxWear - 300 - 10);
    EXPECT_LE(Condition(*robot, sim::BodyPart::Head), 200 + 20) << "the head is not exchanged";
    EXPECT_GE(robot->nextActionAt, visit.world.State().tick + 230);
    EXPECT_EQ(visit.world.State().today.torsoSurgeries, 1);
    EXPECT_TRUE(sim::ValidateEconomy(visit.world.State()));
    EXPECT_TRUE(sim::ValidateWorldState(visit.world.State()));
}

// An outpatient ward mends the worst of the hands and the legs while the robot stays.
// REQ-065
TEST(Body, AnOutpatientWardMendsTheWorstLimb) {
    Visit visit = AtAVenue(sim::RoomKind::RepairWard, [](sim::WorldState& state, sim::Robot& robot) {
        sim::SetCredits(state, robot, 5000);
        sim::Part(robot.body, sim::BodyPart::Legs).condition = 300;
        sim::Part(robot.body, sim::BodyPart::LeftHand).condition = 800;
        robot.nextActionAt = state.tick + 1;
    });
    visit.world.RunFor(62);
    const sim::Robot* robot = visit.world.FindRobot(visit.robot);
    ASSERT_TRUE(robot != nullptr);
    EXPECT_GT(Condition(*robot, sim::BodyPart::Legs), 300);
    EXPECT_EQ(Condition(*robot, sim::BodyPart::LeftHand), 800) << "only the worst is mended";
}

// A robbery hurts the victim in one part and the victim remembers it; a robber
// needs a free hand (step L13). A small town (1500 robots, 10 days) with ten
// times the robbery attempts, once as it is and once with no robber able to
// hold anything.
TEST(Body, RobberiesHurtAndRobbersNeedAHand) {
    const auto run = [](bool handless) {
        sim::SimSettings settings;
        settings.crime.robberyDamage = 1000;
        // Ten times as many robbery attempts, so a small town has plenty.
        settings.crime.robberyPercent = 30;
        // A lost hand stays lost: no part is affordable (step L12 fits them).
        settings.body.newPartPrice = 100000;
        settings.body.usedPartPrice = 100000;
        sim::WorldState state =
            sim::World::Generate({.seed = 1, .robots = 1500, .settings = settings}).State();
        if (handless) {
            for (sim::Robot& robot : state.robots) {
                for (const sim::BodyPart hand : {sim::BodyPart::LeftHand, sim::BodyPart::RightHand}) {
                    sim::Part(robot.body, hand).lost = true;
                    sim::Part(robot.body, hand).condition = 0;
                }
            }
        }
        auto world = sim::World::FromState(std::move(state));
        EXPECT_TRUE(world.has_value());
        world->RunFor(10 * sim::kMinutesPerDay);
        std::uint64_t robberies = 0;
        for (const sim::DailyStats& day : world->State().history) {
            robberies += day.counted.robberies;
        }
        std::int64_t injuries = 0;
        for (const sim::DailyStats& day : world->State().history) {
            injuries += day.counted.injuries;
        }
        // Every robbery that goes through hurts its victim, and the day's
        // counters say so (step L16).
        EXPECT_GE(injuries, static_cast<std::int64_t>(robberies));
        std::size_t injured = 0;
        for (const sim::Robot& robot : world->State().robots) {
            for (const sim::Memory& memory : robot.memories) {
                injured += memory.kind == sim::MemoryKind::Injured ? 1 : 0;
            }
        }
        return std::pair{robberies, injured};
    };
    const auto [robberies, injured] = run(false);
    EXPECT_GT(robberies, 0U);
    EXPECT_GT(injured, 0U) << "nobody remembers being hurt";
    // A newcomer has hands, so a few robberies are still possible.
    EXPECT_LT(run(true).first, robberies / 10) << "robbers without hands robbed";
}
