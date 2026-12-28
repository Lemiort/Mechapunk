// The rooms of an office floor: corridors, private offices, team bays, meeting
// rooms, kitchens and toilets, every one with a way out, and a seat for every
// job the floor holds.
// REQ-317

#include <algorithm>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

#include <gtest/gtest.h>

#include "BuildingKit.hpp"
#include "LabInterior.hpp"
#include "PlanDetours.hpp"
#include "PlanWays.hpp"
#include "mechapunk/sim/architect/LabPlan.hpp"
#include "mechapunk/sim/architect/PlanRooms.hpp"

namespace {

using mechapunk::KitParams;
using mechapunk::KitPiece;
using mechapunk::LabFloorPlan;
using mechapunk::LabRect;
using mechapunk::LabRoomKind;
using mechapunk::LabStyle;
using mechapunk::LabUnit;

constexpr std::uint32_t kDeskArea = 8;

std::vector<KitParams> Offices() {
    std::vector<KitParams> all;
    for (const LabStyle style : {LabStyle::OfficeTower, LabStyle::Skyscraper, LabStyle::PoliceStation, LabStyle::CityHall, LabStyle::PointTower,
                                 LabStyle::Shed, LabStyle::Factory, LabStyle::Warehouse}) {
        const auto& rules = mechapunk::RulesOf(style);
        for (const int pick : {0, 1, 2}) {
            KitParams p = mechapunk::DefaultsOf(style);
            p.lotWidth = pick == 0 ? rules.minWidth : pick == 1 ? p.lotWidth : rules.maxWidth;
            p.lotDepth = pick == 0 ? rules.minDepth : pick == 1 ? p.lotDepth : rules.maxDepth;
            p.floors = pick == 0 ? rules.minFloors : pick == 1 ? p.floors : std::min(rules.maxFloors, 40U);
            all.push_back(mechapunk::Clamped(p));
        }
    }
    // Stepped towers of many shapes.
    for (const LabStyle style : {LabStyle::OfficeTower, LabStyle::Skyscraper}) {
        const auto add = [&](int width, int depth, std::uint32_t floors, std::uint64_t seed) {
            KitParams p = mechapunk::DefaultsOf(style);
            p.lotWidth = width;
            p.lotDepth = depth;
            p.floors = floors;
            p.seed = seed;
            all.push_back(mechapunk::Clamped(p));
        };
        add(45, 25, 20, 4821);
        add(40, 37, 9, 951);
        add(31, 64, 35, 331);
        for (std::uint64_t seed = 2; seed < 14; ++seed) {
            add(26 + static_cast<int>((seed * 7) % 35), 22 + static_cast<int>((seed * 11) % 39), 8 + static_cast<std::uint32_t>(seed * 2), seed);
        }
    }
    return all;
}

std::string Name(const KitParams& p, const LabFloorPlan& plan, std::size_t unit) {
    return std::string(mechapunk::RulesOf(p.style).name) + " " + std::to_string(p.lotWidth) + "x" + std::to_string(p.lotDepth) + " seed " + std::to_string(p.seed) + " floor " +
           std::to_string(plan.floor) + " unit " + std::to_string(unit);
}

bool Cut(const LabUnit& unit) { return unit.block.Width() > 0.0F; }

template <typename Do>
void EachCutZone(Do run) {
    for (const KitParams& p : Offices()) {
        const auto interior = mechapunk::PlanInterior(p);
        for (const LabFloorPlan& plan : interior.floors) {
            for (std::size_t unit = 0; unit < plan.units.size(); ++unit) {
                if (Cut(plan.units[unit])) {
                    run(p, plan, plan.units[unit], Name(p, plan, unit));
                }
            }
        }
    }
}

}  // namespace

TEST(OfficeFloors, AnOfficeBuildingHasEveryKindOfRoom) {
    for (const LabStyle style : {LabStyle::OfficeTower, LabStyle::Skyscraper, LabStyle::CityHall}) {
        const KitParams p = mechapunk::Clamped(mechapunk::DefaultsOf(style));
        std::map<LabRoomKind, int> kinds;
        float cut = 0.0F;
        float all = 0.0F;
        for (const LabFloorPlan& plan : mechapunk::PlanInterior(p).floors) {
            for (const LabUnit& unit : plan.units) {
                if (unit.kind != mechapunk::LabSpace::Office || plan.floor == 0) {
                    continue;
                }
                const float area = unit.rect.Width() * unit.rect.Depth();
                all += area;
                cut += Cut(unit) ? area : 0.0F;
                for (const auto& room : unit.rooms) {
                    ++kinds[room.kind];
                }
            }
        }
        const char* name = mechapunk::RulesOf(style).name;
        for (const LabRoomKind kind : {LabRoomKind::Hall, LabRoomKind::TeamBay, LabRoomKind::Cabinet, LabRoomKind::MeetingRoom, LabRoomKind::Pantry,
                                       LabRoomKind::Toilets}) {
            EXPECT_GT(kinds[kind], 0) << name << " " << mechapunk::LabRoomName(kind);
        }
        EXPECT_GT(cut, all * 0.8F) << name << " " << cut << " of " << all;
    }
}

