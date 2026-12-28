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
#include <limits>
#include <optional>
#include <string>
#include <tuple>
#include <set>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "Names.hpp"
#include "Openings.hpp"
#include "WorldInternal.hpp"
#include "mechapunk/sim/Body.hpp"
#include "mechapunk/sim/Construction.hpp"
#include "mechapunk/sim/Intercity.hpp"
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

void World::ExpectNewcomer() {
    const std::unordered_set<std::uint64_t> homes = HomesTaken(state_);
    // Newcomers start in a free dorm room if there is one. A home in a
    // building a project is still raising is not free: its floors are going
    // up, so nobody moves in until the project is done (task D, step D2c2).
    std::vector<EntityId> freeHomes;
    std::vector<EntityId> freeDorms;
    for (const RoomRef& apartment : rooms_.RoomsOfKind(RoomKind::Apartment)) {
        if (!homes.contains(apartment.room->id.value) &&
            !IsUnderConstruction(state_.projects, apartment.building->id)) {
            freeHomes.push_back(apartment.room->id);
            if (apartment.room->apartmentClass == ApartmentClass::Dorm) {
                freeDorms.push_back(apartment.room->id);
            }
        }
    }
    if (!freeDorms.empty()) {
        freeHomes = std::move(freeDorms);
    }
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
    // REQ-274
    const OpenJobs open = FindOpenJobs(state_, rooms_, robot.id, StaffCounts());
    robot.workspace = open.jobs.empty() ? EntityId{} : pick(open.jobs);
    // The draw above is made even when a crew room comes first, so the random
    // stream does not move.
    if (open.crewRoom.IsValid()) {
        robot.workspace = open.crewRoom;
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
    std::vector<EntityId> banks;
    for (const Organization& organization : state_.economy.organizations) {
        if (organization.kind == OrganizationKind::Bank) {
            banks.push_back(organization.id);
        }
    }
    if (!banks.empty() && state_.settings.economy.robotsPerBank != 0) {
        // The bank with fewest accounts, the lowest id among equals: no draw.
        std::size_t fewest = std::numeric_limits<std::size_t>::max();
        for (const EntityId bank : banks) {
            const auto accounts = static_cast<std::size_t>(
                std::ranges::count(state_.robots, bank, &Robot::bank) +
                std::ranges::count(state_.expected, bank, [](const Newcomer& each) { return each.robot.bank; }));
            if (accounts < fewest) {
                fewest = accounts;
                robot.bank = bank;
            }
        }
    } else if (!banks.empty()) {
        robot.bank = pick(banks);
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
