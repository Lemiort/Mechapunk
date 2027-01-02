// The simulation host as the game uses it: a worker running the city, and this
// thread reading a frame a picture. Tests wait on conditions with a generous
// time limit; where real time is the subject, a stalled computer is allowed for.
#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

#include "SimulationHost.hpp"
#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/Save.hpp"

namespace sim = mechapunk::sim;
using mechapunk::SimulationHost;
using mechapunk::WorldFrame;

namespace {

constexpr double kFastest = 1000000.0;  // The game's highest speed.
constexpr auto kPicture = std::chrono::milliseconds(5);

sim::World SmallCity() { return sim::World::Generate({.seed = 5, .robots = 200}); }

// Draws pictures until `done` says so of one; null when that takes too long.
template <typename Done>
std::shared_ptr<const WorldFrame> DrawUntil(SimulationHost& host, const Done& done) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    while (std::chrono::steady_clock::now() < deadline) {
        auto frame = host.LatestFrame();
        if (done(*frame)) {
            return frame;
        }
        std::this_thread::sleep_for(kPicture);
    }
    return nullptr;
}

// The world itself at the minute it is at, read from a save of it.
sim::WorldState Saved(SimulationHost& host, const std::string& name) {
    const auto path = std::filesystem::temp_directory_path() / name;
    const auto saved = host.Save(path);
    EXPECT_TRUE(saved.has_value()) << saved.error();
    auto world = sim::LoadWorldFromFile(path);
    EXPECT_TRUE(world.has_value()) << world.error();
    std::filesystem::remove(path);
    return std::move(*world);
}

// Every panel's data in the frame is the world's of that very minute.
void ExpectFrameOf(const WorldFrame& frame, const sim::WorldState& state) {
    ASSERT_EQ(frame.tick, state.tick);
    ASSERT_EQ(frame.robots.size(), state.robots.size());
    ASSERT_EQ(frame.social->size(), state.robots.size());
    for (std::size_t n = 0; n != state.robots.size(); ++n) {
        EXPECT_EQ(frame.robots[n].id, state.robots[n].id);
        EXPECT_EQ(frame.robots[n].credits, state.robots[n].credits);
        EXPECT_EQ(frame.robots[n].location, state.robots[n].location);
        EXPECT_EQ((*frame.social)[n].bonds.size(), state.robots[n].bonds.size());
        EXPECT_EQ((*frame.social)[n].memories.size(), state.robots[n].memories.size());
    }
    EXPECT_EQ(frame.economy->created, state.economy.created);
    EXPECT_EQ(frame.economy->supplyMarket, state.economy.supplyMarket);
    EXPECT_EQ(frame.economy->today.rent, state.today.rent);
    EXPECT_EQ(frame.economy->today.visits, state.today.visits);
    EXPECT_EQ(frame.economy->today.walks, state.today.walks);
    EXPECT_EQ(frame.economy->today.venueSales, state.today.venueSales);
    EXPECT_EQ(frame.economy->loans.size(), state.economy.loans.size());
    EXPECT_EQ(frame.economy->history->size(), state.history.size());
    EXPECT_EQ(frame.chronicle->size(), state.chronicle.size());
    EXPECT_EQ(frame.gangs->size(), state.gangs.size());
    EXPECT_EQ(frame.projects->size(), state.projects.size());
}

// REQ-275
TEST(SimulationHost, FastForwardMakesNoMoreFramesThanAreRead) {
    SimulationHost host(SmallCity());
    host.SetSpeed(kFastest);
    const sim::Tick start = host.LatestFrame()->tick;
    std::uint64_t read = 1;
    const auto last = DrawUntil(host, [&](const WorldFrame& frame) {
        ++read;
        return frame.tick >= start + (2 * sim::kMinutesPerDay);
    });
    ASSERT_NE(last, nullptr);
    // One for each picture, the first of all, and one for the change of speed.
    EXPECT_LE(host.FramesMade(), read + 2);
    EXPECT_LT(host.FramesMade(), static_cast<std::uint64_t>(last->tick - start));
}

