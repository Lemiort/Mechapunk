#pragma once

#include <array>
#include <cstdint>
#include <expected>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "mechapunk/sim/Body.hpp"
#include "mechapunk/sim/Careers.hpp"
#include "mechapunk/sim/Chronicle.hpp"
#include "mechapunk/sim/Construction.hpp"
#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Gangs.hpp"
#include "mechapunk/sim/Settings.hpp"
#include "mechapunk/sim/Ids.hpp"
#include "mechapunk/sim/Boarding.hpp"
#include "mechapunk/sim/Economy.hpp"
#include "mechapunk/sim/Elevators.hpp"
#include "mechapunk/sim/GameTime.hpp"
#include "mechapunk/sim/Ids.hpp"
#include "mechapunk/sim/Items.hpp"
#include "mechapunk/sim/Metro.hpp"
#include "mechapunk/sim/Newcomers.hpp"
#include "mechapunk/sim/Performance.hpp"
#include "mechapunk/sim/Random.hpp"
#include "mechapunk/sim/RideMemory.hpp"
#include "mechapunk/sim/Robot.hpp"
#include "mechapunk/sim/Route.hpp"
#include "mechapunk/sim/Social.hpp"
#include "mechapunk/sim/Trade.hpp"
#include "mechapunk/sim/Trip.hpp"
#include "mechapunk/sim/Venues.hpp"
#include "mechapunk/sim/Weather.hpp"

namespace mechapunk {
struct Lot;  // architect/BuildingPlan.hpp
}

