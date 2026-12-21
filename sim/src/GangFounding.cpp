// Gangs founded: the city's first gangs at generation (World::FoundGangs),
// one more as a growing town passes another robotsPerGang (World::FoundGang),
// and the turf a gang takes (World::FarthestFreeHabitat).

#include "mechapunk/sim/Gangs.hpp"
#include <algorithm>
#include <cstdint>
#include <set>
#include <string_view>
#include <utility>
#include <vector>
#include "mechapunk/sim/Body.hpp"
#include "mechapunk/sim/Random.hpp"
#include "mechapunk/sim/World.hpp"

namespace mechapunk::sim {
namespace {

constexpr std::size_t kGangNames = 12;

std::string_view kGangName[kGangNames] = {
    "Chrome Jackals",   "Rust Saints",        "Neon Vipers",
    "Silicon Reapers",  "Plasma Wolves",      "Carbon Kings",
    "Ferro Hawks",      "Oxidant Drifters",   "Voltage Syndicate",
    "Bio Wire",         "Synth Punks",        "Data Ghosts",
};

constexpr std::uint32_t kGangColor[kGangNames] = {
    0xFF1493, 0x00CED1, 0xADFF2F, 0xFF69B4, 0x7B68EE, 0xFFD700,
    0x9ACD32, 0xDAA520, 0xBA55DC, 0x00FA9A, 0xDC143C, 0x48D1CC,
};

}  // namespace

// REQ-008
void World::FoundGangs(Pcg32& random) {
    std::uint32_t numRobots = static_cast<std::uint32_t>(state_.robots.size());
    const auto minGangs = static_cast<std::uint32_t>(state_.settings.crime.minGangs);
    const auto maxGangs = static_cast<std::uint32_t>(state_.settings.crime.maxGangs);
    std::uint32_t numGangs = std::max(
        minGangs, std::min(maxGangs, numRobots / static_cast<std::uint32_t>(state_.settings.crime.robotsPerGang)));

    // Collect habitat buildings and find those nearest the city edge.
    std::vector<EntityId> habitatBuildings;
    std::int32_t minXNode = INT32_MAX, maxXNode = INT32_MIN;
    std::int32_t minZNode = INT32_MAX, maxZNode = INT32_MIN;

    auto findBuilding = [&](EntityId id) -> const Building* {
        for (const Building& b : state_.city.buildings) {
            if (b.id == id) return &b;
        }
        return nullptr;
    };

    // Compute bounding box of all nodes.
    for (const CityNode& node : state_.city.nodes) {
        minXNode = std::min(minXNode, node.x);
        maxXNode = std::max(maxXNode, node.x);
        minZNode = std::min(minZNode, node.z);
        maxZNode = std::max(maxZNode, node.z);
    }

    for (const Building& building : state_.city.buildings) {
        // A habitat with no homes is no turf: nobody would join its gang.
        if (building.kind != BuildingKind::Habitat || building.rooms.empty()) continue;
        habitatBuildings.push_back(building.id);
        const CityNode& node = state_.city.nodes[static_cast<std::size_t>(building.entrance.value)];
        minXNode = std::min(minXNode, node.x);
        maxXNode = std::max(maxXNode, node.x);
        minZNode = std::min(minZNode, node.z);
        maxZNode = std::max(maxZNode, node.z);
    }

    // Compute centroid and sort habitats by distance from center (farthest first).
    const std::int32_t cx = (minXNode + maxXNode) / 2;
    const std::int32_t cz = (minZNode + maxZNode) / 2;

    auto distSq = [&](EntityId buildingId) -> std::uint64_t {
        const Building* b = findBuilding(buildingId);
        if (!b) return 0;
        const CityNode& n = state_.city.nodes[static_cast<std::size_t>(b->entrance.value)];
        return static_cast<std::uint64_t>((n.x - cx) * (n.x - cx) + (n.z - cz) * (n.z - cz));
    };

    std::sort(habitatBuildings.begin(), habitatBuildings.end(), [&](EntityId a, EntityId b) {
        const std::uint64_t first = distSq(a);
        const std::uint64_t second = distSq(b);
        if (first != second) {
            return first > second;  // farthest first
        }
        // Two habitats the same distance from the middle: the smaller id
        // first. Distance alone leaves their order unspecified to std::sort,
        // which would leave which habitat a gang claims up to the machine
        // (rule 1: the same seed builds the same city everywhere).
        return a < b;
    });

    // Turfs: the farthest habitat first, then each the one farthest from the
    // turfs taken, so two gangs never share a corner (the first would win
    // every member).
    auto nodeOf = [&](EntityId buildingId) -> const CityNode& {
        return state_.city.nodes[static_cast<std::size_t>(findBuilding(buildingId)->entrance.value)];
    };
    std::vector<EntityId> turfs;
    while (turfs.size() < numGangs && turfs.size() < habitatBuildings.size()) {
        if (turfs.empty()) {
            turfs.push_back(habitatBuildings.front());
            continue;
        }
        EntityId best{};
        std::int64_t bestNearest = -1;
        for (const EntityId candidate : habitatBuildings) {
            if (std::ranges::contains(turfs, candidate)) continue;
            const CityNode& at = nodeOf(candidate);
            std::int64_t nearest = INT64_MAX;
            for (const EntityId turf : turfs) {
                const CityNode& other = nodeOf(turf);
                const std::int64_t dx = at.x - other.x;
                const std::int64_t dz = at.z - other.z;
                nearest = std::min(nearest, (dx * dx) + (dz * dz));
            }
            if (nearest > bestNearest) {
                bestNearest = nearest;
                best = candidate;
            }
        }
        turfs.push_back(best);
    }

    // Create gangs.
    state_.gangs.reserve(numGangs);
    for (std::uint32_t i = 0; i < numGangs; ++i) {
        Gang gang;
        gang.id = static_cast<EntityId>(state_.ids.Allocate());
        gang.name = kGangName[i % kGangNames];
        gang.color = kGangColor[i % kGangNames];
        if (i < turfs.size()) {
            gang.turf = turfs[static_cast<std::size_t>(i)];
        } else {
            gang.turf = EntityId{0};  // no turf if not enough habitats.
        }

        state_.gangs.push_back(std::move(gang));
    }

    // Assign symmetric relations between all pairs, store in a flat map.
    std::vector<Stance> stancePairs;
    for (std::size_t i = 0; i < state_.gangs.size(); ++i) {
        for (std::size_t j = static_cast<std::size_t>(i + 1); j < state_.gangs.size(); ++j) {
            Stance stance;

            // Force at least one rival pair.
            if (i == 0 && j == static_cast<std::size_t>(1)) {
                stance = Stance::Rival;
            } else {
                std::uint32_t roll = static_cast<std::uint32_t>(random.UniformInt(0, 99));
                if (roll < 25) {
                    stance = Stance::Friendly;
                } else if (roll < 70) {
                    stance = Stance::Neutral;
                } else {
                    stance = Stance::Rival;
                }
            }
            stancePairs.push_back(stance);
        }
    }

    // Build relations for each gang, looking up pair stances symmetrically.
    // Index of pair (i,j), i < j, of n gangs: unique across all pairs.
    auto findStanceIdx = [&](std::size_t i, std::size_t j) -> std::size_t {
        if (i > j) std::swap(i, j);
        const std::size_t n = state_.gangs.size();
        return i * (2 * n - i - 1) / 2 + (j - i - 1);
    };

    for (std::size_t i = 0; i < state_.gangs.size(); ++i) {
        Gang& gang = state_.gangs[static_cast<std::size_t>(i)];
        for (std::size_t j = 0; j < state_.gangs.size(); ++j) {
            if (j == i) continue;
            Stance stance = stancePairs[findStanceIdx(i, j)];
            GangRelation rel{EntityId{state_.gangs[static_cast<std::size_t>(j)].id.value}, stance};
            gang.relations.push_back(std::move(rel));
        }

        // Sort relations by gang id.
        std::sort(gang.relations.begin(), gang.relations.end(), [](const GangRelation& a, const GangRelation& b) {
            return a.gang.value < b.gang.value;
        });
    }
}

// The habitat farthest from every turf held (from the middle when none is
// held), the smaller id on a tie; none when no free habitat stands. A new
// gang's turf, and the next one of a gang whose turf came down.
EntityId World::FarthestFreeHabitat() const {

    std::int32_t minX = INT32_MAX, maxX = INT32_MIN, minZ = INT32_MAX, maxZ = INT32_MIN;
    for (const CityNode& node : state_.city.nodes) {
        minX = std::min(minX, node.x);
        maxX = std::max(maxX, node.x);
        minZ = std::min(minZ, node.z);
        maxZ = std::max(maxZ, node.z);
    }
    const std::int64_t centerX = (static_cast<std::int64_t>(minX) + maxX) / 2;
    const std::int64_t centerZ = (static_cast<std::int64_t>(minZ) + maxZ) / 2;
    std::int64_t farthest = -1;
    EntityId best{};
    for (const Building& building : state_.city.buildings) {
        if (building.kind != BuildingKind::Habitat || building.rooms.empty() ||
            std::ranges::any_of(state_.gangs, [&](const Gang& other) { return other.turf == building.id; })) {
            continue;
        }
        const CityNode& node = state_.city.nodes[static_cast<std::size_t>(building.entrance.value)];
        std::int64_t score = INT64_MAX;
        for (const Gang& other : state_.gangs) {
            if (!other.turf.value) continue;
            for (const Building& held : state_.city.buildings) {
                if (held.id != other.turf) continue;
                const CityNode& at = state_.city.nodes[static_cast<std::size_t>(held.entrance.value)];
                const std::int64_t dx = node.x - at.x;
                const std::int64_t dz = node.z - at.z;
                score = std::min(score, (dx * dx) + (dz * dz));
            }
        }
        if (score == INT64_MAX) {
            const std::int64_t dx = node.x - centerX;
            const std::int64_t dz = node.z - centerZ;
            score = (dx * dx) + (dz * dz);
        }
        if (score > farthest) {
            farthest = score;
            best = building.id;
        }
    }
    return best;
}

void World::FoundGang() {
    const std::size_t index = state_.gangs.size();
    Gang gang;
    gang.id = state_.ids.Allocate();
    // The first name (and its colour) no gang of the city goes by; a gang
    // that disbanded leaves its name free.
    std::size_t name = index % kGangNames;
    for (std::size_t offset = 0; offset != kGangNames; ++offset) {
        const std::size_t candidate = (index + offset) % kGangNames;
        if (std::ranges::none_of(state_.gangs, [&](const Gang& other) { return other.name == kGangName[candidate]; })) {
            name = candidate;
            break;
        }
    }
    gang.name = kGangName[name];
    gang.color = kGangColor[name];
    gang.turf = FarthestFreeHabitat();
    // A stance to every gang there is, written both ways so relations stay
    // symmetric; the second gang is always a rival of the first, as at founding.
    Pcg32 random = Pcg32::FromSeed(state_.seed, kGangStream + 1000 + index);
    for (Gang& other : state_.gangs) {
        Stance stance;
        if (index == 1) {
            stance = Stance::Rival;
        } else {
            const std::uint32_t roll = random.UniformInt(0, 99);
            stance = roll < 25 ? Stance::Friendly : (roll < 70 ? Stance::Neutral : Stance::Rival);
        }
        other.relations.push_back({gang.id, stance});
        gang.relations.push_back({other.id, stance});
    }
    const EntityId id = gang.id;
    state_.gangs.push_back(std::move(gang));
    Emit({.tick = state_.tick, .kind = EventKind::GangFormed, .account = id});
}

}  // namespace mechapunk::sim
