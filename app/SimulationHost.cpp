#include "SimulationHost.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <functional>
#include <iterator>
#include <mutex>
#include <cstdint>
#include <exception>
#include <expected>
#include <filesystem>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <thread>
#include <utility>

#include "FixedStepClock.hpp"
#include "LiftRide.hpp"
#include "SimulationThread.hpp"
#include "mechapunk/sim/Save.hpp"
#include "mechapunk/sim/Wardrobe.hpp"

namespace mechapunk {

namespace {
// High enough that fast-forward is never limited by how often the worker
// wakes (Windows timers can oversleep by ~15 ms).
constexpr std::uint32_t kMaxStepsPerWake = 4000;
constexpr auto kPauseTimeout = std::chrono::seconds(2);
constexpr std::size_t kEventsPerRobot = 40;
// Minutes whose frames share one copy of bonds, memories, economy and gangs.
constexpr sim::Tick kSharedPeriod = 10;
// Real seconds a minute lasts at least for a frame that is behind to be seen.
constexpr double kLongMinuteSeconds = 0.1;
// The longest a skip looks for an event.
constexpr sim::Tick kLongestSkip = 3 * sim::kMinutesPerDay;

// Small talk and the nightly rent are no reason to stop a skip.
// REQ-351
bool EndsSkip(sim::EventKind kind) {
    return kind != sim::EventKind::Talked && kind != sim::EventKind::RentPaid;
}

// A leg of a delivery is walked on the clock, also after the shift's end.
// REQ-328
bool OnCourierShift(const sim::World& world, const sim::Robot& robot) {
    if (robot.activity != sim::RobotActivity::Working && !robot.patrol.IsValid()) {
        return false;
    }
    const auto job = world.Rooms().Find(robot.workspace);
    return job && job->room->kind == sim::RoomKind::CourierDepot;
}

// What the rooms of a building have in store, added to `counts`.
// REQ-329 REQ-334
void CountStores(sim::World& world, const sim::Building& building, StoreCounts& counts) {
    for (const sim::Room& room : building.rooms) {
        // A home's things are in its cupboards.
        if (room.kind == sim::RoomKind::Apartment || room.kind == sim::RoomKind::VacantStore) {
            continue;
        }
        const bool warehouse = sim::IsWarehouse(room);
        sim::StockCounts own{};
        sim::StockCounts& stock = warehouse ? counts.warehouses[building.id.value] : own;
        if (room.kind == sim::RoomKind::Customs) {
            stock = world.State().trade.customs;
        }
        for (const sim::Item& item : world.ItemsAt(room.id)) {
            stock.at(static_cast<std::size_t>(item.kind)) += item.count;
        }
        // The tools a room works with are in use, not in store.
        if (const auto tool = sim::ToolOf(room); tool && !warehouse) {
            std::int64_t& tools = stock.at(static_cast<std::size_t>(*tool));
            tools = std::max<std::int64_t>(0, tools - static_cast<std::int64_t>(room.capacity));
        }
        if (own != sim::StockCounts{}) {
            counts.rooms.emplace(room.id.value, own);
        }
    }
}

// The things a box's place has in store of its kind, as `CountStores` counts
// them: a room's, or those of all the rooms that store together in a building.
// What customs has from abroad is no item, only a count.
// REQ-357
std::vector<sim::Item> BoxedGoods(sim::World& world, const BoxId& box) {
    std::vector<sim::Item> goods;
    const auto add = [&](const sim::Room& room) {
        std::uint32_t inUse = !sim::IsWarehouse(room) && sim::ToolOf(room) == box.kind ? room.capacity : 0;
        for (const sim::Item& item : world.ItemsAt(room.id)) {
            if (item.kind != box.kind) {
                continue;
            }
            const std::uint32_t used = std::min(inUse, item.count);
            inUse -= used;
            if (item.count > used) {
                goods.push_back(item);
                goods.back().count = item.count - used;
            }
        }
    };
    if (const auto room = world.Rooms().Find(box.place)) {
        add(*room->room);
    } else if (const sim::Building* building = world.State().city.FindBuilding(box.place)) {
        for (const sim::Room& each : building->rooms) {
            if (SharesStore(each)) {
                add(each);
            }
        }
    }
    return goods;
}
}  // namespace

SimulationHost::SimulationHost(sim::World world)
    : world_(std::move(world)),
      city_(world_.State().city),
      seed_(world_.State().seed),
      baseTick_(world_.CurrentTick()) {
    // Runs on the worker inside World::Step, where reading the world is safe.
    world_.SetEventSink([this](const sim::SimEvent& event) { Record(event); });
    Publish(true);
    shownTick_ = baseTick_;
    thread_ = std::make_unique<SimulationThread>(
        FixedStepClockSettings{.stepSeconds = kSecondsPerMinute,
                               .maxStepsPerAdvance = kMaxStepsPerWake},
        [this](const SimulationStep&) { Step(); });
}

SimulationHost::~SimulationHost() { Stop(); }

const RobotInfo* SimulationHost::FindRobotInfo(const WorldFrame& frame,
                                               sim::EntityId robot) {
    if (frame.directory == nullptr) {
        return nullptr;
    }
    const auto found = frame.directory->find(robot.value);
    return found != frame.directory->end() ? &found->second : nullptr;
}

const RobotFrame* SimulationHost::FindRobot(const WorldFrame& frame,
                                            sim::EntityId robot) {
    const auto found = std::ranges::lower_bound(frame.robots, robot,
                                                std::less{}, &RobotFrame::id);
    return found != frame.robots.end() && found->id == robot ? &*found
                                                             : nullptr;
}

const RobotSocial* SimulationHost::FindSocial(const WorldFrame& frame,
                                             sim::EntityId robot) {
    const RobotFrame* found = FindRobot(frame, robot);
    if (found == nullptr || frame.social == nullptr) {
        return nullptr;
    }
    const auto index = static_cast<std::size_t>(found - frame.robots.data());
    return index < frame.social->size() ? &(*frame.social)[index] : nullptr;
}

std::vector<std::string> SimulationHost::RecentEvents(sim::EntityId robot,
                                                      std::size_t count) const {
    const std::scoped_lock lock(logMutex_);
    const auto found = log_.find(robot.value);
    if (found == log_.end()) {
        return {};
    }
    const std::deque<std::string>& events = found->second;
    const std::size_t first = events.size() > count ? events.size() - count : 0;
    return {events.begin() + static_cast<std::ptrdiff_t>(first), events.end()};
}

void SimulationHost::Record(const sim::SimEvent& event) {
    if (event.robot.IsValid() && event.robot.value == skipRobot_.load() && EndsSkip(event.kind)) {
        skipNews_ = true;
    }
    // REQ-365
    if (event.kind == sim::EventKind::Talked) {
        if (event.tick != heardAt_) {
            heard_.clear();
            heardAt_ = event.tick;
        }
        talks_.reset();
        heard_.insert_or_assign(event.robot.value, RobotTalk{.other = event.otherRobot.value,
                                                             .since = static_cast<double>(event.tick),
                                                             .first = !heard_.contains(event.otherRobot.value),
                                                             .well = event.change >= 0});
    }
    std::string text = world_.Describe(event);
    // The inspector already shows whose history this is.
    const std::string_view who = world_.NameOf(event.robot);
    if (const auto name = text.find(who); name != std::string::npos) {
        text.erase(name, who.size() + 1);
    }
    const std::scoped_lock lock(logMutex_);
    std::deque<std::string>& events = log_[event.robot.value];
    events.push_back(std::move(text));
    if (events.size() > kEventsPerRobot) {
        events.pop_front();
    }
}

// REQ-275
std::shared_ptr<const WorldFrame> SimulationHost::LatestFrame() {
    Settle();
    {
        const std::scoped_lock lock(policyMutex_);
        policy_.FrameRead();
    }
    const auto sample = frames_.SampleAt(0.0);
    if (!sample) {
        return nullptr;
    }
    shownTick_ = sample->current->value.tick;
    // Aliasing constructor: share ownership of the entry, point at its value.
    return {sample->current, &sample->current->value};
}

void SimulationHost::Watch(sim::EntityId place) {
    if (watched_.exchange(place.value) != place.value) {
        const std::scoped_lock lock(policyMutex_);
        policy_.PlaceChanged();
    }
}

void SimulationHost::WatchBuilding(sim::EntityId building) {
    if (watchedBuilding_.exchange(building.value) != building.value) {
        const std::scoped_lock lock(policyMutex_);
        policy_.PlaceChanged();
    }
}

void SimulationHost::WatchBox(const std::optional<BoxId>& box) {
    std::optional<BoxId> watched = box;
    if (watched) {
        watched->number = 0;
    }
    const std::scoped_lock lock(policyMutex_);
    if (watchedBox_ != watched) {
        watchedBox_ = watched;
        policy_.PlaceChanged();
    }
}

double SimulationHost::RenderTick() const {
    if (thread_ == nullptr) {
        return static_cast<double>(world_.CurrentTick());
    }
    const SimulationTiming timing = thread_->GetTiming();
    const double now =
        static_cast<double>(baseTick_) + (timing.estimatedSeconds / timing.stepSeconds);
    // Minutes may have passed that no frame was made of. A robot drawn beyond
    // the frame's own minute would go on where it has long turned.
    return std::min(now, static_cast<double>(shownTick_ + 1));
}

// REQ-275
void SimulationHost::Settle() {
    if (thread_ == nullptr) {
        return;
    }
    bool flush = false;
    bool catchUp = false;
    {
        const std::scoped_lock lock(policyMutex_);
        flush = policy_.FlushDue();
        catchUp = policy_.CatchUpDue(speed_ * kLongMinuteSeconds <= kSecondsPerMinute);
    }
    if (flush) {
        // The report trails the commands. The speed is given after the pause, so
        // a report with the new speed knows of the pause too.
        const SimulationTiming timing = thread_->GetTiming();
        flush = timing.paused && timing.timeScale == speed_;
    }
    if (!flush && !catchUp) {
        return;  // Looked at again with the next picture.
    }
    const std::unique_lock world(worldMutex_, std::try_to_lock);
    if (!world.owns_lock()) {
        return;
    }
    Publish(true);
    bool startSkip = false;
    {
        const std::scoped_lock lock(policyMutex_);
        if (flush) {
            policy_.Flushed();
            startSkip = policy_.StartSkip();
        } else {
            policy_.CaughtUp();
        }
    }
    ApplyPause();
    if (startSkip) {
        skipFrom_ = StageOf(sim::EntityId{skipRobot_.load()});
        skipUntil_ = world_.CurrentTick() + kLongestSkip;
        skipNews_ = false;
        thread_->RequestSingleStep();  // `Step` asks for the next one.
    }
}

// REQ-351
void SimulationHost::SkipToNextEvent(sim::EntityId robot) {
    if (thread_ == nullptr || !robot.IsValid() || IsSkipping()) {
        return;
    }
    skipRobot_ = robot.value;
    {
        const std::scoped_lock lock(policyMutex_);
        policy_.SkipRequested();
    }
    ApplyPause();  // `Settle` starts it once the worker stands still.
}

void SimulationHost::CancelSkip() {
    const std::scoped_lock lock(policyMutex_);
    policy_.EndSkip();  // `Settle` lets the city go on.
}

bool SimulationHost::IsSkipping() const {
    const std::scoped_lock lock(policyMutex_);
    return policy_.Skipping();
}

std::optional<SimulationHost::RobotStage> SimulationHost::StageOf(sim::EntityId robot) const {
    const sim::Robot* found = world_.FindRobot(robot);
    if (found == nullptr) {
        return std::nullopt;
    }
    return RobotStage{.activity = found->activity, .location = found->location, .destination = found->destination};
}

bool SimulationHost::SkipIsOver() const {
    const auto stage = StageOf(sim::EntityId{skipRobot_.load()});
    return skipNews_ || !stage || stage != skipFrom_ || world_.CurrentTick() >= skipUntil_;
}

void SimulationHost::ApplyPause() {
    bool hold = false;
    {
        const std::scoped_lock lock(policyMutex_);
        hold = policy_.HoldWorker();
    }
    thread_->SetPaused(hold);
}

void SimulationHost::SetPaused(bool paused) {
    if (thread_ != nullptr) {
        {
            const std::scoped_lock lock(policyMutex_);
            policy_.SetPaused(paused);
        }
        ApplyPause();
    }
}

bool SimulationHost::IsPaused() const {
    const std::scoped_lock lock(policyMutex_);
    return thread_ == nullptr || policy_.Paused();
}

void SimulationHost::RequestStep() {
    // Only for a player who paused: the worker would also take a step while it
    // is held for a flush.
    if (thread_ == nullptr || !IsPaused() || IsSkipping()) {
        return;
    }
    {
        const std::scoped_lock lock(policyMutex_);
        policy_.StepRequested();
    }
    thread_->RequestSingleStep();
}

void SimulationHost::SetSpeed(double timeScale) {
    if (timeScale == speed_ || !std::isfinite(timeScale) || timeScale < 0.0) {
        return;  // The worker ignores such speeds, too.
    }
    speed_ = timeScale;
    if (thread_ != nullptr) {
        {
            const std::scoped_lock lock(policyMutex_);
            policy_.SpeedChanged();
        }
        ApplyPause();  // First the pause, then the speed: see `Settle`.
        thread_->SetTimeScale(timeScale);
    }
}

std::expected<void, std::string> SimulationHost::Save(
    const std::filesystem::path& path) {
    if (thread_ == nullptr) {
        return sim::SaveWorldToFile(world_.State(), path);
    }
    // A skip's steps follow each other too closely to get the world between them.
    CancelSkip();
    thread_->SetPaused(true);
    // Once the worker reports the pause it takes no more minutes than were
    // already asked of it.
    const auto deadline = std::chrono::steady_clock::now() + kPauseTimeout;
    while (!thread_->GetTiming().paused) {
        if (thread_->GetFailure() != nullptr ||
            std::chrono::steady_clock::now() > deadline) {
            ApplyPause();
            return std::unexpected("The simulation did not pause for saving");
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    auto saved = [&] {
        const std::scoped_lock world(worldMutex_);
        return sim::SaveWorldToFile(world_.State(), path);
    }();
    ApplyPause();
    return saved;
}

std::exception_ptr SimulationHost::Failure() const {
    return thread_ != nullptr ? thread_->GetFailure() : nullptr;
}

void SimulationHost::Stop() {
    if (thread_ != nullptr) {
        thread_->Stop();
        thread_.reset();
    }
}

void SimulationHost::Step() {
    const std::scoped_lock world(worldMutex_);
    world_.Step();
    bool publish = false;
    bool stepped = false;  // The player looks at this very minute.
    bool skipOn = false;
    {
        const std::scoped_lock lock(policyMutex_);
        if (policy_.SkipRunning() && SkipIsOver()) {
            policy_.EndSkip();
        }
        skipOn = policy_.SkipRunning();
        publish = policy_.MinutePassed();
        stepped = policy_.Paused() && !skipOn;
    }
    if (publish) {
        Publish(stepped);
    }
    if (skipOn) {
        thread_->RequestSingleStep();
    }
}

// REQ-275
void SimulationHost::Publish(bool fresh) {
    WorldFrame frame;
    frame.tick = world_.CurrentTick();
    // Not "when the minute divides by ten": that minute may have had no frame.
    const bool copyShared = fresh || sharedPeriod_ != frame.tick / kSharedPeriod;
    sharedPeriod_ = frame.tick / kSharedPeriod;
    frame.rain = world_.State().weather.rain;
    frame.performance = world_.State().performance;
    frame.goodsAt = sim::EntityId{watched_.load()};
    if (frame.goodsAt.IsValid()) {
        frame.goods = world_.ItemsAt(frame.goodsAt);
        const std::vector<sim::Batch>& batches = world_.State().trade.batches;
        if (const auto batch = std::ranges::find(batches, frame.goodsAt, &sim::Batch::room); batch != batches.end()) {
            frame.batch = *batch;
        }
        // REQ-330
        if (const auto room = world_.Rooms().Find(frame.goodsAt); room && sim::IsWarehouse(*room->room)) {
            const std::vector<sim::WarehouseBooks>& books = world_.State().trade.warehouses;
            if (const auto own = std::ranges::find(books, room->building->id, &sim::WarehouseBooks::building); own != books.end()) {
                frame.warehouse = *own;
            }
        }
        // REQ-325
        std::ranges::copy_if(world_.State().trade.deliveries, std::back_inserter(frame.deliveries), [&](const sim::Delivery& each) {
            const sim::Robot* courier = world_.FindRobot(each.courier);
            return each.from == frame.goodsAt || each.to == frame.goodsAt || each.courier == frame.goodsAt ||
                   (courier != nullptr && courier->workspace == frame.goodsAt);
        });
    }
    {
        const std::scoped_lock lock(policyMutex_);
        frame.box = watchedBox_;
    }
    if (frame.box) {
        frame.boxed = BoxedGoods(world_, *frame.box);
    }
    frame.courierFee = world_.State().trade.courierFee;
    frame.customs = world_.State().trade.customs;
    frame.settings = world_.State().settings;
    if (copyShared) {
        auto social = std::make_shared<std::vector<RobotSocial>>();
        social->reserve(world_.State().robots.size());
        for (const sim::Robot& robot : world_.State().robots) {
            social->push_back({.bonds = robot.bonds, .memories = robot.memories});
        }
        social_ = std::move(social);
    }
    frame.social = social_;
    if (talks_ == nullptr) {
        talks_ = std::make_shared<const RobotTalkMap>(heard_);
    }
    frame.talks = talks_;
    if (directory_ == nullptr ||
        directoryVersion_ != world_.PopulationVersion()) {
        auto directory = std::make_shared<RobotDirectory>();
        for (const sim::Robot& robot : world_.State().robots) {
            directory->emplace(robot.id.value,
                               RobotInfo{.name = robot.name,
                                         .daysOff = robot.daysOff,
                                         .interests = robot.interests});
        }
        for (const sim::DepartedRobot& robot : world_.State().departed) {
            directory->emplace(robot.id.value,
                               RobotInfo{.name = robot.name, .departed = true});
        }
        // REQ-282: what is worn changes only with the population; a part
        // fitted later has the design of the one it replaces.
        for (const sim::Item& item : world_.State().items) {
            if (item.place != sim::ItemPlace::Worn) {
                continue;
            }
            const auto design = std::ranges::find(sim::Designs(), item.design,
                                                  &sim::Design::name);
            if (design != sim::Designs().end()) {
                (*directory)[item.where.value].worn.push_back(design->name);
            }
        }
        // REQ-310
        auto expected = std::make_shared<std::vector<NewcomerFrame>>();
        for (const sim::Newcomer& each : world_.State().expected) {
            expected->push_back({.id = each.robot.id, .day = each.day, .train = each.train, .car = each.car, .place = each.place});
            RobotInfo info{.name = each.robot.name, .daysOff = each.robot.daysOff, .interests = each.robot.interests};
            for (const sim::WornDesign& worn : sim::LookItems(world_.State().seed, each.robot.id)) {
                info.worn.push_back(worn.design);
            }
            directory->insert_or_assign(each.robot.id.value, std::move(info));
        }
        expected_ = std::move(expected);
        directory_ = std::move(directory);
        directoryVersion_ = world_.PopulationVersion();
    }
    frame.directory = directory_;
    frame.expected = expected_;
    if (copyShared) {
        const sim::WorldState& state = world_.State();
        const sim::Tick day = sim::StartOfDay(frame.tick);
        if (history_ == nullptr || economyDay_ != day) {
            history_ = std::make_shared<const std::vector<sim::DailyStats>>(state.history);
            auto owners = std::make_shared<std::unordered_map<std::uint64_t, sim::EntityId>>();
            for (const sim::Building& building : state.city.buildings) {
                for (const sim::Room& room : building.rooms) {
                    owners->emplace(room.id.value, room.owner);
                }
            }
            owners_ = std::move(owners);
            economyDay_ = day;
        }
        auto economy = std::make_shared<EconomyFrame>();
        economy->organizations = state.economy.organizations;
        economy->loans = state.economy.loans;
        economy->emissions = state.economy.emissions;
        economy->created = state.economy.created;
        economy->destroyed = state.economy.destroyed;
        economy->supplyMarket = state.economy.supplyMarket;
        economy->today = state.today;
        economy->history = history_;
        economy->kinds = KindRows(state.trade);
        economy->owners = owners_;
        economy_ = std::move(economy);
    }
    if (copyShared) {
        gangs_ = std::make_shared<const std::vector<sim::Gang>>(world_.State().gangs);
        // REQ-329
        StoreCounts counts;
        auto idle = std::make_shared<std::map<std::uint64_t, std::int64_t>>();
        for (const sim::Building& building : world_.State().city.buildings) {
            CountStores(world_, building, counts);
            for (const sim::Room& room : building.rooms) {
                if (room.kind == sim::RoomKind::CourierDepot) {
                    idle->emplace(room.id.value, 0);
                }
            }
        }
        std::set<std::uint64_t> out;
        for (const sim::Delivery& each : world_.State().trade.deliveries) {
            if (each.state != sim::DeliveryState::Waiting) {
                out.insert(each.courier.value);
            }
        }
        for (const sim::Robot& robot : world_.State().robots) {
            if (const auto depot = idle->find(robot.workspace.value); depot != idle->end() && !out.contains(robot.id.value)) {
                ++depot->second;
            }
        }
        warehouses_ = std::make_shared<const std::map<std::uint64_t, sim::StockCounts>>(std::move(counts.warehouses));
        stores_ = std::make_shared<const std::map<std::uint64_t, sim::StockCounts>>(std::move(counts.rooms));
        idleCouriers_ = std::move(idle);
    }
    if (const sim::EntityId open{watchedBuilding_.load()}; open.IsValid()) {
        if (const sim::Building* building = world_.State().city.FindBuilding(open)) {
            frame.openedBuilding = open;
            CountStores(world_, *building, frame.opened);
        }
    }
    frame.warehouses = warehouses_;
    frame.stores = stores_;
    frame.idleCouriers = idleCouriers_;
    frame.gangs = gangs_;
    // The chronicle grows by one entry per notable event and drops the oldest
    // past kChronicleCap, so its size or newest tick changes exactly when an
    // entry was added; copying it only then keeps minutes without an event
    // from recopying a list of up to 5000 entries.
    {
        const sim::WorldState& state = world_.State();
        const sim::Tick newest = state.chronicle.empty() ? sim::Tick{} : state.chronicle.back().tick;
        if (chronicle_ == nullptr || chronicleSize_ != state.chronicle.size() ||
            chronicleLastTick_ != newest) {
            chronicle_ =
                std::make_shared<const std::vector<sim::ChronicleEntry>>(state.chronicle);
            chronicleSize_ = state.chronicle.size();
            chronicleLastTick_ = newest;
        }
    }
    frame.chronicle = chronicle_;
    frame.economy = economy_;
    // A site starts, grows or finishes only at midnight, where
    // `ReviewConstruction` runs (World.cpp), so the projects are recopied at
    // the night's first minute and the frames of that night share one copy.
    if (projects_ == nullptr || projectsDay_ != sim::StartOfDay(frame.tick)) {
        projects_ = std::make_shared<const std::vector<sim::Project>>(world_.State().projects);
        projectsDay_ = sim::StartOfDay(frame.tick);
    }
    frame.projects = projects_;
    if (cityFrame_ == nullptr || cityVersion_ != world_.CityVersion()) {
        cityFrame_ = std::make_shared<const sim::City>(world_.State().city);
        cityVersion_ = world_.CityVersion();
    }
    frame.city = cityFrame_;
    frame.cityVersion = cityVersion_;
    frame.lifts = std::make_shared<const LiftMotion>(LiftMotion{.cars = world_.State().lifts, .rules = sim::RulesOf(world_.State().settings.nav)});
    frame.robots.reserve(world_.State().robots.size());
    for (const sim::Robot& robot : world_.State().robots) {
        RobotFrame robotFrame{.id = robot.id,
                              .activity = robot.activity,
                              .location = robot.location,
                              .destination = robot.destination,
                              .nextActionAt = robot.nextActionAt,
                              .shiftStartsAt = robot.shiftStartsAt,
                              .commuteAt = robot.commuteAt,
                              .needs = robot.needs,
                              .credits = robot.credits,
                              .rentOwed = robot.rentOwed,
                              .savings = robot.savings,
                              .bank = robot.bank,
                              .apartment = robot.apartment,
                              .workspace = robot.workspace,
                              .jobLevel = robot.jobLevel,
                              .performance = robot.performance,
                              .age = robot.age,
                              .wear = robot.wear,
                              .gangColor = 0,
                              .gang = robot.gang,
                              .arrests = robot.arrests,
                              .body = robot.body,
                              .held = robot.held,
                              .uniform = OnCourierShift(world_, robot)};
        switch (robot.activity) {
            case sim::RobotActivity::Resting:
                ++frame.resting;
                break;
            case sim::RobotActivity::Working:
                ++frame.working;
                break;
            case sim::RobotActivity::Visiting:
                ++frame.visiting;
                break;
            case sim::RobotActivity::Walking:
                ++frame.walking;
                break;
        }
        if (const auto walk = sim::World::WalkOf(robot)) {
            const auto from = world_.Rooms().Find(walk->from);
            const auto to = world_.Rooms().Find(walk->to);
            if (from && to) {
                robotFrame.from = from->building->id;
                robotFrame.to = to->building->id;
                robotFrame.departedAt = walk->departedAt;
                robotFrame.arrivesAt = walk->arrivesAt;
            }
        }
        // REQ-016
        // Look up gang colour for this robot.
        if (robot.gang.value != 0 && gangs_ != nullptr) {
            for (const sim::Gang& gang : *gangs_) {
                if (gang.id == robot.gang) {
                    robotFrame.gangColor = gang.color;
                    break;
                }
            }
        }
        // The steps of the walk, as the robot saved them when it set off (task
        // O, step O3a). They change only when its elevator has come, so the
        // frames between share one copy (step O3c1); a robot that is not walking has none.
        if (!robot.route.empty()) {
            auto& entry = routes_[robot.id.value];
            if (entry.steps == nullptr || *entry.steps != robot.route) {
                auto steps = std::make_shared<std::vector<sim::RouteStep>>(robot.route);
                entry = CachedRoute{.steps = std::move(steps)};
            }
            robotFrame.route = entry.steps;
        }
        frame.robots.push_back(robotFrame);
    }
    frames_.Publish(static_cast<double>(frame.tick), std::move(frame));
    ++framesMade_;
}


const sim::Organization* EconomyFrame::FindOrganization(sim::EntityId id) const {
    const auto found = std::ranges::lower_bound(organizations, id.value, {},
                                                [](const sim::Organization& each) { return each.id.value; });
    return found != organizations.end() && found->id == id ? &*found : nullptr;
}

const sim::Loan* EconomyFrame::LoanOf(sim::EntityId borrower) const {
    const auto found = std::ranges::find(loans, borrower, &sim::Loan::borrower);
    return found != loans.end() ? &*found : nullptr;
}

sim::EntityId EconomyFrame::OwnerOf(sim::EntityId room) const {
    if (owners == nullptr) {
        return {};
    }
    const auto found = owners->find(room.value);
    return found != owners->end() ? found->second : sim::EntityId{};
}

std::string SimulationHost::AccountName(const WorldFrame& frame, sim::EntityId account) {
    if (frame.economy != nullptr) {
        if (const sim::Organization* organization = frame.economy->FindOrganization(account)) {
            return organization->name;
        }
    }
    if (const RobotInfo* info = FindRobotInfo(frame, account)) {
        return info->name;
    }
    return account.IsValid() ? "someone gone" : "every robot";
}

}  // namespace mechapunk