namespace mechapunk::sim {

// A robot that was scrapped, kept while others still remember it.
struct DepartedRobot {
    EntityId id;
    std::string name;
    Tick scrappedAt{};
};

// Item ids start far above any entity id (task P, step P2c): the city's
// items get their own counter, `WorldState::itemIds`, so that stocking a
// city never shifts the ids of the entities allocated after it - building
// styles, floor plates and hands are read off entity ids, and a shifted id
// re-dresses the city and moves its story. 2^48 entities is far more than
// any city holds, so an item id can never meet an entity id.
inline constexpr std::uint64_t kItemIdsBase = 1ULL << 48;

// Everything that defines a running world. This is exactly what a save
// contains; caches such as routes and room lookups are rebuilt after
// loading. Robots are kept sorted by id.
struct WorldState {
    Tick tick{};
    std::uint64_t seed{};
    EntityIdAllocator ids;
    // The item ids, from their own counter at kItemIdsBase so they never
    // collide with entity ids and never shift them; saved with the world,
    // so a load keeps the counter (task P, step P2c).
    // REQ-108
    EntityIdAllocator itemIds{kItemIdsBase};
    Pcg32 random;
    City city;
    std::vector<Robot> robots;
    // REQ-309
    // On their way to the city, sorted by id.
    std::vector<Newcomer> expected;
    // REQ-312
    // The music on the square, while somebody plays.
    std::optional<Performance> performance;
    // Scrapped robots someone remembers, sorted by id.
    std::vector<DepartedRobot> departed;
    // REQ-007
    // Gangs, sorted by id.
    std::vector<Gang> gangs;
    Weather weather;
    // The knobs this city runs with (Settings.hpp), saved with it.
    SimSettings settings;
    Economy economy;
    // Counted since midnight.
    DayCounters today;
    // One entry per day, oldest first, at most kHistoryDays.
    std::vector<DailyStats> history;
    // REQ-019
    // The city's story: notable events, oldest first, at most kChronicleCap.
    std::vector<ChronicleEntry> chronicle;
    // Buildings under construction, sorted by building id.
    std::vector<Project> projects;
    // The city's items in rooms, in hands and on robots, sorted by id; one of
    // count 0 is gone and swept out at midnight.
    // REQ-105
    std::vector<Item> items;
    Trade trade;  // REQ-322
};

struct WorldParams {
    std::uint64_t seed{1};
    std::uint32_t robots{100};
    // The knobs of the simulation (Settings.hpp); the defaults are the game's.
    SimSettings settings{};
};

// A walk in progress, between two rooms.
struct Walk {
    EntityId from;
    EntityId to;
    Tick departedAt{};
    Tick arrivesAt{};
};

enum class EventKind : std::uint8_t {
    // room: left; otherRoom: heading to; minutes: the trip; metro and
    // stations when riding; credits: the fare paid.
    Departed,
    ClockedIn,       // room: workspace; minutes: late by.
    ShiftEnded,      // room: workspace; credits: wage earned.
    ArrivedAtVenue,  // room: venue; credits: price; minutes: planned stay.
    ArrivedHome,     // room: apartment.
    RentPaid,        // room: apartment; credits: paid.
    RentMissed,      // room: apartment; credits: now owed in total.
    // room: where; otherRobot: who with; topic; change: affinity, an
    // argument when negative. Each of the two robots gets one.
    Talked,
    // memory: what; otherRobot and room: who with and where, if anyone.
    Remembered,
    // The robot wore out and was scrapped; room: the apartment it left.
    Scrapped,
    // A newcomer moved to the city; room: its apartment.
    Arrived,
    // Rain started, changed or stopped; no robot. change: the rain now
    // (0 when dry); minutes: how long this spell lasts.
    WeatherChanged,
    // A robot borrowed; credits: how much.
    Borrowed,
    // A robot bought an apartment (room); credits: the price.
    BoughtProperty,
    // A robot sold an apartment (room); credits: what it got.
    SoldProperty,
    // A robot got a scrapped robot's things; otherRobot: whose.
    Inherited,
    // The central bank created money (credits > 0) or destroyed it; no
    // robot; account: whose account.
    MoneySupplyChanged,
    // A ground-floor unit (room) opened as a venue or workspace, or closed;
    // no robot; account: its owner.
    UnitOpened,
    UnitClosed,
    // A gang member robbed another robot; credits: what it took.
    Robbed,
    // An officer arrested a robber; room: the venue; otherRobot: victim.
    Arrested,
    // Members of rival gangs fought in a room; otherRobot: the opponent.
    Fought,
    // A robot joined a gang (room: its home); otherRobot: the friend who
    // invited it, if any.
    JoinedGang,
    // A robot left its gang or was forced out at 3 arrests.
    LeftGang,
    // A growing town (task K): City Hall opened a metro station; the entry's
    // credits is the station's index in `City::stations`.
    StationOpened,
    // A bank, or a corporation (industry, or the Metro Authority), was founded;
    // account: its id.
    BankFounded,
    CorporationFounded,
    // A gang formed; account: its id (a gang has no account: this only names it).
    GangFormed,
    // The owner redeveloped a habitat; account: the owner, it names no robot.
    Redevelopment,
    CorporationClosed,  // A venue firm wound up; account: its id (gone after).
};

// Something that happened during a step, for logs and observers. Events are
// not part of the saved state.
struct SimEvent {
    Tick tick{};
    EventKind kind{};
    EntityId robot;
    EntityId room;
    EntityId otherRoom;
    std::uint32_t minutes{};
    std::int64_t credits{};
    // Other robots already in the room on arrival.
    std::uint32_t others{};
    EntityId otherRobot;
    Interest topic{};
    std::int32_t change{};
    MemoryKind memory{};
    bool metro{false};
    std::uint32_t fromStation{};
    std::uint32_t viaStation{};
    std::uint32_t toStation{};
    EntityId account;
    EmissionReason emission{};
};

// Deterministic simulation of the city. The same WorldState always produces
// the same sequence of states and events, on every platform: all state is
// integral and randomness comes from the saved Pcg32.
//
// Each step is one game minute. Robots work fixed shifts; after work they
// weigh their needs, credits, walking time, opening hours and who is there
// to pick a venue or go home, and they head home in time to rest before the
// next shift. Robots sharing a venue or workspace talk, which makes friends
// and rivals over time.
class World {
public:
    using EventSink = std::function<void(const SimEvent&)>;

    // Minutes at home a robot keeps free before leaving for its next shift.
    static constexpr Tick kRestMinutes = 6 * kMinutesPerHour;
    // Every night ends at home by this minute of the day, 03:30.
    static constexpr Tick kBedtimeMinute = (3 * kMinutesPerHour) + 30;

