#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <exception>
#include <expected>
#include <filesystem>
#include <memory>
#include <map>
#include <optional>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "GoodsLists.hpp"
#include "PublishPolicy.hpp"
#include "RobotTalks.hpp"
#include "Selection.hpp"
#include "SimulationThread.hpp"
#include "SnapshotBuffer.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Chronicle.hpp"
#include "mechapunk/sim/Construction.hpp"
#include "mechapunk/sim/Gangs.hpp"
#include "mechapunk/sim/Route.hpp"
#include "mechapunk/sim/Performance.hpp"
#include "mechapunk/sim/World.hpp"

namespace mechapunk {

// What the renderer needs to know about one robot after a step.
struct LiftMotion;

struct RobotFrame {
    sim::EntityId id;
    sim::RobotActivity activity{};
    // Room the robot is in, or has just left while walking.
    sim::EntityId location;
    // Room the robot is walking to; none unless walking.
    sim::EntityId destination;
    // Buildings walked between; set while walking.
    sim::EntityId from;
    sim::EntityId to;
    sim::Tick departedAt{};
    sim::Tick arrivesAt{};
    sim::Tick nextActionAt{};
    sim::Tick shiftStartsAt{};
    sim::Tick commuteAt{};
    sim::Needs needs;
    std::int64_t credits{};
    std::int64_t rentOwed{};
    std::int64_t savings{};
    sim::EntityId bank;
    // Robots move house and change jobs, so these come with every frame.
    sim::EntityId apartment;
    sim::EntityId workspace;  // None while out of work.
    std::uint8_t jobLevel{};
    std::int32_t performance{};
    std::uint32_t age{};
    std::int32_t wear{};
    // The steps of this walk, as the robot saved them when it set off (task O,
    // step O3a): the view follows them instead of inventing the way (step O3c2),
    // and the metro part of the trip is read back from them with `sim::RideOf`
    // (step O3d removed the separate copy of the ride a frame used to carry).
    // Shared by every frame of the same walk, so a frame copies a pointer rather
    // than the steps; null for a robot that is not walking.
    std::shared_ptr<const std::vector<sim::RouteStep>> route;
    std::uint32_t gangColor{};  // 0 if no gang; shared by frames until population changes.
    sim::EntityId gang;  // Gang the robot belongs to, none if zero.
    std::uint32_t arrests{};
    // The body the figure shows (task L, step L14): its five parts and what
    // the robot holds.
    sim::Body body;
    std::vector<sim::HeldItem> held;
    // A courier on its shift, at the depot or on its way: seen in the uniform,
    // with the backpack.
    // REQ-328
    bool uniform{};
};
struct RobotInfo {
    std::string name;
    std::uint8_t daysOff{};
    std::uint8_t interests{};
    // Scrapped, but still remembered by someone.
    bool departed{false};
    // The designs of what it wears, which give the figure its look (REQ-282);
    // the names are the wardrobe's own.
    std::vector<std::string_view> worn;
};
// REQ-310
// A robot on its way to the city, for the train it sits in.
struct NewcomerFrame {
    sim::EntityId id;
    sim::Tick day{};
    std::uint32_t train{};
    std::uint32_t car{};
    std::uint32_t place{};
};
using RobotDirectory = std::unordered_map<std::uint64_t, RobotInfo>;

// Who a robot knows and what it remembers.
struct RobotSocial {
    std::vector<sim::Bond> bonds;
    std::vector<sim::Memory> memories;
};

// Money and ownership. Organizations, loans and the central bank's log are
// copied every ten minutes; statistics and owners only change at midnight,
// so frames of a day share one copy.
struct EconomyFrame {
    std::vector<sim::Organization> organizations;  // Sorted by id.
    std::vector<sim::Loan> loans;
    std::vector<sim::Emission> emissions;  // Oldest first.
    std::int64_t created{};
    std::int64_t destroyed{};
    std::int64_t supplyMarket{};
    sim::DayCounters today;
    std::shared_ptr<const std::vector<sim::DailyStats>> history;
    // The goods of last midnight, kind by kind, for the statistics. REQ-327
    std::vector<KindRow> kinds;
    // Owner of every room, by room id.
    std::shared_ptr<const std::unordered_map<std::uint64_t, sim::EntityId>> owners;

