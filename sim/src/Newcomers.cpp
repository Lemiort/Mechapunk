// REQ-309
// Newcomers: chosen at midnight with a home and perhaps a job kept for them,
// given a seat on one of the day's intercity trains, and in the city from the
// minute it opens its doors, on their way home.
#include "mechapunk/sim/Newcomers.hpp"

#include <algorithm>
#include <bit>
#include <cstdint>
#include <format>
#include <functional>
#include <numeric>
#include <optional>
#include <string>
#include <tuple>
#include <set>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "CivicOffices.hpp"
#include "Names.hpp"
#include "Openings.hpp"
#include "TradeRules.hpp"
#include "WorldInternal.hpp"
#include "mechapunk/sim/Body.hpp"
#include "mechapunk/sim/Construction.hpp"
#include "mechapunk/sim/Intercity.hpp"
#include "mechapunk/sim/Venues.hpp"
#include "mechapunk/sim/Wardrobe.hpp"
#include "mechapunk/sim/World.hpp"

namespace mechapunk::sim {

std::unordered_set<std::uint64_t> HomesTaken(const WorldState& state) {
    std::unordered_set<std::uint64_t> homes;
    for (const Robot& robot : state.robots) {
        homes.insert(robot.apartment.value);
    }
    for (const Newcomer& newcomer : state.expected) {
        homes.insert(newcomer.robot.apartment.value);
    }
    return homes;
}

void SeatNewcomers(WorldState& state, Tick day) {
    const std::size_t trains = IntercityArrivals(state.settings.intercity).size();
    // The seats in the order they fill: a row in every car, then the next.
    std::vector<std::pair<std::uint32_t, std::uint32_t>> seats;
    for (std::uint32_t place = 0; place < std::ranges::max(kIntercitySeats); ++place) {
        for (std::uint32_t car = 0; car < kIntercitySeats.size(); ++car) {
            if (place < kIntercitySeats.at(car)) {
                seats.emplace_back(car, place);
            }
        }
    }
    if (trains == 0) {
        return;
    }
    // Those the day's trains have no seat for come the day after.
    for (std::size_t first = 0; first < state.expected.size(); ++day) {
        const std::size_t coming = std::min(state.expected.size() - first, trains * seats.size());
        std::size_t seat = 0;
        for (std::size_t index = 0; index < coming; ++index) {
            Newcomer& newcomer = state.expected[first + index];
            const std::size_t train = index * trains / coming;
            seat = index > 0 && state.expected[first + index - 1].train == train ? seat + 1 : 0;
            newcomer.day = day;
            newcomer.train = static_cast<std::uint32_t>(train);
            std::tie(newcomer.car, newcomer.place) = seats.at(seat);
        }
        first += coming;
    }
}

// The jobs, the homes and the banks of the city, kept in step as newcomers are
// given theirs.
struct World::Offers {
    Openings openings;
    std::vector<EntityId> dorms;
    std::vector<EntityId> homes;  // All others.
    std::vector<std::pair<EntityId, std::size_t>> banks;  // With their accounts.
};

World::Offers World::OffersTonight() const {
    Offers offers{.openings = Openings(state_, rooms_, StaffCounts())};
    const std::unordered_set<std::uint64_t> homes = HomesTaken(state_);
    // A home in a building a project is still raising is not free: its floors
    // are going up, so nobody moves in until the project is done (task D, step
    // D2c2).
    for (const RoomRef& apartment : rooms_.RoomsOfKind(RoomKind::Apartment)) {
        if (!homes.contains(apartment.room->id.value) &&
            !IsUnderConstruction(state_.projects, apartment.building->id)) {
            (apartment.room->apartmentClass == ApartmentClass::Dorm ? offers.dorms : offers.homes).push_back(apartment.room->id);
        }
    }
    std::unordered_map<std::uint64_t, std::size_t> accounts;
    for (const Robot& robot : state_.robots) {
        ++accounts[robot.bank.value];
    }
    for (const Newcomer& newcomer : state_.expected) {
        ++accounts[newcomer.robot.bank.value];
    }
    for (const Organization& organization : state_.economy.organizations) {
        if (organization.kind == OrganizationKind::Bank) {
            offers.banks.emplace_back(organization.id, accounts[organization.id.value]);
        }
    }
    return offers;
}

void World::ExpectNewcomer(Offers& offers) {
    // Newcomers start in a free dorm room if there is one.
    std::vector<EntityId>& freeHomes = offers.dorms.empty() ? offers.homes : offers.dorms;
    if (freeHomes.empty()) {
        return;  // Nowhere to live: nobody moves in.
    }

    Pcg32& random = state_.random;
    const auto pick = [&](const std::vector<EntityId>& from) {
        return from.at(random.UniformInt(0, static_cast<std::uint32_t>(from.size() - 1)));
    };
    const auto need = [&] {
        return static_cast<std::int32_t>(
            random.UniformInt(static_cast<std::int32_t>(state_.settings.population.minNewcomerNeed), static_cast<std::int32_t>(state_.settings.population.maxNewcomerNeed)));
    };
    Robot robot;
    robot.id = state_.ids.Allocate();
    robot.name = RandomRobotName(random);
    robot.apartment = pick(freeHomes);
    freeHomes.erase(std::ranges::find(freeHomes, robot.apartment));
    // REQ-274
    const OpenJobs& open = offers.openings.For(robot.id);
    robot.workspace = open.jobs.empty() ? EntityId{} : pick(open.jobs);
    // The draw above is made even when a crew room comes first, so the random
    // stream does not move.
    if (open.crewRoom.IsValid()) {
        robot.workspace = open.crewRoom;
    }
    if (robot.workspace.IsValid()) {
        offers.openings.Hire(robot.id, robot.workspace);
    }
    robot.commuteAt = kNoCommute;  // Planned once it is home.
    robot.punctualityMinutes = random.UniformInt(static_cast<std::uint32_t>(state_.settings.population.minPunctuality), static_cast<std::uint32_t>(state_.settings.population.maxPunctuality));
    robot.needs = {.charge = need(), .condition = need(), .social = need(), .fun = need()};
    std::int64_t savings = random.UniformInt(static_cast<std::uint32_t>(state_.settings.population.minNewcomerCredits), static_cast<std::uint32_t>(state_.settings.population.maxNewcomerCredits));
    // With the wealth spread on, some arrive rich: one more draw, made only then
    // so a city without it keeps its random stream.
    if (state_.settings.population.wealthSpread != 0 &&
        random.UniformInt(1, 100) <=
            static_cast<std::uint32_t>(state_.settings.population.richPercent)) {
        savings *= state_.settings.population.richMultiplier;
    }
    // A bank of its own, the way the first robots were given theirs.
    if (!offers.banks.empty()) {
        // The bank with fewest accounts, the lowest id among equals: no draw.
        auto bank = std::ranges::min_element(offers.banks, {}, &std::pair<EntityId, std::size_t>::second);
        if (state_.settings.economy.robotsPerBank == 0) {
            bank = offers.banks.begin() + random.UniformInt(0, static_cast<std::uint32_t>(offers.banks.size() - 1));
        }
        robot.bank = bank->first;
        ++bank->second;
    }
    const std::uint32_t firstDayOff = random.UniformInt(0, kDaysPerWeek - 1);
    robot.daysOff = static_cast<std::uint8_t>((1U << firstDayOff) |
                                              (1U << ((firstDayOff + 1) % kDaysPerWeek)));
    // No more interests than there are: a setting above that would never be
    // reached and the loop would never end.
    // REQ-101
    const int interests = static_cast<int>(std::min<std::int64_t>(
        state_.settings.population.newcomerInterests, kInterestCount));
    while (std::popcount(robot.interests) < interests) {
        robot.interests = static_cast<std::uint8_t>(
            robot.interests | (1U << random.UniformInt(0, kInterestCount - 1)));
    }
    robot.age = random.UniformInt(static_cast<std::uint32_t>(state_.settings.population.minNewcomerAge), static_cast<std::uint32_t>(state_.settings.population.maxNewcomerAge));
    robot.wear = WearAtAge(robot.age);
    // Its body parts are new; the hand it works with follows its id, like a
    // built robot's, so no random draw moves, and its age caps the head and
    // the torso (task L, step L1).
    robot.body.dominantHand =
        robot.id.value % 10 == 0 ? BodyPart::LeftHand : BodyPart::RightHand;
    CapBody(robot);
    state_.expected.push_back({.robot = std::move(robot), .credits = savings});
    ++populationVersion_;
}

// REQ-318
std::int64_t NewcomerRoom::Least() const noexcept {
    return std::max<std::int64_t>(0, std::min({beds, jobs, seats}));
}

NewcomerRoom RoomForNewcomers(const WorldState& state, const RoomIndex& rooms) {
    NewcomerRoom room;
    const std::unordered_set<std::uint64_t> homes = HomesTaken(state);
    for (const RoomRef& home : rooms.RoomsOfKind(RoomKind::Apartment)) {
        if (home.room->apartmentClass == ApartmentClass::Dorm && !homes.contains(home.room->id.value) &&
            !IsUnderConstruction(state.projects, home.building->id)) {
            ++room.beds;
        }
    }

    std::unordered_map<std::uint64_t, std::int64_t> staff;
    const auto count = [&](const Robot& robot) {
        if (robot.workspace.IsValid()) {
            ++staff[robot.workspace.value];
        } else {
            --room.jobs;
        }
    };
    std::ranges::for_each(state.robots, count);
    std::ranges::for_each(state.expected, count, &Newcomer::robot);
    const auto open = [&](const Room& place, std::uint32_t places) {
        room.jobs += std::max<std::int64_t>(0, static_cast<std::int64_t>(places) - staff[place.id.value]);
    };
    for (const Building& building : state.city.buildings) {
        const bool site = IsUnderConstruction(state.projects, building.id);
        for (const Room& place : building.rooms) {
            // City Hall has fewer clerks than desks: they are counted below. A
            // site has no work but its builders'.
            if (place.kind != RoomKind::CivicOffice && (!site || place.kind == RoomKind::SiteOffice)) {
                open(place, JobsAt(place));
            }
        }
    }
    for (const ClerkOffice& office : ClerkOffices(state.city, state.settings.civic, state.robots.size())) {
        open(*office.room, office.places);
    }

    const std::int64_t trains = std::ssize(IntercityArrivals(state.settings.intercity));
    room.seats = (trains * std::accumulate(kIntercitySeats.begin(), kIntercitySeats.end(), std::int64_t{0})) -
                 std::ssize(state.expected);
    return room;
}

void World::ExpectNewcomers(std::size_t replacements) {
    // REQ-274
    Offers offers = OffersTonight();
    for (std::size_t newcomer = 0; newcomer < replacements; ++newcomer) {
        ExpectNewcomer(offers);
    }
    // REQ-049
    // Immigrants come on top of the replacements, while there is room.
    if (state_.settings.population.immigration != 0) {
        ExpectImmigrants(offers);
    }
    // REQ-309
    SeatNewcomers(state_, DayNumber(state_.tick));
}

void World::ExpectImmigrants(Offers& offers) {
    for (std::int64_t left = RoomForNewcomers(state_, rooms_).Least(); left > 0; --left) {
        // A robot's shift follows from its id, so a full shift is passed over
        // with its id. A few times as many ids as shifts try them all.
        constexpr std::uint64_t kIdsToTry = 4ULL * Openings::kSlots;
        std::uint64_t passed = 0;
        while (passed < kIdsToTry && offers.openings.For(EntityId{state_.ids.next + passed}).jobs.empty()) {
            ++passed;
        }
        if (passed == kIdsToTry) {
            return;
        }
        for (; passed > 0; --passed) {
            static_cast<void>(state_.ids.Allocate());
        }
        ExpectNewcomer(offers);
    }
}

void World::DropKeptJobs(EntityId room) {
    for (Newcomer& newcomer : state_.expected) {
        if (newcomer.robot.workspace == room) {
            newcomer.robot.workspace = {};
        }
    }
}

void World::AdmitNewcomers() {
    if (state_.expected.empty()) {
        return;
    }
    const std::vector<std::uint32_t> arrivals = IntercityArrivals(state_.settings.intercity);
    const auto train = std::ranges::find(arrivals, MinuteOfDay(state_.tick));
    if (train == arrivals.end()) {
        return;
    }
    const auto here = [&, index = static_cast<std::uint32_t>(train - arrivals.begin())](const Newcomer& each) {
        return each.day == DayNumber(state_.tick) && each.train == index;
    };
    std::vector<Newcomer> aboard;
    std::ranges::copy_if(state_.expected, std::back_inserter(aboard), here);
    std::erase_if(state_.expected, here);
    for (Newcomer& newcomer : aboard) {
        Admit(std::move(newcomer));
    }
}

void World::Admit(Newcomer newcomer) {
    const Building& station = *state_.city.FindBuilding(state_.city.centre.value().station);
    const EntityId hall = station.rooms.front().id;
    const std::int64_t savings = newcomer.credits;
    newcomer.robot.location = hall;
    const auto after = std::ranges::lower_bound(state_.robots, newcomer.robot.id, std::less{}, &Robot::id);
    Robot& arrived = *state_.robots.insert(after, std::move(newcomer.robot));
    ++populationVersion_;
    CountResidents();
    // The kit of its new home: plates and cups by the `items` settings, as
    // `StockCity` stocks an apartment's, plain and without a draw, owned by
    // the room's owner (task P, step P2c). The item ids come after every
    // item's already in the city, so `items` stays sorted.
    // REQ-107
    const std::size_t itemsBefore = state_.items.size();
    if (const auto apartment = rooms_.Find(arrived.apartment)) {
        const ItemSettings& cfg = state_.settings.items;
        const std::uint64_t sleepers = Sleeps(apartment->room->apartmentClass);
        const auto addKit = [&](ItemKind kind, std::uint64_t count) {
            if (count == 0) {
                return;
            }
            Item item;
            item.id = state_.itemIds.Allocate();
            item.kind = kind;
            item.material = RulesOf(kind).materials[0];
            item.quality = Quality::Plain;
            item.count = static_cast<std::uint32_t>(count);
            item.condition = 1000;
            item.owner = apartment->room->owner;
            item.place = ItemPlace::Room;
            item.where = arrived.apartment;
            state_.items.push_back(std::move(item));
        };
        addKit(ItemKind::Plate, static_cast<std::uint64_t>(cfg.homePlates) * sleepers);
        addKit(ItemKind::Cup, static_cast<std::uint64_t>(cfg.homeCups) * sleepers);
    }
    DressRobot(state_, arrived.id);  // REQ-279
    TradeRules(*this).CountBrought(itemsBefore);  // REQ-322
    ++state_.today.arrivals;
    // It brings its savings from outside: new money in the city.
    ChangeMoney(arrived.id, savings, EmissionReason::NewcomerSavings);
    Emit({.tick = state_.tick,
          .kind = EventKind::Arrived,
          .robot = arrived.id,
          .room = arrived.apartment});
    Remember(arrived, MemoryKind::ArrivedInCity, {}, arrived.apartment);
    const double legs = static_cast<double>(WalkFactorPercent(arrived.body, state_.settings.body)) / 100.0;
    const auto now = static_cast<double>(state_.tick);
    RouteStep alight{.kind = StepKind::Alight,
                     .starts = now,
                     .ends = now + kIntercityDoorMinutes + (static_cast<double>(AlightMeters(newcomer.car, newcomer.place)) / kWalkingMetersPerMinute * legs)};
    alight.building = station.id;
    alight.room = hall;
    alight.platform = newcomer.train % 2;
    alight.car = newcomer.car;
    alight.place = newcomer.place;
    alight.alightDoor = IntercityDoorOf(newcomer.car, newcomer.place);
    StartWalk(arrived, arrived.apartment, alight);
}

std::expected<void, std::string> ValidateNewcomers(const WorldState& state) {
    const auto fail = [](const Newcomer& newcomer, const char* why) {
        return std::unexpected(std::format("Newcomer '{}' {}", newcomer.robot.name, why));
    };
    if (state.expected.empty()) {
        return {};
    }
    const RoomIndex rooms(state.city);
    std::unordered_set<std::uint64_t> homes;
    std::unordered_map<std::uint64_t, std::uint32_t> staff;
    std::unordered_set<std::uint64_t> known;
    for (const Robot& robot : state.robots) {
        homes.insert(robot.apartment.value);
        ++staff[robot.workspace.value];
        known.insert(robot.id.value);
    }
    for (const DepartedRobot& robot : state.departed) {
        known.insert(robot.id.value);
    }
    if (!state.city.centre) {
        return fail(state.expected.front(), "has no station to come to");
    }
    std::set<std::tuple<Tick, std::uint32_t, std::uint32_t, std::uint32_t>> seats;
    EntityId previous;
    for (const Newcomer& newcomer : state.expected) {
        const Robot& robot = newcomer.robot;
        if (robot.id <= previous || robot.id.value >= state.ids.next || known.contains(robot.id.value) ||
            rooms.Find(robot.id) || state.city.FindBuilding(robot.id) != nullptr) {
            return fail(newcomer, "has an invalid, repeated or out-of-order id");
        }
        previous = robot.id;
        const auto home = rooms.Find(robot.apartment);
        if (!home || home->room->kind != RoomKind::Apartment || !homes.insert(robot.apartment.value).second) {
            return fail(newcomer, "has no free home");
        }
        const auto job = rooms.Find(robot.workspace);
        if (robot.workspace.IsValid() && (!job || ++staff[robot.workspace.value] > JobsAt(*job->room))) {
            return fail(newcomer, "has a job nobody can give it");
        }
        if (auto fit = ValidateRobotItself(robot); !fit) {
            return fit;
        }
        if (robot.activity != RobotActivity::Resting || robot.gang.IsValid() || !robot.route.empty() || !robot.held.empty() ||
            !robot.bonds.empty() || !robot.memories.empty()) {
            return fail(newcomer, "has a life in the city before it is there");
        }
        const auto bank = std::ranges::find(state.economy.organizations, robot.bank, &Organization::id);
        if (robot.bank.IsValid() &&
            (bank == state.economy.organizations.end() || bank->kind != OrganizationKind::Bank)) {
            return fail(newcomer, "has a bank that is none");
        }
        if (newcomer.credits < 0 || robot.credits != 0 || robot.savings != 0) {
            return fail(newcomer, "has money of the city before it is there");
        }
        if (newcomer.day < DayNumber(state.tick) || newcomer.car >= kIntercitySeats.size() ||
            newcomer.place >= kIntercitySeats.at(newcomer.car) ||
            !seats.emplace(newcomer.day, newcomer.train, newcomer.car, newcomer.place).second) {
            return fail(newcomer, "has no seat of its own on a train to come");
        }
    }
    return {};
}

}  // namespace mechapunk::sim