// REQ-275
TEST(SimulationHost, EveryMinuteIsShownAtASpeedPicturesCanFollow) {
    SimulationHost host(SmallCity());
    host.SetSpeed(120.0);  // Half a second a minute, a hundred pictures.
    sim::Tick shown = host.LatestFrame()->tick;
    const sim::Tick start = shown;
    auto readAt = std::chrono::steady_clock::now();
    ASSERT_NE(DrawUntil(host,
                        [&](const WorldFrame& frame) {
                            const auto now = std::chrono::steady_clock::now();
                            if (now - readAt < std::chrono::milliseconds(200)) {
                                EXPECT_LE(frame.tick, shown + 1);
                            }
                            readAt = now;
                            shown = frame.tick;
                            return shown >= start + 4;
                        }),
              nullptr);
}

// A window that was minimised, or held by the mouse, draws no pictures. The
// first one after that shows the city as it is, not as it was, though the next
// minute is still long in coming.
// REQ-275
TEST(SimulationHost, AfterAWhileWithoutPicturesTheViewCatchesUp) {
    SimulationHost host(SmallCity());
    host.SetSpeed(100.0);  // Over half a second a minute.
    const sim::Tick start = host.LatestFrame()->tick;
    ASSERT_NE(DrawUntil(host, [&](const WorldFrame& frame) { return frame.tick > start; }), nullptr);
    std::this_thread::sleep_for(std::chrono::seconds(2));
    // A few pictures: the worker may be at a minute just then.
    sim::Tick shown = 0;
    for (int picture = 0; picture != 5; ++picture) {
        shown = host.LatestFrame()->tick;
        std::this_thread::sleep_for(kPicture);
    }
    EXPECT_LE(Saved(host, "mechapunk-host-late.json").tick, shown + 1);
}

// REQ-275
TEST(SimulationHost, WithoutPicturesAChangeOfSpeedLetsTheCityRunOn) {
    SimulationHost host(SmallCity());
    const sim::Tick start = host.LatestFrame()->tick;
    host.SetSpeed(kFastest);
    // The window is minimised: the game reads no frame, but calls this.
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    sim::Tick reached = start;
    while (reached < start + 100 && std::chrono::steady_clock::now() < deadline) {
        host.Settle();
        std::this_thread::sleep_for(kPicture);
        reached = Saved(host, "mechapunk-host-minimised.json").tick;
    }
    EXPECT_GE(reached, start + 100);
}

// REQ-275
TEST(SimulationHost, APauseShowsTheMinuteTheCityStoppedAt) {
    SimulationHost host(SmallCity());
    host.SetSpeed(kFastest);
    for (int pause = 0; pause != 5; ++pause) {
        const sim::Tick before = host.LatestFrame()->tick;
        ASSERT_NE(DrawUntil(host,
                            [&](const WorldFrame& frame) { return frame.tick > before + 1500; }),
                  nullptr);
        host.SetPaused(true);
        const sim::WorldState world = Saved(host, "mechapunk-host-pause.json");
        const auto frame =
            DrawUntil(host, [&](const WorldFrame& each) { return each.tick == world.tick; });
        ASSERT_NE(frame, nullptr) << "the frame stayed behind the city";
        ExpectFrameOf(*frame, world);
        // It stays there, and the clock with it.
        std::this_thread::sleep_for(kPicture);
        EXPECT_EQ(host.LatestFrame()->tick, frame->tick);
        EXPECT_EQ(static_cast<sim::Tick>(host.RenderTick()), frame->tick);
        // Step by step, and then nine before the next picture: the panels show
        // that very minute, not lists of up to ten minutes ago.
        auto mirror = sim::World::FromState(world);
        ASSERT_TRUE(mirror.has_value()) << mirror.error();
        for (const int steps : {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 9}) {
            for (int step = 0; step != steps; ++step) {
                host.RequestStep();
                mirror->Step();
            }
            const auto stepped = DrawUntil(host, [&](const WorldFrame& each) {
                return each.tick == mirror->CurrentTick();
            });
            ASSERT_NE(stepped, nullptr);
            ExpectFrameOf(*stepped, mirror->State());
        }
        host.SetPaused(false);
    }
}

// REQ-275
TEST(SimulationHost, SlowingDownShowsTheCurrentMinuteAtOnce) {
    SimulationHost host(SmallCity());
    host.SetSpeed(kFastest);
    const sim::Tick start = host.LatestFrame()->tick;
    ASSERT_NE(DrawUntil(host, [&](const WorldFrame& frame) { return frame.tick > start + 2000; }),
              nullptr);
    host.SetSpeed(1.0);  // The next minute is a real one away.
    EXPECT_FALSE(host.IsPaused());
    const sim::WorldState world = Saved(host, "mechapunk-host-slow.json");
    const auto frame = DrawUntil(host, [&](const WorldFrame& each) {
        EXPECT_FALSE(host.IsPaused()) << "the host's own pause is not the player's";
        return each.tick == world.tick;
    });
    ASSERT_NE(frame, nullptr);
    ExpectFrameOf(*frame, world);
    // And it does run on: fast again, the minutes pass.
    host.SetSpeed(kFastest);
    EXPECT_NE(DrawUntil(host,
                        [&](const WorldFrame& each) { return each.tick > frame->tick + 100; }),
              nullptr);
}