    // Builds a new city and population from a seed.
    [[nodiscard]] static World Generate(const WorldParams& params);
    // Validates a loaded or hand-made state and rebuilds derived data.
    [[nodiscard]] static std::expected<World, std::string> FromState(
        WorldState state);
    // A hand-built world for staged tests (tests/Staged.hpp): city, robots
    // and gangs as given, the economy founded on them, commutes planned.
    [[nodiscard]] static std::expected<World, std::string> Staged(WorldState state);
    // The settings this world runs with: part of its state, so saved.
    [[nodiscard]] const SimSettings& Settings() const noexcept { return state_.settings; }
    void SetSettings(const SimSettings& settings) noexcept { state_.settings = settings; }

    // Derived lookups point into the state, so a World can be moved but not
    // copied.
    World(World&&) noexcept = default;
    World& operator=(World&&) noexcept = default;
    World(const World&) = delete;
    World& operator=(const World&) = delete;
    ~World() = default;

    [[nodiscard]] const WorldState& State() const noexcept { return state_; }
    [[nodiscard]] Tick CurrentTick() const noexcept { return state_.tick; }
    [[nodiscard]] const Robot* FindRobot(EntityId id) const noexcept;
    // Name of a living robot or a remembered scrapped one.
    [[nodiscard]] std::string_view NameOf(EntityId robot) const;
    // Changes whenever robots are scrapped, arrive, or are forgotten.
    [[nodiscard]] std::uint64_t PopulationVersion() const noexcept {
        return populationVersion_;
    }
    [[nodiscard]] const RoomIndex& Rooms() const noexcept { return rooms_; }
    [[nodiscard]] const Metro& GetMetro() const noexcept { return metro_; }
    // Changes whenever a room changes kind, so views of the city can update.
    [[nodiscard]] std::uint64_t CityVersion() const noexcept { return cityVersion_; }
    [[nodiscard]] const Organization* FindOrganization(EntityId id) const noexcept;
    // What somebody owes, or nothing.
    [[nodiscard]] const Loan* LoanOf(EntityId borrower) const noexcept;
    // Name of a robot, a remembered robot or an organization.
    [[nodiscard]] std::string_view AccountName(EntityId account) const;
    // Robots in a venue now, without those still on their way.
    [[nodiscard]] std::uint32_t GuestsIn(EntityId room) const;

    // The walk a robot is on; nothing unless it is walking.
    [[nodiscard]] static std::optional<Walk> WalkOf(const Robot& robot);
    // The fastest way between two rooms, on foot or by metro, with the stairs.
    [[nodiscard]] Trip PlanTrip(EntityId fromRoom, EntityId toRoom,
                                bool metroAllowed = true);
    [[nodiscard]] Trip PlanTrip(const RoomRef& from, const RoomRef& to, bool metroAllowed = true);
    // Minutes door to door between two rooms, the fastest way.
    [[nodiscard]] std::uint32_t TravelMinutes(EntityId fromRoom,
                                              EntityId toRoom);
    // The same for this robot's legs; strict: broken legs give kCannotTravel.
    [[nodiscard]] std::uint32_t TravelMinutesFor(const Robot& robot, EntityId fromRoom,
                                                 EntityId toRoom, bool strict = true);
    [[nodiscard]] std::uint32_t TravelMinutesFor(const Robot& robot, const RoomRef& from,
                                                 const RoomRef& to, bool strict = true);
    // The robot's trip as the steps it will take, by the metro if `PlanTrip`
    // found it worth taking; it may arrive later than that estimate. Places
    // in elevators and trains stay booked until `ReleaseRoute`.
    [[nodiscard]] std::vector<RouteStep> PlanRoute(const Robot& robot, EntityId fromRoom,
                                                   EntityId toRoom, bool metroAllowed = true,
                                                   const std::optional<RouteStep>& alight = {});

    void ReleaseRoute(const std::vector<RouteStep>& route);

    // The venue, or home, a robot with time off would go to; `within`, if
    // any: only these, in order of id. REQ-337
    [[nodiscard]] EntityId ChooseOuting(const Robot& robot, const std::vector<EntityId>& within,
                                        std::uint32_t whims, bool weighEveryVenue = false);

    // Receives every event produced by later steps.
    void SetEventSink(EventSink sink) { sink_ = std::move(sink); }

    // Advances the simulation by one minute.
    void Step();
    void RunFor(Tick minutes);

