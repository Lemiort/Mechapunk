// A building's style: the styles each kind of building may have, and the
// hash of its own data that picks one. The style gives the shape of its
// floors - the plates the view draws (app/Plates.hpp); the rooms come off the
// architect's plan (task S5c). The streets, buildings and rooms of the city
// are in City.cpp.

#include "mechapunk/sim/City.hpp"

#include <array>
#include <cstdint>
#include <span>

namespace mechapunk::sim {

namespace {

// The styles a building may have, each with the floors it needs and the
// most it may have, and its weight in the pick: a skyscraper needs a tall
// building and is picked twice as often as any other style once it can be, so the middle of a big city grows a skyline; a shed stays low. A
// habitat is never a shed; a workplace never a pair of twin towers. The
// order is the order the styles are counted in below,
// so it is part of the style a given building gets.
// REQ-093
struct Massing {
    BuildingStyle style;
    std::uint32_t minFloors;
    std::uint32_t maxFloors{1000};
    std::uint32_t weight{1};
};
constexpr std::array<Massing, 7> kHabitatMassing{
    Massing{.style = BuildingStyle::Slab, .minFloors = 1},
    Massing{.style = BuildingStyle::Setback, .minFloors = 2},
    Massing{.style = BuildingStyle::Terraced, .minFloors = 3},
    Massing{.style = BuildingStyle::Gallery, .minFloors = 3, .maxFloors = 16},
    Massing{.style = BuildingStyle::PointTower, .minFloors = 8},
    Massing{.style = BuildingStyle::Skyscraper, .minFloors = 16, .weight = 3},
    Massing{.style = BuildingStyle::TwinTowers, .minFloors = 8},
};
constexpr std::array<Massing, 7> kWorkplaceMassing{
    Massing{.style = BuildingStyle::Slab, .minFloors = 1},
    Massing{.style = BuildingStyle::Setback, .minFloors = 2},
    Massing{.style = BuildingStyle::Terraced, .minFloors = 3},
    Massing{.style = BuildingStyle::Gallery, .minFloors = 2, .maxFloors = 16},
    Massing{.style = BuildingStyle::PointTower, .minFloors = 8},
    Massing{.style = BuildingStyle::Skyscraper, .minFloors = 16, .weight = 2},
    Massing{.style = BuildingStyle::Shed, .minFloors = 1, .maxFloors = 3},
};

// A hash of the three facts the style is read from, written out rather than
// taken from `std::hash`: the number must be the same on every machine, and
// it must spread the styles along a street instead of clumping them.
std::uint64_t StyleHash(BuildingKind kind, EntityId id,
                        std::uint32_t floors) noexcept {
    std::uint64_t hash = id.value;
    hash = (hash ^ static_cast<std::uint64_t>(floors) * 0x9e3779b97f4a7c15ull) *
           0xbf58476dca4e78bcull;
    hash = (hash ^ static_cast<std::uint64_t>(kind) * 0x94d049bb5042821bull) *
           0xc2ac530986619681ull;
    // Fold the mixed high bits down: the pick below reads the low bits, and
    // multiplying alone leaves those barely changed.
    hash ^= hash >> 33;
    hash ^= hash >> 11;
    return hash;
}

}  // namespace

std::string_view StyleName(BuildingStyle style) noexcept {
    switch (style) {
        case BuildingStyle::Slab: return "slab block";
        case BuildingStyle::Setback: return "setback block";
        case BuildingStyle::Terraced: return "terraced block";
        case BuildingStyle::Gallery: return "deck-access megablock";
        case BuildingStyle::PointTower: return "point tower";
        case BuildingStyle::Skyscraper: return "skyscraper";
        case BuildingStyle::TwinTowers: return "pair of twin towers";
        case BuildingStyle::Shed: return "sawtooth shed";
        case BuildingStyle::Mall: return "mall";
        case BuildingStyle::MiniMarket: return "mini-market";
        case BuildingStyle::PoliceStation: return "police station";
        case BuildingStyle::Hospital: return "hospital";
        case BuildingStyle::Warehouse: return "warehouse";
        case BuildingStyle::Factory: return "factory";
        case BuildingStyle::Cinema: return "cinema";
        case BuildingStyle::Theater: return "theater";
        case BuildingStyle::CityHall: return "city hall";
        case BuildingStyle::CentralStation: return "central station";
        case BuildingStyle::Square: return "square";
        case BuildingStyle::Dorm: return "dormitory";
    }
    return "block";
}

// REQ-036
// The style of a building, read off its id, its kind and its saved floor
// count. No random number is drawn, so a city's layout, its rooms and its
// story do not move when the styles are read, and one seed dresses the city
// the same way on every machine and after a save round trip.
BuildingStyle StyleOf(BuildingKind kind, EntityId id,
                      std::uint32_t floors) noexcept {
    const std::span<const Massing> allowed =
        kind == BuildingKind::Habitat ? std::span<const Massing>{kHabitatMassing}
                                      : std::span<const Massing>{kWorkplaceMassing};
    const auto fits = [floors](const Massing& massing) {
        return floors >= massing.minFloors && floors <= massing.maxFloors;
    };
    std::uint32_t room = 0;
    for (const Massing& massing : allowed) {
        room += fits(massing) ? massing.weight : 0;
    }
    // A slab starts at one floor, so every height from one to its most (a
    // thousand, the tallest any massing allows) has a style to pick from and
    // `room` is never zero. A building taller than all of them - a workplace
    // the height search raised past a thousand floors for a huge job count, a
    // habitat the central-floors setting lifts past it - fits no massing's
    // range: there is nothing to pick from, and it stands as a slab block,
    // the fallback below, rather than dividing by an empty room.
    if (room == 0) {
        return BuildingStyle::Slab;
    }
    std::uint32_t pick =
        static_cast<std::uint32_t>(StyleHash(kind, id, floors) % room);
    for (const Massing& massing : allowed) {
        if (!fits(massing)) {
            continue;
        }
        if (pick < massing.weight) {
            return massing.style;
        }
        pick -= massing.weight;
    }
    return BuildingStyle::Slab;
}

}  // namespace mechapunk::sim