// REQ-275
TEST(SimulationHost, StepsWhilePausedAreShown) {
    SimulationHost host(SmallCity());
    host.SetPaused(true);
    const sim::Tick start = host.LatestFrame()->tick;
    for (sim::Tick step = 1; step != 6; ++step) {
        host.RequestStep();
        const auto frame =
            DrawUntil(host, [&](const WorldFrame& each) { return each.tick == start + step; });
        ASSERT_NE(frame, nullptr) << "step " << step;
    }
    // Several before the next picture, as with the key held down.
    for (int step = 0; step != 7; ++step) {
        host.RequestStep();
    }
    ASSERT_NE(DrawUntil(host, [&](const WorldFrame& each) { return each.tick == start + 12; }),
              nullptr);
    EXPECT_TRUE(host.IsPaused());
    // A step is for a paused city only.
    host.SetPaused(false);
    host.RequestStep();
    const sim::WorldState world = Saved(host, "mechapunk-host-step.json");
    EXPECT_EQ(world.tick, start + 12);
}

// The host holds the worker for a moment when the speed changes. A step asked
// for right then is one asked of a running city: nothing happens.
// REQ-275
TEST(SimulationHost, AStepIsNoneWhileTheCityRuns) {
    SimulationHost host(SmallCity());
    const sim::Tick start = host.LatestFrame()->tick;
    host.SetSpeed(2.0);  // Half a real minute to the next one.
    host.RequestStep();
    EXPECT_EQ(Saved(host, "mechapunk-host-none.json").tick, start);
}

// REQ-275
TEST(SimulationHost, SharedListsAreNeverTenMinutesOld) {
    SimulationHost host(SmallCity());
    sim::World mirror = SmallCity();
    host.SetSpeed(kFastest);
    const sim::Tick start = host.LatestFrame()->tick;
    std::uint64_t compared = 0;
    ASSERT_NE(
        DrawUntil(host,
                  [&](const WorldFrame& frame) {
                      // The day's counters only grow, but for midnight: those in
                      // the frame are at least what they were ten minutes ago.
                      const sim::Tick from = std::max(start + 9, frame.tick) - 9;
                      while (mirror.CurrentTick() < from) {
                          mirror.Step();
                      }
                      if (sim::StartOfDay(from) == sim::StartOfDay(frame.tick)) {
                          EXPECT_GE(frame.economy->today.visits, mirror.State().today.visits)
                              << "at minute " << frame.tick;
                          ++compared;
                      }
                      EXPECT_EQ(frame.economy->history->size(),
                                static_cast<std::size_t>(frame.tick / sim::kMinutesPerDay -
                                                         start / sim::kMinutesPerDay));
                      return frame.tick > start + (3 * sim::kMinutesPerDay);
                  }),
        nullptr);
    EXPECT_GT(compared, 10U);
}

// REQ-275
TEST(SimulationHost, NoEventIsMissedInFastForward) {
    SimulationHost host(SmallCity());
    host.SetSpeed(kFastest);
    const sim::Tick start = host.LatestFrame()->tick;
    ASSERT_NE(DrawUntil(host,
                        [&](const WorldFrame& frame) {
                            return frame.tick > start + (sim::kMinutesPerDay / 2);
                        }),
              nullptr);
    host.SetPaused(true);
    const sim::Tick end = Saved(host, "mechapunk-host-events.json").tick;

    sim::World mirror = SmallCity();
    std::unordered_map<std::uint64_t, std::size_t> events;
    mirror.SetEventSink([&](const sim::SimEvent& event) { ++events[event.robot.value]; });
    while (mirror.CurrentTick() < end) {
        mirror.Step();
    }
    std::size_t some = 0;
    for (const sim::Robot& robot : mirror.State().robots) {
        const std::size_t kept = host.RecentEvents(robot.id, 1000).size();
        EXPECT_EQ(kept, std::min<std::size_t>(events[robot.id.value], 40));
        some += kept;
    }
    EXPECT_GT(some, 200U);
}