    // "Day 2 19:41  KX-417 Vera arrived at Neon Wok (noodle diner, Hab Block
    // 3), paid 10 cr, 4 others there"
    [[nodiscard]] std::string Describe(const SimEvent& event) const;
    // "Neon Wok (noodle diner, Hab Block 3)" or "Apartment 4-02, Hab Block 3"
    [[nodiscard]] std::string DescribeRoom(EntityId room) const;

    // The items in a room, or those a robot holds and wears.
    [[nodiscard]] std::vector<Item> ItemsAt(EntityId where);

private:
    friend class TradeRules;  // REQ-322
    explicit World(WorldState state);

    void UpdateNeeds();
    // What ten minutes in a place do for a visitor among `others`; on the
    // square less the harder it rains (SquareLife.cpp).
    [[nodiscard]] NeedEffects VisitEffects(RoomKind kind, const VenueRules& rules, std::uint32_t others) const;
    // Rain empties the square: its visitors go elsewhere within minutes.
    void LeaveSquareForRain();
    // Ends the music on the square when its time is up or the performer has
    // gone, and on a dry evening lets a visitor begin.
    // REQ-312
    void PlayMusic();
    // A listener leaving while the music plays may tip the performer.
    void TipPerformer(Robot& listener);
    void Act(Robot& robot);
    void Arrive(Robot& robot);
    // An officer at the station: out to a venue on the hour, or wait.
    void Patrol(Robot& robot, Tick shiftEnd);
    [[nodiscard]] Tick NextPatrolAt(const Robot& robot) const;
    void Decide(Robot& robot);
    // `alight`, if any, comes first: the way off an intercity train.
    void StartWalk(Robot& robot, EntityId destination, const std::optional<RouteStep>& alight = {});
    void ScheduleNextCommute(Robot& robot);
    [[nodiscard]] Tick LatestHomeTick(const Robot& robot);
    // Robots living in an apartment.
    [[nodiscard]] std::uint32_t ResidentsOf(EntityId apartment) const;
    void CountResidents();
    // Going to a venue as a guest, not to work there.
    [[nodiscard]] bool IsGuestTrip(const Robot& robot, EntityId destination) const;
    void CollectRent();
    // Metro, in Transit.cpp.
    void IndexStations();
    // After rooms were added, removed or changed kind.
    void IndexRooms();
    // The ends of a trip: of one room, and of all venues of a kind in the order
    // of `RoomsOfKind`, kept until rooms, stations or settings change;
    // `meters` lie between their corners.
    [[nodiscard]] TripEnd EndOf(const RoomRef& place);
    [[nodiscard]] const std::vector<TripEnd>& VenueEnds(RoomKind kind);
    [[nodiscard]] Trip PlanTrip(const TripEnd& from, const TripEnd& to, std::uint32_t meters,
                                bool metroAllowed = true);
    // No trip takes less on these legs. REQ-337
    [[nodiscard]] std::uint32_t LeastMinutes(const TripEnd& from, const TripEnd& to, std::uint32_t meters,
                                             const Legs& legs);
    [[nodiscard]] RoomRef KnownRoom(EntityId room) const;
    // Work and money, in Careers.cpp.
    [[nodiscard]] std::uint32_t WageOf(const Robot& robot) const;
    // Costs performance for turning up worn down or miserable.
    void ScoreArrivalAtWork(Robot& robot);
    // Scores the shift just worked; promotes or fires.
    void EndShift(Robot& robot);
    // At night: robots out of work may be hired.
    void ReviewClerks();
    void SpreadDaysOff();
    void ReviewJobs();
    // At night: evictions, and robots with savings moving to nicer places.
    void ReviewHomes();
    // Robots aging and wearing out, in LifeCycle.cpp.
    void AgeRobots();
    void Scrap(EntityId id);
    // Newcomers, in Newcomers.cpp: chosen at midnight, to replace scrapped
    // robots or as a growing town has room; they come when their train opens
    // its doors. What a city has to offer is looked up once a night.
    struct Offers;
    [[nodiscard]] Offers OffersTonight() const;
    void ExpectNewcomers(std::size_t replacements);
    void ExpectNewcomer(Offers& offers);
    void ExpectImmigrants(Offers& offers);
    void AdmitNewcomers();
    void Admit(Newcomer newcomer);
    // Those with a job kept in the room come without one.
    void DropKeptJobs(EntityId room);
    void ForgetDeparted();
    // Relationships, in Social.cpp.
    void Socialize();
    void Talk(Robot& first, Robot& second);
    void ChangeBond(Robot& robot, EntityId other, std::int32_t change);
    void UpdateBondLevel(Robot& robot, Bond& bond, EntityId room);
    void Remember(Robot& robot, MemoryKind kind, EntityId other, EntityId room);
    void FadeBonds();
    // Where its friends and rivals are out now.
    [[nodiscard]] std::vector<Company> CompanyOf(const Robot& robot) const;
    // Sets when a robot at home next acts: an outing on a free day, or
    // leaving for work.
    void PlanAtHome(Robot& robot);
    [[nodiscard]] static bool IsDayOff(const Robot& robot, Tick tick) noexcept;
    // First shift start after `after` that is not on a day off.
    [[nodiscard]] Tick NextShiftStart(const Robot& robot, Tick after) const;
    // Longest time the robot may need between leaving home and its shift.
    [[nodiscard]] Tick MaxCommuteLead(const Robot& robot);
    [[nodiscard]] std::int64_t RentOf(const Robot& robot) const;
    // The shift a robot works, at a workspace or a venue.
    [[nodiscard]] Shift ShiftOf(const Robot& robot) const;
    // Robots holding each job, by JobKey.
    [[nodiscard]] std::unordered_map<std::uint64_t, std::uint32_t> StaffCounts() const;
    // The event log and the saved story. Neither is const: the chronicle
    // lives in `state_`, so emitting an event can change saved state.
    void Emit(const SimEvent& event);
    // Keeps the event in `state_.chronicle` when it is notable (Chronicle.cpp
    // lists which kinds); `Emit` calls it for every event.
    void Chronicle(const SimEvent& event);
    // Gangs, in Gangs.cpp.
    void FoundGangs(Pcg32& random);
    void ReviewGangs();
    // Founds one more gang, on the edge habitat no gang holds, with a stance to
    // every gang there is (both ways), drawn from kGangStream and its index.
    void FoundGang();
    [[nodiscard]] EntityId FarthestFreeHabitat() const;  // GangFounding.cpp
    // On a gang outing: the venues within a walk of one turf, its gang's own
    // or a rival gang's, picked by lot. Empty means an ordinary outing over
    // the whole city; `Decide` only weighs these venues otherwise (B14b: rival
    // members have to meet to fight).
    [[nodiscard]] std::vector<EntityId> GangOuting(const Robot& robot);
    void HandleOfficerAffinity(Robot& first, Robot& second);
    // One definition of "this robot is an officer": its job room is a police
    // station. ReviewGangs keeps such robots out of any gang.
    [[nodiscard]] bool WorksInPoliceStation(const Robot& robot) const;
    // An officer standing its post right now: an officer working or walking a
    // patrol leg. Socialize's watched rooms and HandleOfficerAffinity both
    // ask this, so they cannot disagree about who counts as an officer - the
    // officer rule B4 asked for went dead because it also asked whether the
    // officer belonged to a gang, which ReviewGangs forbids.
    [[nodiscard]] bool OfficerOnShift(const Robot& robot) const;
    // Crime and gang interactions, in Gangs.cpp. `officerInRoom` maps a room
    // that holds an officer on shift to that officer's place in `state_.robots`
    // (the smaller id when several officers share a room); `Socialize` builds
    // it once per call so every pair can ask, instead of walking the whole
    // population for each pair (the check B7 asked for), and an arrest can
    // name the officer that made it (B15).
    void ConsiderCrime(Robot& first, Robot& second,
                       const std::map<std::uint64_t, std::size_t>& officerInRoom);
    // One arrest: the fine to City Hall, the rap sheet, the day's count, and
    // both memories of who took whom: `Arrested` on the robber naming the
    // officer, `ArrestedSomeone` on the officer naming the robber. Both ways
    // an officer takes someone go through this, so an arrest is one thing
    // written once.
    void Arrest(Robot& robber, Robot& officer);
    // B4's second officer rule: an officer on patrol meeting a member that
    // robbed in the last hour arrests it, wherever the robbery happened - the
    // robbery's own room is watched only about one hour in fifty, so matching
    // on the room left arrests at 4 in 40 days. `Socialize` calls this once
    // per watched room with the robots standing in it and the room's officer;
    // it walks them in id order and takes no random number, so the same room
    // always gives the same arrests by the same officer (rule 1: the same
    // state grows the same future everywhere).
    void PatrolArrests(const std::vector<std::size_t>& present,
                       std::size_t officerIndex);
    // The economy, in Founding.cpp, Money.cpp, Units.cpp, Property.cpp,
    // Settlement.cpp and EconomyStatistics.cpp (see docs/MODULES.md).
    // `founders`: generated cities hand venue rooms to robot founders.
    void FoundEconomy(std::uint64_t seed, bool founders);
    // Robots buy the shares of the organizations in `capital` (id, credits wanted):
    // each keeps back `keep` credits, or two fifths of what it has when `keep` is
    // negative. A `bank` short of its capital is lent the rest by `central`.
    void SellShares(const std::vector<std::pair<EntityId, std::int64_t>>& capital,
                    EntityId bank, EntityId central, std::int64_t keep = -1);
    // Founds a bank when robots outnumber `economy.robotsPerBank` to a bank.
    void ReviewBanks();
    // The industry corporation a new workplace belongs to: the first with room
    // for another workplace, or a new one founded for it (Corporations.cpp).
    [[nodiscard]] EntityId EmployerForNewWorkplace();
    void IndexEconomy();
    [[nodiscard]] Organization* MutableOrganization(EntityId id) noexcept;
    [[nodiscard]] Robot* MutableRobot(EntityId id) noexcept;
    [[nodiscard]] Room& MutableRoom(EntityId id);
    [[nodiscard]] std::int64_t& Balance(EntityId account);
    [[nodiscard]] Books* BooksOf(EntityId account);
    // Moves credits; the payer must have them.
    void Pay(EntityId from, EntityId to, std::int64_t amount);
    // A robot pays what it can of a bill, borrowing if it may; the rest
    // is added to what it owes. Returns what was paid.
    std::int64_t PayBill(Robot& robot, EntityId to, std::int64_t amount);
    // An organization pays, borrowing whatever it lacks.
    void PayOrBorrow(Organization& payer, EntityId to, std::int64_t amount);
    // A sale to a robot at a venue, the metro or similar: revenue for the
    // seller, part of which buys supplies from industry.
    void Sell(Robot& buyer, EntityId seller, std::int64_t price);
    void PaySupplies(Organization& buyer, std::int64_t revenue);
    // What a robot spends beyond the price on a visit.
    [[nodiscard]] std::int64_t LuxuryOf(const Robot& robot, std::int64_t price) const;
    // A shift's pay: the job level's wage at the employer's share of it,
    // before tax.
    [[nodiscard]] std::int64_t PayOf(const Robot& robot) const;
    // What a robot keeps of that once the wage tax is withheld.
    [[nodiscard]] std::int64_t NetPayOf(const Robot& robot) const;
    // At midnight: taxes on profits, support for robots out of work, and
    // public works with whatever City Hall has to spare.
    void RunCityHall();
    // At midnight: interest on savings, and the central bank's rate.
    void SetPolicyRate();
    // What a robot means to spend on outings in a day.
    [[nodiscard]] std::int64_t BudgetOf(const Robot& robot) const;
    void Lend(EntityId lender, EntityId borrower, std::int64_t amount);
    [[nodiscard]] bool MayBorrow(const Robot& robot, std::int64_t amount) const;
    void ChangeMoney(EntityId account, std::int64_t amount, EmissionReason reason);
    void PayWage(Robot& robot);
    // Takes up to `amount` of a robot's savings out of its bank.
    void Withdraw(Robot& robot, std::int64_t amount);
    // Parts and surgery bought at a clinic or the black market; the minutes
    // the visit takes at least.
    std::uint32_t TendBody(Robot& robot, const Room& venue);
    // Pocket money kept out of the bank.
    [[nodiscard]] std::int64_t PocketOf(const Robot& robot) const;
    [[nodiscard]] std::int64_t PriceOf(const Room& apartment) const;
    // Rent asked for an apartment now: its base rent at the market rent of
    // its class; dorm rents are set by the housing office.
    [[nodiscard]] std::int64_t RentFor(const Room& apartment) const;
    // The price a venue asks for a visit now.
    [[nodiscard]] std::int64_t PriceAt(const Room& venue) const;
    // At midnight: venues' prices follow how busy they were, and market
    // rents how many homes stand empty.
    void SetPrices();
    // At midnight: venues quiet for long close, and empty ground-floor
    // units open as the venues the city is short of, or as workspaces
    // while many robots are out of work.
    void ReviewUnits();
    void CloseUnit(Room& room);
    void OpenUnit(Room& room, RoomKind kind);
    struct VenueOwner {  // VenueFirms.cpp
        EntityId founder, firm;
        std::int64_t capital{};
    };
    // The capital of the units a firm opened tonight, its founder's included;
    // emptied every midnight, so it is no saved state.
    std::map<std::uint64_t, std::int64_t> promised_;
    // Courier companies, in CourierFirms.cpp: the fee and the depots' places
    // for tomorrow; how many depots the city lacks. REQ-325
    std::int64_t ReviewDepots(const std::unordered_set<std::uint64_t>& busy);
    [[nodiscard]] std::uint32_t DepotPlaces() const;
    [[nodiscard]] VenueOwner ChooseVenueOwner(const Room& room, RoomKind kind);
    EntityId FoundVenueFirm(EntityId founder, Room& room, std::int64_t capital);
    void WindUpVenueFirms();
    [[nodiscard]] bool RunsOwnVenue(const Robot& robot) const;
    // At midnight, after the units: a site going up pays its supplies and
    // raises a floor (Construction.cpp).
    void ReviewConstruction();
    // The nodes in the order construction tries them (ConstructionSites.cpp).
    [[nodiscard]] std::vector<std::size_t> NodesInOrder(BuildingKind kind) const;
    // Starts a habitat or workplace site on the node the search finds
    // (ConstructionSites.cpp).
    bool StartSite(BuildingKind kind, EntityId owner, std::uint32_t floors,
                   std::string_view prefix, ProjectReason reason,
                   std::optional<BuildingStyle> style = std::nullopt, const Lot* lot = nullptr);
    // The last night of a special building's site: its rooms (ConstructionVenues.cpp).
    void FinishSpecialSite(Building& building);
    // The Build sites of redevelopments whose demolition ended its nights: each
    // stands on the erased building's entrance node, not on a plot (task X,
    // step X7c1), on free land like any new site, keeping the erased
    // building's frontage when its lot fits the land without the old lot
    // (task X, step X5a; ConstructionSites.cpp).
    void StartRedevelopmentSites(const std::vector<Redevelopment>& redeveloped);
    // One floor of a site going up: the floor above those standing, read off
    // the architect's plan at the height the site will reach - a habitat's
    // homes and a workplace's workspaces alike (ConstructionFloors.cpp,
    // moved out of `ReviewConstruction` to make room, task X, step X5a).
    void RaiseFloor(Building& building, Project& project);
    // One night of a demolition whose building still stands: its venues
    // close, its residents move out, a gang's turf goes, the notice counts
    // down, and once the notice has run and the building holds nobody its
    // floors come down until the building is gone (ConstructionDemolition.cpp,
    // task S7b). No plot is inserted for any demolition (task X, step X7c1);
    // `redevelopNode`, when given, receives the entrance node a redevelopment's
    // erased building stood on (task S7c).
    void ReviewDemolition(Building& building, Project& project, bool& cityChanged,
                          NodeId* redevelopNode = nullptr);
    // The owner's rule (task S7c), after the new-site decisions: each night,
    // one habitat at most, the oldest first, goes down for a newer one while
    // homes are short (ConstructionRedevelopment.cpp).
    void ReviewRedevelopment(bool homesShortNow);
    // The workplace rule (task AI), the habitat rule's sibling on the wage bill.
    void ReviewWorkplaceRedevelopment(bool jobsShortNow);
    // Per market class (Studio up): its homes, and those nobody lives in or is
    // on the way to.
    struct MarketHomes {
        std::array<std::int64_t, 4> homes{};
        std::array<std::int64_t, 4> empty{};
    };
    [[nodiscard]] MarketHomes CountMarketHomes() const;
    // What a new habitat is asked to build, per market class (Studio up):
    // 10 + 90 x the share of that class's homes that are let, a class with no
    // homes asking 10 (HousingDemand.cpp).
    [[nodiscard]] std::array<std::uint16_t, 4> HomeDemand() const;
    // Adds a ring of streets around the grid when free plots run short.
    void ReviewStreets();
    bool LayStreetRing();  // Streets.cpp; false when it cannot grow.
    // Opens metro stations where buildings are out of reach of every station.
    void ReviewTransit();
    // Lays track to a station no line serves; whether it did (TransitGrowth.cpp).
    bool ConnectStation(std::uint32_t station);
    // Builds a step of the network plan if City Hall can pay for it; whether it did.
    bool BuildNetworkStep(const struct NetworkStep& step);
    // The metro, its station index and the city's version, after track changed.
    void RefreshTransit();
    // Founds the Metro Authority and a crew room for each line of a town's metro.
    void ReviewMetroAuthority();
    // At 03:00, when no train runs: a line left crowded all day gets a train.
    void ReviewTrains();
    [[nodiscard]] std::int64_t UpkeepOf(const Room& apartment) const;
    // Changes an apartment's owner for `price`, paid by the buyer.
    void Transfer(EntityId apartment, EntityId buyer, std::int64_t price);
    // Hands a scrapped robot's credits, apartments and shares on.
    void Bequeath(Robot& robot);
    // At midnight: the supply market, interest, repayments, wages and
    // dividends; then the day's statistics.
    void SettleEconomy();
    void TradeProperty();
    void RecordStatistics();
    [[nodiscard]] std::int64_t ReserveOf(const Organization& organization) const;