TEST(OfficeFloors, RoomsStandApartInsideTheirBlock) {
    EachCutZone([](const KitParams&, const LabFloorPlan&, const LabUnit& unit, const std::string& name) {
        for (std::size_t a = 0; a < unit.rooms.size(); ++a) {
            const auto& one = unit.rooms[a];
            EXPECT_GE(unit.rect.x0 + one.local.x0, unit.block.x0 - 0.01F) << name;
            EXPECT_LE(unit.rect.x0 + one.local.x1, unit.block.x1 + 0.01F) << name;
            EXPECT_GE(unit.rect.z0 + one.local.z0, unit.block.z0 - 0.01F) << name;
            EXPECT_LE(unit.rect.z0 + one.local.z1, unit.block.z1 + 0.01F) << name;
            for (std::size_t b = a + 1; b < unit.rooms.size(); ++b) {
                const auto& other = unit.rooms[b];
                if (one.kind == LabRoomKind::Hall && other.kind == LabRoomKind::Hall) {
                    continue;  // A link crosses the corridors.
                }
                const float x = std::min(one.local.x1, other.local.x1) - std::max(one.local.x0, other.local.x0);
                const float z = std::min(one.local.z1, other.local.z1) - std::max(one.local.z0, other.local.z0);
                EXPECT_LT(std::min(x, z), 0.02F) << name << " " << mechapunk::LabRoomName(one.kind) << " and " << mechapunk::LabRoomName(other.kind);
            }
        }
    });
}

// From the middle of every room its doors lead to the open floor, through no wall.
TEST(OfficeFloors, EveryRoomHasAWayOut) {
    int ways = 0;
    EachCutZone([&](const KitParams&, const LabFloorPlan&, const LabUnit& unit, const std::string& name) {
        for (const auto& room : unit.rooms) {
            glm::vec3 at{unit.rect.x0 + ((room.local.x0 + room.local.x1) * 0.5F), 0.0F, unit.rect.z0 + ((room.local.z0 + room.local.z1) * 0.5F)};
            const auto stops = mechapunk::StopsThroughOffices(at, unit, at);
            ASSERT_FALSE(stops.empty()) << name;
            for (const glm::vec3& stop : stops) {
                for (const auto& wall : unit.walls) {
                    if (wall.lintel) {
                        continue;
                    }
                    EXPECT_FALSE(mechapunk::CrossesBox(at, stop, unit.rect.x0 + wall.local.x0, unit.rect.x0 + wall.local.x1,
                                                       unit.rect.z0 + wall.local.z0, unit.rect.z0 + wall.local.z1))
                        << name << " " << mechapunk::LabRoomName(room.kind);
                }
                at = stop;
            }
            const LabRect& block = unit.block;
            EXPECT_TRUE(at.x < block.x0 || at.x > block.x1 || at.z < block.z0 || at.z > block.z1) << name;
            ++ways;
        }
    });
    EXPECT_GT(ways, 500);
}

TEST(OfficeFloors, EveryJobHasASeat) {
    for (const KitParams& p : Offices()) {
        const auto interior = mechapunk::PlanInterior(p);
        std::vector<KitPiece> pieces;
        mechapunk::BuildInterior(p, interior, pieces);
        for (const LabFloorPlan& plan : interior.floors) {
            for (std::size_t index = 0; index < plan.units.size(); ++index) {
                const LabUnit& unit = plan.units[index];
                if (unit.kind != mechapunk::LabSpace::Office || unit.enclosure != mechapunk::LabEnclosure::Open || plan.floor == 0) {
                    continue;
                }
                if (std::min(unit.rect.Width(), unit.rect.Depth()) < 2.6F) {
                    continue;  // No room for a desk beside the way through.
                }
                const auto jobs = mechapunk::WorkspaceCapacity(unit, kDeskArea);
                if (jobs < 4) {
                    continue;  // A corner of the floor: a pod may not fit.
                }
                const auto chairs = std::ranges::count_if(pieces, [&](const KitPiece& piece) {
                    const float x = (piece.minimum.x + piece.maximum.x) * 0.5F;
                    const float z = (piece.minimum.z + piece.maximum.z) * 0.5F;
                    return piece.ornament == mechapunk::Ornament::Chair && piece.floor == plan.floor && x > unit.rect.x0 && x < unit.rect.x1 &&
                           z > unit.rect.z0 && z < unit.rect.z1;
                });
                EXPECT_GE(chairs, jobs) << Name(p, plan, index);
            }
        }
    }
}