// A robot is never drawn more than a minute beyond what its frame knows.
// REQ-275
TEST(SimulationHost, TheDrawnTimeStaysWithTheFrame) {
    SimulationHost host(SmallCity());
    host.SetSpeed(kFastest);
    const sim::Tick start = host.LatestFrame()->tick;
    ASSERT_NE(DrawUntil(host,
                        [&](const WorldFrame& frame) {
                            // The worker goes on between the two readings.
                            std::this_thread::sleep_for(kPicture);
                            EXPECT_LE(host.RenderTick(), static_cast<double>(frame.tick + 1));
                            return frame.tick > start + 3000;
                        }),
              nullptr);
}

// REQ-282: the frame says what every robot wears, for its figure.
TEST(SimulationHost, AFrameSaysWhatEveryRobotWears) {
    SimulationHost host(SmallCity());
    const auto frame = host.LatestFrame();
    for (const auto& robot : frame->robots) {
        const auto* info = SimulationHost::FindRobotInfo(*frame, robot.id);
        ASSERT_NE(info, nullptr);
        // Head, body and at least three garments.
        EXPECT_GE(info->worn.size(), 11U) << info->name;
    }
}

// REQ-328: a robot is in the courier uniform exactly while it is a courier at
// work, at the depot or out with a delivery.
TEST(SimulationHost, CouriersAreInUniformOnTheirShift) {
    sim::World city = SmallCity();
    const auto depots = city.Rooms().RoomsOfKind(sim::RoomKind::CourierDepot);
    ASSERT_GE(depots.size(), 1U);
    std::set<std::uint64_t> depotIds;
    for (const auto& depot : depots) {
        depotIds.insert(depot.room->id.value);
    }
    std::size_t atDepot = 0;
    std::size_t out = 0;
    std::size_t offShift = 0;
    city.RunFor(sim::kMinutesPerDay);  // On the first day little is short.
    for (int part = 0; part < 48; ++part) {
        city.RunFor(sim::kMinutesPerHour / 2);
        auto copy = sim::World::FromState(city.State());
        ASSERT_TRUE(copy.has_value()) << copy.error();
        SimulationHost host(std::move(*copy));
        const auto frame = host.LatestFrame();
        ASSERT_EQ(frame->tick, city.CurrentTick());
        for (const sim::Robot& robot : city.State().robots) {
            const bool courier = depotIds.contains(robot.workspace.value);
            const bool working = robot.activity == sim::RobotActivity::Working;
            const bool delivering = robot.patrol.IsValid();
            EXPECT_EQ(SimulationHost::FindRobot(*frame, robot.id)->uniform, courier && (working || delivering));
            atDepot += courier && working && !delivering ? 1U : 0U;
            out += courier && delivering ? 1U : 0U;
            offShift += courier && !working && !delivering ? 1U : 0U;
        }
    }
    EXPECT_GT(atDepot, 0U);
    EXPECT_GT(out, 0U);
    EXPECT_GT(offShift, 0U);
}

// REQ-329: what stands on the racks of every warehouse.
TEST(SimulationHost, AFrameHasTheStockOfEveryWarehouse) {
    sim::World city = sim::World::Generate({.seed = 5, .robots = 2000});
    std::map<std::uint64_t, sim::StockCounts> expected;
    for (const sim::Building& building : city.State().city.buildings) {
        for (const sim::Room& room : building.rooms) {
            if (sim::IsWarehouse(room)) {
                sim::StockCounts& stock = expected[building.id.value];
                for (const sim::Item& item : city.State().items) {
                    if (item.place == sim::ItemPlace::Room && item.where == room.id) {
                        stock.at(static_cast<std::size_t>(item.kind)) += item.count;
                    }
                }
            }
        }
    }
    ASSERT_FALSE(expected.empty());
    SimulationHost host(std::move(city));
    const auto frame = host.LatestFrame();
    ASSERT_NE(frame->warehouses, nullptr);
    if (frame->tick < 10) {
        EXPECT_EQ(*frame->warehouses, expected);
    }
    EXPECT_EQ(frame->warehouses->size(), expected.size());
}