    [[nodiscard]] const sim::Organization* FindOrganization(sim::EntityId id) const;
    [[nodiscard]] const sim::Loan* LoanOf(sim::EntityId borrower) const;
    [[nodiscard]] sim::EntityId OwnerOf(sim::EntityId room) const;
};

// What is in store: a warehouse's rooms together by building id, every other
// room but homes by its own.
struct StoreCounts {
    std::map<std::uint64_t, sim::StockCounts> warehouses;
    std::map<std::uint64_t, sim::StockCounts> rooms;
};

// Immutable copy of the world's visible state at one minute; `PublishPolicy`
// says which minutes get one.
struct WorldFrame {
    sim::Tick tick{};
    // The weather's rain, 0 (dry) to sim::kMaxRain.
    std::uint32_t rain{};
    // The music on the central square, while somebody plays. REQ-313
    std::optional<sim::Performance> performance;
    // The simulation's settings (task: settings), for numbers the interface
    // shows, such as the tax rate and the point where a robot is fired.
    sim::SimSettings settings;
    std::vector<RobotFrame> robots;
    std::uint32_t resting{};
    std::uint32_t working{};
    std::uint32_t visiting{};
    std::uint32_t walking{};
    // In the order of `robots`. Frames of the same ten minutes share one copy,
    // as they do of the economy and the gangs.
    std::shared_ptr<const std::vector<RobotSocial>> social;
    // Those on their way, shared like the directory.
    std::shared_ptr<const std::vector<NewcomerFrame>> expected;
    // Every living robot, every remembered scrapped one and those on their way; shared by frames
    // until the population changes.
    std::shared_ptr<const RobotDirectory> directory;
    // The talks of the last ten minutes that had any. REQ-365
    std::shared_ptr<const RobotTalkMap> talks;
    std::shared_ptr<const EconomyFrame> economy;
    // The city as it is now, shared by frames until a room opens, closes or
    // changes; cityVersion counts those changes since the world was loaded.
    std::uint64_t cityVersion{};
    std::shared_ptr<const sim::City> city;
    // Gangs, published alongside economy data every ten minutes.
    std::shared_ptr<const std::vector<sim::Gang>> gangs;
    // The city's saved story, oldest first (see sim::ChronicleEntry). Frames
    // share one copy until a notable event adds an entry; Publish recopies
    // only when the list changed.
    std::shared_ptr<const std::vector<sim::ChronicleEntry>> chronicle;
    // The buildings going up, by building id (see sim::Project). A site starts,
    // grows or finishes only at midnight, where `ReviewConstruction` runs, so
    // frames of a night share one copy; the page for a project and the lists
    // of its builders read this list rather than the world.
    std::shared_ptr<const std::vector<sim::Project>> projects;
    // The things in the room or on the robot that `Watch` named.
    // REQ-322
    sim::EntityId goodsAt;
    std::vector<sim::Item> goods;
    // The place and kind of the box `WatchBox` named, and every such thing the
    // place has in store, in the order its boxes stand for them (StoredBoxes.hpp).
    // REQ-357
    std::optional<BoxId> box;
    std::vector<sim::Item> boxed;
    // What customs has to sell.
    // REQ-323
    sim::StockCounts customs{};
    // The work in the room `goodsAt`, if it makes goods and has begun.
    // REQ-324
    std::optional<sim::Batch> batch;
    // The books of the warehouse it is in. REQ-330
    std::optional<sim::WarehouseBooks> warehouse;
    // The deliveries from or to `goodsAt`, those it carries if it is a robot,
    // and those its couriers are at if it is their depot.
    // REQ-325
    std::vector<sim::Delivery> deliveries;
    std::int64_t courierFee{};
    // What each warehouse has on its racks, all its rooms together, by building
    // id; counted every ten minutes and shared by the frames between.
    // REQ-329
    std::shared_ptr<const std::map<std::uint64_t, sim::StockCounts>> warehouses;
    // The same by room id for every other room but homes: what it has to sell,
    // serve or fit, has made, or was brought; not the tools it works with.
    // REQ-334
    std::shared_ptr<const std::map<std::uint64_t, sim::StockCounts>> stores;
    // Both again for the building `WatchBuilding` named alone, of this very
    // minute, so that a sale is seen when it is made.
    // REQ-348
    sim::EntityId openedBuilding;
    StoreCounts opened;
    // The couriers of each depot, by room id, who are not out on a delivery.
    std::shared_ptr<const std::map<std::uint64_t, std::int64_t>> idleCouriers;
    // The elevators through the minute after `tick`.
    // REQ-355
    std::shared_ptr<const LiftMotion> lifts;
};

// Runs a World on a SimulationThread. The world belongs to the worker while
// the thread runs; the render thread only sees published WorldFrames.
class SimulationHost {
public:
    // Real seconds per simulated minute at speed 1: real time.
    static constexpr double kSecondsPerMinute = 60.0;