    WorldState state_;
    RoutePlanner routes_;
    RoomIndex rooms_;
    Metro metro_;
    // The places booked in the elevators: a cache of the saved routes.
    ElevatorBookings elevators_;
    // The places booked in train cars: a cache of the saved routes too.
    TrainBookings trains_;
    // Robots in or heading to each venue room, for capacity checks.
    std::unordered_map<std::uint64_t, std::uint32_t> reserved_;
    // Robots inside each venue room.
    std::unordered_map<std::uint64_t, std::uint32_t> guests_;
    std::uint64_t populationVersion_{};
    // For every street node, its nearest station and the walk there.
    std::vector<std::uint32_t> nearestStation_;
    std::vector<std::uint32_t> metersToStation_;
    // What planning a trip works out again and again.
    RideMemory rides_;
    std::unordered_map<RoomKind, std::vector<TripEnd>> venueEnds_;  // REQ-276
    NavSettings settingsOfEnds_;
    FloorTimes floorTimes_;
    // Robots living in each apartment.
    std::unordered_map<std::uint64_t, std::uint32_t> residents_;
    std::uint64_t cityVersion_{};
    StockIndex stock_;
    // The loan of each borrower, as an index into economy.loans.
    std::unordered_map<std::uint64_t, std::size_t> loanOf_;
    EntityId centralBank_;
    EntityId cityHall_;
    EntityId housing_;
    EntityId utilities_;
    EntityId transit_;
    EventSink sink_;
};

// The shift of a job: a workspace's building shift, or for venue staff
// the venue's shift the robot works.
[[nodiscard]] Shift JobShift(const RoomRef& job, EntityId robot) noexcept;
// A job and shift, as a key: a robot at a venue counts toward its shift.
[[nodiscard]] std::uint64_t JobKey(const Room& job, EntityId robot) noexcept;

// Checks references and invariants of a state; describes the first problem.
[[nodiscard]] std::expected<void, std::string> ValidateWorldState(
    const WorldState& state);
// The steps of the walks the robots are in, checked by `ValidateWorldState`
// after the guideway those steps name: `ValidateRoutes` (task O, step O3b).
[[nodiscard]] std::expected<void, std::string> ValidateRoutes(
    const WorldState& state);
// For tests and tools: sets a robot's credits, as if the central bank had
// created or destroyed the difference, so the money still adds up.
void SetCredits(WorldState& state, Robot& robot, std::int64_t credits);
// The money adds up, and every owner, bank and loan exists.
[[nodiscard]] std::expected<void, std::string> ValidateEconomy(const WorldState& state);

}  // namespace mechapunk::sim