// REQ-329, REQ-334: what every room but homes and warehouses has in store, and
// the couriers whose empty cartons are at their depot.
TEST(SimulationHost, AFrameHasTheStoresOfRoomsAndTheCouriersWhoAreIn) {
    sim::World city = sim::World::Generate({.seed = 5, .robots = 2000});
    while (sim::MinuteOfDay(city.CurrentTick()) != 11 * 60) {
        city.Step();
    }
    const sim::WorldState& state = city.State();
    std::map<std::uint64_t, sim::StockCounts> expected;
    std::map<std::uint64_t, std::int64_t> idle;
    int shops = 0;
    for (const sim::Building& building : state.city.buildings) {
        for (const sim::Room& room : building.rooms) {
            if (room.kind == sim::RoomKind::CourierDepot) {
                idle[room.id.value] = std::ranges::count_if(state.robots, [&](const sim::Robot& robot) {
                    return robot.workspace == room.id && std::ranges::none_of(state.trade.deliveries, [&](const sim::Delivery& each) {
                               return each.courier == robot.id && each.state != sim::DeliveryState::Waiting;
                           });
                });
            }
            if (room.kind == sim::RoomKind::Apartment || room.kind == sim::RoomKind::VacantStore || sim::IsWarehouse(room)) {
                continue;
            }
            sim::StockCounts stock = room.kind == sim::RoomKind::Customs ? state.trade.customs : sim::StockCounts{};
            for (const sim::Item& item : state.items) {
                if (item.place == sim::ItemPlace::Room && item.where == room.id) {
                    stock.at(static_cast<std::size_t>(item.kind)) += item.count;
                }
            }
            if (const auto tool = sim::ToolOf(room)) {
                std::int64_t& tools = stock.at(static_cast<std::size_t>(*tool));
                tools = std::max<std::int64_t>(0, tools - room.capacity);
            }
            if (stock != sim::StockCounts{}) {
                expected[room.id.value] = stock;
                shops += room.kind == sim::RoomKind::Shop ? 1 : 0;
            }
        }
    }
    EXPECT_GT(shops, 0);
    ASSERT_FALSE(idle.empty());
    SimulationHost host(std::move(city));
    host.SetPaused(true);
    const auto frame = host.LatestFrame();
    ASSERT_NE(frame->stores, nullptr);
    ASSERT_NE(frame->idleCouriers, nullptr);
    if (sim::MinuteOfDay(frame->tick) < (11 * 60) + 10) {
        EXPECT_EQ(*frame->stores, expected);
        EXPECT_EQ(*frame->idleCouriers, idle);
    }
}

// REQ-348: the stores of the building the player opened, of the frame's minute.
TEST(SimulationHost, AFrameCountsTheOpenedBuildingsStores) {
    sim::World city = SmallCity();
    const auto shops = city.Rooms().RoomsOfKind(sim::RoomKind::Shop);
    ASSERT_GE(shops.size(), 1U);
    const sim::EntityId shop = shops.front().room->id;
    const sim::EntityId building = shops.front().building->id;
    SimulationHost host(std::move(city));
    host.SetPaused(true);
    EXPECT_FALSE(host.LatestFrame()->openedBuilding.IsValid());
    host.WatchBuilding(building);
    const auto frame = DrawUntil(host, [&](const WorldFrame& each) { return each.openedBuilding == building; });
    ASSERT_NE(frame, nullptr) << "the paused city showed no stores";
    ASSERT_TRUE(frame->opened.rooms.contains(shop.value));
    EXPECT_EQ(frame->opened.rooms.at(shop.value), frame->stores->at(shop.value)) << "a fresh frame counts both";
    EXPECT_LT(frame->opened.rooms.size(), frame->stores->size());
    host.WatchBuilding({});
    EXPECT_NE(DrawUntil(host, [](const WorldFrame& each) { return !each.openedBuilding.IsValid(); }), nullptr);
}