    explicit SimulationHost(sim::World world);
    ~SimulationHost();
    SimulationHost(const SimulationHost&) = delete;
    SimulationHost& operator=(const SimulationHost&) = delete;
    SimulationHost(SimulationHost&&) = delete;
    SimulationHost& operator=(SimulationHost&&) = delete;

    // The city never changes after generation, so the renderer keeps a copy.
    [[nodiscard]] const sim::City& City() const noexcept { return city_; }
    // Seed the world was generated from; stable across saves.
    [[nodiscard]] std::uint64_t Seed() const noexcept { return seed_; }

    [[nodiscard]] static const RobotInfo* FindRobotInfo(const WorldFrame& frame,
                                                         sim::EntityId robot);
    // Robots sorted by id, for lookups into WorldFrame::robots.
    [[nodiscard]] static const RobotFrame* FindRobot(const WorldFrame& frame,
                                                     sim::EntityId robot);
    [[nodiscard]] static const RobotSocial* FindSocial(const WorldFrame& frame,
                                                       sim::EntityId robot);
    // A robot's or an organization's name.
    [[nodiscard]] static std::string AccountName(const WorldFrame& frame, sim::EntityId account);
    // The robot's latest events, newest last, as "Day 2 19:41  text".
    [[nodiscard]] std::vector<std::string> RecentEvents(sim::EntityId robot,
                                                        std::size_t count) const;

    // Call once a picture, from the thread that gives the commands below: it
    // asks for the next frame, and brings the current minute after a pause or a
    // change of speed. It never waits for the simulation.
    // REQ-275
    [[nodiscard]] std::shared_ptr<const WorldFrame> LatestFrame();
    // The room or robot whose goods the next frames carry; none for nobody's.
    // From the thread that reads the frames.
    void Watch(sim::EntityId place);
    // The box whose place's goods they carry; none for no box. REQ-357
    void WatchBox(const std::optional<BoxId>& box);
    // The building whose stores they count every minute; none for no building.
    void WatchBuilding(sim::EntityId building);
    // The part of `LatestFrame` that lets the city run on after a change of
    // speed: call it in its place while no pictures are drawn.
    void Settle();
    // Current simulation time in minutes, with a fractional part, for smooth
    // movement between steps; at most a minute past the frame last read.
    [[nodiscard]] double RenderTick() const;

    void SetPaused(bool paused);
    // What the player chose, whatever the worker is doing.
    [[nodiscard]] bool IsPaused() const;
    void RequestStep();
    // Runs the city as fast as it goes until something happens to the robot - it
    // sets off, arrives, begins or ends work, or has news of note - and stops in
    // that minute; then the city is paused or runs as before. `SetPaused`,
    // `Save` and `CancelSkip` end it early, and so do three days without an event.
    // REQ-351
    void SkipToNextEvent(sim::EntityId robot);
    void CancelSkip();
    [[nodiscard]] bool IsSkipping() const;
    // Simulated minutes per real second.
    // How many times faster than real time the city runs.
    void SetSpeed(double timeScale);
    [[nodiscard]] double Speed() const noexcept { return speed_; }

    // Saves the world between two steps; the simulation pauses for the
    // moment it takes, then continues as before.
    [[nodiscard]] std::expected<void, std::string> Save(
        const std::filesystem::path& path);

    // How many frames were made; only the tests ask.
    [[nodiscard]] std::uint64_t FramesMade() const noexcept { return framesMade_; }

    // Non-null once a simulation step has thrown.
    [[nodiscard]] std::exception_ptr Failure() const;