// The whole way out of every office zone stays on the building's floors and
// passes no wall.
TEST(OfficeFloors, WaysOutStayOnTheFloor) {
    for (const KitParams& p : Offices()) {
        const auto interior = mechapunk::PlanInterior(p);
        const float x0 = static_cast<float>(p.lotWidth) * 0.5F;
        const float z0 = static_cast<float>(p.lotDepth) * 0.5F;
        for (const LabFloorPlan& plan : interior.floors) {
            if (plan.floor == 0 || plan.corridor || plan.core.Width() < 1.0F) {
                continue;
            }
            const auto voids = mechapunk::VoidsIn(plan);
            for (std::size_t index = 0; index < plan.units.size(); ++index) {
                if (plan.units[index].kind != mechapunk::LabSpace::Office) {
                    continue;
                }
                const auto walls = mechapunk::WallsIn(plan, plan.inside, &plan.units[index]);
                const auto way = mechapunk::WayOut(p, interior, plan.floor, plan.units[index], std::nullopt);
                for (std::size_t point = 1; point < way.size() && way[point].floor == plan.floor; ++point) {
                    const glm::vec3 a{way[point - 1].position.x + x0, 0.0F, way[point - 1].position.z + z0};
                    const glm::vec3 b{way[point].position.x + x0, 0.0F, way[point].position.z + z0};
                    if (a.x > plan.core.x0 && a.x < plan.core.x1 && a.z > plan.core.z0 && a.z < plan.core.z1) {
                        break;  // At the stairs.
                    }
                    const auto crossed = [&](const LabRect& box) { return mechapunk::CrossesBox(a, b, box.x0, box.x1, box.z0, box.z1); };
                    ASSERT_FALSE(std::ranges::any_of(voids, crossed)) << Name(p, plan, index) << " leaves the floor at " << a.x << ", " << a.z;
                    ASSERT_FALSE(std::ranges::any_of(walls, crossed)) << Name(p, plan, index) << " through a wall at " << a.x << ", " << a.z;
                }
            }
        }
    }
}

// Where a zone's outer side meets another zone, a wall stands between them.
TEST(OfficeFloors, RoomsAreClosedToTheZonesBeside) {
    int met = 0;
    EachCutZone([&](const KitParams&, const LabFloorPlan& plan, const LabUnit& unit, const std::string& name) {
        const auto closed = [&](float x, float z) {
            return std::ranges::any_of(unit.walls, [&](const auto& wall) {
                return !wall.lintel && x > unit.rect.x0 + wall.local.x0 - 0.01F && x < unit.rect.x0 + wall.local.x1 + 0.01F &&
                       z > unit.rect.z0 + wall.local.z0 - 0.01F && z < unit.rect.z0 + wall.local.z1 + 0.01F;
            });
        };
        const auto meets = [&](float x, float z) {
            return std::ranges::any_of(plan.units, [&](const LabUnit& other) {
                return &other != &unit && other.enclosure == mechapunk::LabEnclosure::Open && x > other.rect.x0 && x < other.rect.x1 &&
                       z > other.rect.z0 && z < other.rect.z1;
            });
        };
        const LabRect& r = unit.rect;
        for (float x = r.x0 + 0.5F; x < r.x1; x += 1.0F) {
            for (const auto& [side, z, out] : {std::tuple{4U, r.z0, -0.34F}, std::tuple{8U, r.z1, 0.34F}}) {
                const bool flush = side == 4U ? unit.block.z0 < r.z0 + 0.1F : unit.block.z1 > r.z1 - 0.1F;
                if ((unit.facade & side) != 0 && flush && meets(x, z + out)) {
                    ++met;
                    EXPECT_TRUE(closed(x, z)) << name << " at " << x << ", " << z;
                }
            }
        }
        for (float z = r.z0 + 0.5F; z < r.z1; z += 1.0F) {
            for (const auto& [side, x, out] : {std::tuple{1U, r.x0, -0.34F}, std::tuple{2U, r.x1, 0.34F}}) {
                const bool flush = side == 1U ? unit.block.x0 < r.x0 + 0.1F : unit.block.x1 > r.x1 - 0.1F;
                if ((unit.facade & side) != 0 && flush && meets(x + out, z)) {
                    ++met;
                    EXPECT_TRUE(closed(x, z)) << name << " at " << x << ", " << z;
                }
            }
        }
    });
    EXPECT_GT(met, 0);
}

// Only a zone the floor stops at is opened again, not those behind it.
TEST(OfficeFloors, FewZonesStayOpen) {
    float open = 0.0F;
    float all = 0.0F;
    for (const KitParams& p : Offices()) {
        for (const LabFloorPlan& plan : mechapunk::PlanInterior(p).floors) {
            for (const LabUnit& unit : plan.units) {
                if (unit.kind == mechapunk::LabSpace::Office && plan.floor > 0 && plan.core.Width() > 1.0F &&
                    std::min(unit.rect.Width(), unit.rect.Depth()) > 8.0F) {
                    all += unit.rect.Width() * unit.rect.Depth();
                    open += Cut(unit) ? 0.0F : unit.rect.Width() * unit.rect.Depth();
                }
            }
        }
    }
    EXPECT_LT(open, all * 0.02F) << open << " of " << all;
}