// REQ-357: the things of a box are those the boxes were counted from, in a room
// and where the rooms of a building store together; tools in use are in neither.
TEST(SimulationHost, AFrameHasTheThingsTheBoxesStandFor) {
    sim::World city = sim::World::Generate({.seed = 3, .robots = 5000});
    city.RunFor(sim::kMinutesPerDay / 2);  // The makers have begun.
    SimulationHost host(std::move(city));
    host.SetPaused(true);
    int rooms = 0;
    int pooled = 0;
    const auto check = [&](sim::EntityId place, const sim::StockCounts& stock) {
        for (std::size_t kind = 0; kind < stock.size(); ++kind) {
            if (stock.at(kind) == 0) {
                continue;
            }
            const mechapunk::BoxId box{.place = place, .kind = static_cast<sim::ItemKind>(kind), .number = 3};
            host.WatchBox(box);
            const auto frame = DrawUntil(host, [&](const WorldFrame& each) { return each.box && each.box->place == place && each.box->kind == box.kind; });
            ASSERT_NE(frame, nullptr);
            std::int64_t count = 0;
            for (const sim::Item& item : frame->boxed) {
                EXPECT_EQ(item.kind, box.kind);
                count += item.count;
            }
            EXPECT_EQ(count, stock.at(kind)) << place.value << " kind " << kind;
        }
    };
    for (const sim::Building& building : host.City().buildings) {
        const auto made = [](const sim::Room& room) { return sim::MakesGoods(room); };
        const bool shop = rooms < 3 && std::ranges::any_of(building.rooms, [](const sim::Room& room) { return room.kind == sim::RoomKind::Shop; });
        const bool store = pooled < 4 && std::ranges::any_of(building.rooms, [&](const sim::Room& room) { return made(room) || sim::IsWarehouse(room); });
        if (!shop && !store) {
            continue;
        }
        host.WatchBuilding(building.id);
        const auto frame = DrawUntil(host, [&](const WorldFrame& each) { return each.openedBuilding == building.id; });
        ASSERT_NE(frame, nullptr);
        sim::StockCounts all{};
        for (const auto& [id, stock] : frame->opened.rooms) {
            const auto room = std::ranges::find(building.rooms, sim::EntityId{id}, &sim::Room::id);
            if (made(*room)) {
                std::ranges::transform(all, stock, all.begin(), std::plus{});
            } else if (room->kind != sim::RoomKind::Customs) {
                check(room->id, stock);
                ++rooms;
            }
        }
        for (const auto& [id, stock] : frame->opened.warehouses) {
            std::ranges::transform(all, stock, all.begin(), std::plus{});
        }
        if (store) {
            check(building.id, all);
            pooled += all != sim::StockCounts{} ? 1 : 0;
        }
    }
    EXPECT_GT(rooms, 0);
    EXPECT_GT(pooled, 0);
    host.WatchBox(std::nullopt);
    EXPECT_NE(DrawUntil(host, [](const WorldFrame& each) { return !each.box && each.boxed.empty(); }), nullptr);
}

// REQ-322: the goods of the place the player looks at, in a paused city too.
TEST(SimulationHost, AFrameHasTheGoodsOfTheWatchedPlace) {
    sim::World city = SmallCity();
    const auto shops = city.Rooms().RoomsOfKind(sim::RoomKind::Shop);
    ASSERT_GE(shops.size(), 1U);
    const sim::EntityId shop = shops.front().room->id;
    const sim::EntityId robot = city.State().robots.front().id;
    const std::vector<sim::Item> onSale = city.ItemsAt(shop);
    ASSERT_FALSE(onSale.empty());
    SimulationHost host(std::move(city));
    host.SetPaused(true);
    EXPECT_TRUE(host.LatestFrame()->goods.empty());
    host.Watch(shop);
    const auto frame = DrawUntil(host, [&](const WorldFrame& each) { return each.goodsAt == shop; });
    ASSERT_NE(frame, nullptr) << "the paused city showed no goods";
    if (frame->tick == 0) {
        EXPECT_EQ(frame->goods, onSale);
    }
    EXPECT_FALSE(frame->goods.empty());
    host.Watch(robot);
    EXPECT_NE(DrawUntil(host, [&](const WorldFrame& each) { return each.goodsAt == robot; }), nullptr);
}

}  // namespace

// REQ-365
TEST(SimulationHost, AFrameSaysWhoTalksToWhom) {
    SimulationHost host(SmallCity());
    host.SetSpeed(kFastest);
    const auto frame = DrawUntil(host, [](const WorldFrame& each) { return each.talks != nullptr && each.talks->size() >= 4; });
    ASSERT_NE(frame, nullptr);
    for (const auto& [robot, talk] : *frame->talks) {
        const auto other = frame->talks->find(talk.other);
        ASSERT_NE(other, frame->talks->end());
        EXPECT_EQ(other->second.other, robot);
        EXPECT_NE(other->second.first, talk.first) << "one of them began";
        EXPECT_EQ(other->second.well, talk.well);
        EXPECT_LE(talk.since, static_cast<double>(frame->tick));
    }
}