    // Stops the worker for good; the world can be saved afterwards.
    void Stop();

private:
    void Step();
    // Only with worldMutex_ held, but for the first frame. `fresh` copies also
    // what the frames of ten minutes share.
    void Publish(bool fresh);
    void ApplyPause();
    void Record(const sim::SimEvent& event);
    // Where a robot is in its day; a skip ends when it changes.
    struct RobotStage {
        sim::RobotActivity activity{};
        sim::EntityId location;
        sim::EntityId destination;
        friend bool operator==(const RobotStage&, const RobotStage&) = default;
    };
    // Nothing for a robot that is no more. With worldMutex_ held.
    [[nodiscard]] std::optional<RobotStage> StageOf(sim::EntityId robot) const;
    [[nodiscard]] bool SkipIsOver() const;

    // Held by the worker for each step and by whoever else reads the world or
    // publishes. That the worker reports a pause is not enough: a step queued
    // while paused runs under that same report.
    std::mutex worldMutex_;
    sim::World world_;
    sim::City city_;
    std::uint64_t seed_;
    sim::Tick baseTick_;
    double speed_{1.0};
    mutable std::mutex policyMutex_;
    PublishPolicy policy_;  // Guarded by policyMutex_.
    std::atomic<std::uint64_t> framesMade_{};
    std::atomic<std::uint64_t> watched_{};
    std::atomic<std::uint64_t> watchedBuilding_{};
    std::optional<BoxId> watchedBox_;  // Under policyMutex_; number 0.
    // The skip under way; but for the robot, guarded by worldMutex_.
    std::atomic<std::uint64_t> skipRobot_{};
    std::optional<RobotStage> skipFrom_;
    sim::Tick skipUntil_{};
    bool skipNews_{false};
    // Minute of the frame last read; only the reading thread uses it.
    sim::Tick shownTick_{};
    SnapshotBuffer<WorldFrame> frames_;
    // The ten minutes social_, economy_ and gangs_ were copied in.
    sim::Tick sharedPeriod_{};
    std::shared_ptr<const std::vector<RobotSocial>> social_;
    std::shared_ptr<const RobotDirectory> directory_;
    std::shared_ptr<const std::vector<NewcomerFrame>> expected_;
    std::uint64_t directoryVersion_{};
    std::shared_ptr<const EconomyFrame> economy_;
    std::shared_ptr<const std::vector<sim::DailyStats>> history_;
    std::shared_ptr<const std::vector<sim::Gang>> gangs_;
    std::shared_ptr<const std::map<std::uint64_t, sim::StockCounts>> warehouses_;
    std::shared_ptr<const std::map<std::uint64_t, sim::StockCounts>> stores_;
    std::shared_ptr<const std::map<std::uint64_t, std::int64_t>> idleCouriers_;
    std::shared_ptr<const std::vector<sim::ChronicleEntry>> chronicle_;
    // Size and newest tick of the chronicle chronicle_ was copied from: an
    // entry is appended only by a notable event, and the oldest leaves only
    // past kChronicleCap, so that pair changes exactly when the list does.
    std::size_t chronicleSize_{};
    sim::Tick chronicleLastTick_{};
    std::shared_ptr<const std::unordered_map<std::uint64_t, sim::EntityId>> owners_;
    sim::Tick economyDay_{};
    std::shared_ptr<const sim::City> cityFrame_;
    std::uint64_t cityVersion_{};
    std::shared_ptr<const std::vector<sim::Project>> projects_;
    // Day the projects projects_ was copied from: `ReviewConstruction` is the
    // only code that changes the list and it runs at midnight, so the list
    // changes exactly when the day does.
    sim::Tick projectsDay_{};
    // The steps of a robot's current walk, shared by the frames of that walk:
    // a route is written when the robot sets off, moves when its elevator has
    // come and is cleared when it arrives, so the steps are copied again only
    // where they differ. Nothing is read for a robot that is not walking, and
    // one entry per robot is all the table ever grows to.
    struct CachedRoute {
        std::shared_ptr<const std::vector<sim::RouteStep>> steps;
    };
    std::unordered_map<std::uint64_t, CachedRoute> routes_;
    // The worker's: the talks it is told of, and the copy its frames share.
    RobotTalkMap heard_;
    sim::Tick heardAt_{};
    std::shared_ptr<const RobotTalkMap> talks_;
    // Written by the worker in its event sink, read by the render thread.
    mutable std::mutex logMutex_;
    std::unordered_map<std::uint64_t, std::deque<std::string>> log_;
    // Declared last: joined before the world it steps is destroyed.
    std::unique_ptr<SimulationThread> thread_;
};

}  // namespace mechapunk
