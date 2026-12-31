// Interiors of the building lab's workplaces and venues (LabInterior.hpp,
// LabInteriorWork.cpp): every floor of every lot, height and seed is cut
// into units that do not overlap and stay inside the building; the core
// stands at one place on every floor; each building is furnished for what
// it does, and no two pieces of furniture stand in each other.

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <string>
#include <vector>

#include "BuildingKit.hpp"
#include "CartonShelves.hpp"
#include "LabInterior.hpp"
#include "mechapunk/sim/Warehouses.hpp"

using mechapunk::KitParams;
using mechapunk::KitPiece;
using mechapunk::LabEnclosure;
using mechapunk::LabRect;
using mechapunk::LabSpace;
using mechapunk::LabStyle;
using mechapunk::Ornament;
using mechapunk::PieceKind;

namespace {

constexpr float kTolerance = 0.01F;

constexpr std::array kWorkStyles{LabStyle::OfficeTower, LabStyle::Skyscraper, LabStyle::Shed,     LabStyle::Mall,
                                 LabStyle::MiniMarket,  LabStyle::Cinema,     LabStyle::Theater,  LabStyle::PoliceStation,
                                 LabStyle::Hospital,    LabStyle::Warehouse,  LabStyle::Factory,  LabStyle::PointTower,
                                 LabStyle::TwinTowers};

bool Overlap(const LabRect& a, const LabRect& b) {
    return a.x0 < b.x1 - kTolerance && b.x0 < a.x1 - kTolerance && a.z0 < b.z1 - kTolerance && b.z0 < a.z1 - kTolerance;
}

LabRect Footprint(const KitPiece& piece) { return {piece.minimum.x, piece.maximum.x, piece.minimum.z, piece.maximum.z}; }

std::string Name(const KitParams& p) {
    return std::string(mechapunk::RulesOf(p.style).name) + " " + std::to_string(p.lotWidth) + "x" + std::to_string(p.lotDepth) + " " +
           std::to_string(p.floors) + " floors seed " + std::to_string(p.seed);
}

std::vector<KitParams> Variants(LabStyle style) {
    const auto& rules = mechapunk::RulesOf(style);
    std::vector<KitParams> all;
    for (const int pick : {0, 1, 2}) {
        for (const std::uint64_t seed : {1ULL, 7ULL}) {
            KitParams p = mechapunk::DefaultsOf(style);
            p.seed = seed;
            p.lotWidth = pick == 0 ? rules.minWidth : pick == 1 ? p.lotWidth : rules.maxWidth;
            p.lotDepth = pick == 0 ? rules.minDepth : pick == 1 ? p.lotDepth : rules.maxDepth;
            p.floors = pick == 0 ? rules.minFloors : pick == 1 ? p.floors : std::min(rules.maxFloors, 40U);
            all.push_back(mechapunk::Clamped(p));
        }
    }
    return all;
}

}  // namespace

TEST(LabWorkInterior, EveryFloorIsCutCleanly) {
    for (const LabStyle style : kWorkStyles) {
        for (const KitParams& p : Variants(style)) {
            const auto interior = mechapunk::PlanInterior(p);
            ASSERT_FALSE(interior.floors.empty()) << Name(p);
            const LabRect lot{0.0F, static_cast<float>(p.lotWidth), 0.0F, static_cast<float>(p.lotDepth)};
            const LabRect* core = nullptr;
            for (const auto& plan : interior.floors) {
                if (plan.core.Width() > 0.0F) {
                    if (core != nullptr) {
                        EXPECT_NEAR(plan.core.x0, core->x0, 0.31F) << Name(p);
                        EXPECT_NEAR(plan.core.z0, core->z0, 0.31F) << Name(p);
                    }
                    core = &plan.core;
                }
                for (std::size_t a = 0; a < plan.units.size(); ++a) {
                    const auto& unit = plan.units[a];
                    EXPECT_FALSE(unit.rooms.empty()) << Name(p);
                    EXPECT_GE(unit.rect.x0, lot.x0 - kTolerance) << Name(p);
                    EXPECT_LE(unit.rect.x1, lot.x1 + kTolerance) << Name(p);
                    EXPECT_GE(unit.rect.z0, lot.z0 - kTolerance) << Name(p);
                    EXPECT_LE(unit.rect.z1, lot.z1 + kTolerance) << Name(p);
                    if (plan.core.Width() > 0.0F) {
                        EXPECT_FALSE(Overlap(unit.rect, plan.core)) << Name(p) << " " << mechapunk::LabSpaceName(unit.kind);
                    }
                    for (std::size_t b = a + 1; b < plan.units.size(); ++b) {
                        EXPECT_FALSE(Overlap(unit.rect, plan.units[b].rect))
                            << Name(p) << " floor " << plan.floor << " " << mechapunk::LabSpaceName(unit.kind) << " and "
                            << mechapunk::LabSpaceName(plan.units[b].kind);
                    }
                }
            }
            // A building of several floors has stairs.
            if (interior.floors.size() > 1 && style != LabStyle::Shed) {
                EXPECT_NE(core, nullptr) << Name(p);
            }
        }
    }
}

TEST(LabWorkInterior, EachBuildingIsFurnishedForWhatItDoes) {
    const auto count = [](LabStyle style, Ornament ornament) {
        const auto pieces = mechapunk::GenerateBuilding(mechapunk::DefaultsOf(style));
        return std::ranges::count(pieces, ornament, &KitPiece::ornament);
    };
    EXPECT_GT(count(LabStyle::OfficeTower, Ornament::Desk), 100);
    EXPECT_GT(count(LabStyle::OfficeTower, Ornament::Toilet), 5);
    EXPECT_GT(count(LabStyle::Skyscraper, Ornament::Desk), 100);
    EXPECT_GT(count(LabStyle::Mall, Ornament::ShopShelf), 100);
    EXPECT_GT(count(LabStyle::MiniMarket, Ornament::ShopShelf), 4);
    EXPECT_GT(count(LabStyle::MiniMarket, Ornament::ShopCounter), 0);
    EXPECT_GT(count(LabStyle::PoliceStation, Ornament::BedSingle), 1);
    EXPECT_GT(count(LabStyle::PoliceStation, Ornament::Desk), 8);
    EXPECT_GT(count(LabStyle::Hospital, Ornament::HospitalBed), 40);
    EXPECT_GT(count(LabStyle::Shed, Ornament::Workbench), 4);
    EXPECT_GT(count(LabStyle::Factory, Ornament::Machine), 10);
    EXPECT_GT(count(LabStyle::Warehouse, Ornament::Rack), 40);
    EXPECT_GT(count(LabStyle::Cinema, Ornament::SeatRow), 20);
    EXPECT_GT(count(LabStyle::Theater, Ornament::SeatRow), 20);
    const auto cinema = mechapunk::GenerateBuilding(mechapunk::DefaultsOf(LabStyle::Cinema));
    EXPECT_GT(std::ranges::count(cinema, PieceKind::Sign, &KitPiece::kind), 0);  // The screen.
}

// What a warehouse can hold is what is seen in it.
// REQ-330
TEST(LabWorkInterior, TheSimulationCountsTheRacksThatStandThere) {
    const auto& rules = mechapunk::RulesOf(LabStyle::Warehouse);
    for (int width = rules.minWidth; width <= rules.maxWidth; width += 7) {
        for (int depth = rules.minDepth; depth <= rules.maxDepth; ++depth) {
            KitParams p = mechapunk::DefaultsOf(LabStyle::Warehouse);
            p.lotWidth = width;
            p.lotDepth = depth;
            p.seed = static_cast<std::uint64_t>(width * depth);
            p = mechapunk::Clamped(p);
            std::vector<KitPiece> pieces;
            mechapunk::BuildInterior(p, mechapunk::PlanInterior(p), pieces);
            const auto racks = std::ranges::count(pieces, Ornament::Rack, &KitPiece::ornament);
            EXPECT_EQ(mechapunk::sim::RacksOfLot({.width = static_cast<std::uint32_t>(width), .depth = static_cast<std::uint32_t>(depth)}), racks)
                << Name(p);
        }
    }
    EXPECT_EQ(mechapunk::sim::kUnitsPerRack, mechapunk::kCartonUnits * mechapunk::kCartonsPerPallet * mechapunk::kPalletsPerRack);
}

TEST(LabWorkInterior, FurnitureStandsInItsRoomsApart) {
    for (const LabStyle style : kWorkStyles) {
        const KitParams p = mechapunk::Clamped(mechapunk::DefaultsOf(style));
        const auto interior = mechapunk::PlanInterior(p);
        std::vector<KitPiece> pieces;
        mechapunk::BuildInterior(p, interior, pieces);
        std::vector<KitPiece> furniture;
        std::ranges::copy_if(pieces, std::back_inserter(furniture), [](const KitPiece& piece) {
            return piece.kind == PieceKind::Furniture && piece.ornament != Ornament::WallScreen;
        });
        ASSERT_FALSE(furniture.empty()) << Name(p);
        for (std::size_t a = 0; a < furniture.size(); ++a) {
            const KitPiece& one = furniture[a];
            const LabRect box = Footprint(one);
            const auto& plan = *std::ranges::find(interior.floors, one.floor, &mechapunk::LabFloorPlan::floor);
            const bool housed = std::ranges::any_of(plan.units, [&](const auto& unit) {
                return box.x0 >= unit.rect.x0 - kTolerance && box.x1 <= unit.rect.x1 + kTolerance && box.z0 >= unit.rect.z0 - kTolerance &&
                       box.z1 <= unit.rect.z1 + kTolerance;
            });
            // A door stands in the wall between rooms.
            EXPECT_TRUE(housed || one.ornament == Ornament::Door) << Name(p) << " " << mechapunk::OrnamentName(one.ornament);
            for (std::size_t b = a + 1; b < furniture.size(); ++b) {
                if (furniture[b].floor == one.floor) {
                    EXPECT_FALSE(Overlap(box, Footprint(furniture[b])))
                        << Name(p) << " " << mechapunk::OrnamentName(one.ornament) << " and " << mechapunk::OrnamentName(furniture[b].ornament);
                }
            }
        }
    }
}

TEST(LabWorkInterior, TowersOfHomesHaveHomesOffTheirCorridors) {
    for (const LabStyle style : {LabStyle::PointTower, LabStyle::TwinTowers}) {
        for (const auto shape : {mechapunk::TowerShape::Level, mechapunk::TowerShape::Pyramid, mechapunk::TowerShape::Ramp,
                                 mechapunk::TowerShape::Spiral}) {
            KitParams p = mechapunk::DefaultsOf(style);
            p.towerShape = shape;
            p.demand = {200, 200, 100, 50};
            p = mechapunk::Clamped(p);
            const auto interior = mechapunk::PlanInterior(p);
            int homes = 0;
            float area = 0.0F;
            float stores = 0.0F;
            for (const auto& plan : interior.floors) {
                for (const auto& unit : plan.units) {
                    if (unit.kind == LabSpace::Stock && unit.enclosure == LabEnclosure::Boxed && unit.facade != 0) {
                        stores += unit.rect.Width() * unit.rect.Depth();
                    }
                    if (!mechapunk::IsHome(unit.kind)) {
                        continue;
                    }
                    ++homes;
                    area += unit.rect.Width() * unit.rect.Depth();
                    // Its door opens on the corridor.
                    ASSERT_TRUE(plan.corridor) << Name(p);
                    const float door = unit.doorOnPlusZ ? unit.rect.z1 : unit.rect.z0;
                    std::vector<LabRect> corridors{{plan.corridorX0, plan.corridorX1, plan.corridorZ0, plan.corridorZ1}};
                    corridors.insert(corridors.end(), plan.halls.begin(), plan.halls.end());
                    const bool reached = std::ranges::any_of(corridors, [&](const LabRect& c) {
                        if (unit.turned) {  // Its door on x, at doorX along z.
                            const float x = unit.doorOnPlusZ ? unit.rect.x1 : unit.rect.x0;
                            return std::abs(x - (unit.doorOnPlusZ ? c.x0 : c.x1)) < kTolerance && unit.doorX >= c.z0 - kTolerance &&
                                   unit.doorX <= c.z1 + kTolerance;
                        }
                        return std::abs(door - (unit.doorOnPlusZ ? c.z0 : c.z1)) < kTolerance && unit.doorX >= c.x0 - kTolerance &&
                               unit.doorX <= c.x1 + kTolerance;
                    });
                    EXPECT_TRUE(reached) << Name(p);
                    // Not much deeper than a home with inner rooms needs.
                    EXPECT_LT(unit.turned ? unit.rect.Width() : unit.rect.Depth(), 16.0F) << Name(p) << " shape " << static_cast<int>(shape) << " floor " << plan.floor;
                    EXPECT_LT(unit.turned ? unit.rect.Depth() : unit.rect.Width(), 20.0F) << Name(p) << " shape " << static_cast<int>(shape) << " floor " << plan.floor;
                }
            }
            EXPECT_GT(homes, 40) << Name(p) << " shape " << static_cast<int>(shape);
            // Store rooms fill the windowless middle of a deep floor; few
            // take windows homes could have had.
            EXPECT_LT(stores, area * 0.1F) << Name(p) << " shape " << static_cast<int>(shape) << " stores " << stores << " homes " << area;
        }
    }
}

// On every lot and height its rules allow, a tower of homes has homes above
// its podium and never an office.
// REQ-173
TEST(LabWorkInterior, ATowerOfHomesAlwaysGetsHomes) {
    for (const LabStyle style : {LabStyle::PointTower, LabStyle::TwinTowers}) {
        for (const KitParams& p : Variants(style)) {
            const std::uint32_t podium = mechapunk::MassingOf(p).front().endFloor;
            int homes = 0;
            for (const auto& plan : mechapunk::PlanInterior(p).floors) {
                if (plan.floor < podium) {
                    continue;  // The podium holds shops and offices.
                }
                for (const auto& unit : plan.units) {
                    homes += mechapunk::IsHome(unit.kind) ? 1 : 0;
                    EXPECT_NE(unit.kind, LabSpace::Office) << Name(p) << " floor " << plan.floor;
                }
            }
            EXPECT_GT(homes, 0) << Name(p);
        }
    }
}

TEST(LabWorkInterior, ScreensHangOnWalls) {
    for (int s = 0; s < mechapunk::kLabStyles; ++s) {
        const KitParams p = mechapunk::Clamped(mechapunk::DefaultsOf(static_cast<LabStyle>(s)));
        const auto interior = mechapunk::PlanInterior(p);
        std::vector<mechapunk::KitPiece> pieces;
        mechapunk::BuildInterior(p, interior, pieces);
        for (const auto& screen : pieces) {
            if (screen.ornament != mechapunk::Ornament::WallScreen) {
                continue;
            }
            // A probe a hand's breadth behind the screen's back.
            constexpr std::array<std::array<float, 2>, 4> kFront{{{0.0F, 1.0F}, {1.0F, 0.0F}, {0.0F, -1.0F}, {-1.0F, 0.0F}}};
            const auto& front = kFront.at(screen.facing % 4U);
            const float cx = (screen.minimum.x + screen.maximum.x) * 0.5F;
            const float cz = (screen.minimum.z + screen.maximum.z) * 0.5F;
            const float half = std::abs(front[0]) > 0.5F ? (screen.maximum.x - screen.minimum.x) * 0.5F : (screen.maximum.z - screen.minimum.z) * 0.5F;
            const float bx = cx - (front[0] * (half + 0.12F));
            const float bz = cz - (front[1] * (half + 0.12F));
            const auto& plan = *std::ranges::find_if(interior.floors, [&](const auto& f) { return f.floor == screen.floor; });
            const bool outside = bx < plan.inside.x0 || bx > plan.inside.x1 || bz < plan.inside.z0 || bz > plan.inside.z1;
            const bool wall = std::ranges::any_of(pieces, [&](const mechapunk::KitPiece& piece) {
                return piece.floor == screen.floor && piece.kind == mechapunk::PieceKind::Partition && bx >= piece.minimum.x - 0.05F &&
                       bx <= piece.maximum.x + 0.05F && bz >= piece.minimum.z - 0.05F && bz <= piece.maximum.z + 0.05F &&
                       piece.maximum.y > screen.minimum.y;
            });
            EXPECT_TRUE(outside || wall) << Name(p) << " screen at " << cx << ", " << cz << " floor " << screen.floor;
        }
    }
}

TEST(LabWorkInterior, EveryHomeHasAFrontDoor) {
    for (int s = 0; s < mechapunk::kLabStyles; ++s) {
        const KitParams p = mechapunk::Clamped(mechapunk::DefaultsOf(static_cast<LabStyle>(s)));
        const auto interior = mechapunk::PlanInterior(p);
        std::vector<mechapunk::KitPiece> pieces;
        mechapunk::BuildInterior(p, interior, pieces);
        if (p.style == LabStyle::Gallery) {
            continue;  // Homes open on the deck through the outside wall.
        }
        for (const auto& plan : interior.floors) {
            for (const auto& unit : plan.units) {
                if (!mechapunk::IsHome(unit.kind)) {
                    continue;
                }
                // The door's middle on the unit's door wall.
                const float along = unit.doorX;
                const float across = unit.doorOnPlusZ ? (unit.turned ? unit.rect.x1 : unit.rect.z1) : (unit.turned ? unit.rect.x0 : unit.rect.z0);
                const float x = unit.turned ? across : along;
                const float z = unit.turned ? along : across;
                const bool door = std::ranges::any_of(pieces, [&](const mechapunk::KitPiece& piece) {
                    return piece.floor == plan.floor && piece.ornament == mechapunk::Ornament::Door && x > piece.minimum.x - 0.1F &&
                           x < piece.maximum.x + 0.1F && z > piece.minimum.z - 0.1F && z < piece.maximum.z + 0.1F;
                });
                EXPECT_TRUE(door) << Name(p) << " home at " << unit.rect.x0 << ", " << unit.rect.z0 << " floor " << plan.floor;
            }
        }
    }
}

TEST(LabWorkInterior, AMallIsAShoppingCentre) {
    const KitParams p = mechapunk::Clamped(mechapunk::DefaultsOf(LabStyle::Mall));
    const auto interior = mechapunk::PlanInterior(p);
    std::array<int, mechapunk::kLabSpaces> kinds{};
    for (const auto& plan : interior.floors) {
        for (const auto& unit : plan.units) {
            ++kinds.at(static_cast<std::size_t>(unit.kind));
            // Every shop, kiosk, screen and restroom opens on the street, a
            // foyer or the food court.
            const bool opens = mechapunk::IsShop(unit.kind) || unit.kind == LabSpace::Market || unit.kind == LabSpace::Kiosk ||
                               unit.kind == LabSpace::Cinema || unit.kind == LabSpace::Restroom;
            if (unit.enclosure != mechapunk::LabEnclosure::Boxed || !opens) {
                continue;
            }
            const float x = unit.doorX;
            const float z = unit.doorOnPlusZ ? unit.rect.z1 + 0.4F : unit.rect.z0 - 0.4F;
            const bool reached = std::ranges::any_of(plan.units, [&](const auto& other) {
                return other.enclosure == mechapunk::LabEnclosure::Open &&
                       (other.kind == LabSpace::Concourse || other.kind == LabSpace::Foyer || other.kind == LabSpace::FoodCourt) &&
                       x > other.rect.x0 && x < other.rect.x1 && z > other.rect.z0 && z < other.rect.z1;
            });
            EXPECT_TRUE(reached) << "floor " << plan.floor << " " << mechapunk::LabSpaceName(unit.kind) << " at " << unit.rect.x0 << ", "
                                 << unit.rect.z0;
        }
    }
    const auto of = [&](LabSpace kind) { return kinds.at(static_cast<std::size_t>(kind)); };
    EXPECT_GE(of(LabSpace::Concourse), static_cast<int>(p.floors));
    EXPECT_GE(of(LabSpace::Market), 1);  // The supermarket.
    EXPECT_GE(of(LabSpace::Cinema), 2);
    EXPECT_GE(of(LabSpace::FoodCourt), 1);
    EXPECT_GE(of(LabSpace::Kiosk), 2);
    EXPECT_GE(of(LabSpace::Boutique) + of(LabSpace::Shop), 10);
    EXPECT_GE(of(LabSpace::Cafe) + of(LabSpace::Bar), 3);
    std::vector<KitPiece> pieces;
    mechapunk::BuildInterior(p, interior, pieces);
    const auto count = [&](Ornament ornament) { return std::ranges::count(pieces, ornament, &KitPiece::ornament); };
    // REQ-336
    for (const auto& plan : interior.floors) {
        for (const auto& unit : plan.units) {
            const float rows = std::ranges::count_if(pieces, [&](const auto& each) {
                return each.ornament == Ornament::ShopShelf && each.floor == plan.floor && each.minimum.x > unit.rect.x0 && each.minimum.x < unit.rect.x1 && each.minimum.z > unit.rect.z0 && each.minimum.z < unit.rect.z1;
            });
            if (unit.kind == LabSpace::Stock) {
                EXPECT_TRUE(rows > 0 && rows < unit.rect.Width() / 1.8F);
            }
        }
    }
    EXPECT_GE(count(Ornament::FoodCounter), 2);
    EXPECT_GE(count(Ornament::BarCounter), 3);
    EXPECT_GT(count(Ornament::ShopShelf), 100);
    EXPECT_GT(count(Ornament::CafeTable), 30);
}

TEST(LabWorkInterior, StairsClimbThroughWellsInTheSlabs) {
    for (const LabStyle style : {LabStyle::OfficeTower, LabStyle::PointTower, LabStyle::Slab, LabStyle::Mall}) {
        const KitParams p = mechapunk::Clamped(mechapunk::DefaultsOf(style));
        const auto interior = mechapunk::PlanInterior(p);
        const mechapunk::Stair stair = mechapunk::StairOf(p, interior);
        ASSERT_GT(stair.flight, 0) << Name(p);
        // The two flights climb exactly one storey.
        EXPECT_NEAR(static_cast<float>(2 * stair.flight) * stair.rise, p.floorHeight, 1e-3F) << Name(p);
        const auto pieces = mechapunk::GenerateBuilding(p);
        const float ox = -static_cast<float>(p.lotWidth) * 0.5F;
        const float oz = -static_cast<float>(p.lotDepth) * 0.5F;
        for (const auto& plan : interior.floors) {
            const LabRect well = mechapunk::StairWell(p, interior, plan.floor);
            if (well.Width() <= 0.0F) {
                continue;
            }
            // Nothing of the floor covers the middle of the well.
            const float x = ((well.x0 + well.x1) * 0.5F) + ox;
            const float z = ((well.z0 + well.z1) * 0.5F) + oz;
            const float y = (static_cast<float>(plan.floor) * p.floorHeight) + (p.slabThickness * 0.5F);
            const bool covered = std::ranges::any_of(pieces, [&](const KitPiece& piece) {
                return (piece.kind == PieceKind::Slab || piece.kind == PieceKind::Finish) && piece.floor == plan.floor && x > piece.minimum.x &&
                       x < piece.maximum.x && z > piece.minimum.z && z < piece.maximum.z && y > piece.minimum.y - 0.05F &&
                       y < piece.maximum.y + 0.05F;
            });
            EXPECT_FALSE(covered) << Name(p) << " floor " << plan.floor;
        }
    }
}

TEST(LabWorkInterior, ClosedRoomsAreWalledAndRestroomsHaveToilets) {
    const KitParams p = mechapunk::Clamped(mechapunk::DefaultsOf(LabStyle::OfficeTower));
    const auto interior = mechapunk::PlanInterior(p);
    int restrooms = 0;
    for (const auto& plan : interior.floors) {
        for (const auto& unit : plan.units) {
            if (unit.kind == LabSpace::Restroom) {
                ++restrooms;
                EXPECT_EQ(unit.enclosure, LabEnclosure::Boxed);
                EXPECT_TRUE(std::ranges::any_of(unit.rooms, [](const auto& room) { return room.kind == mechapunk::LabRoomKind::ToiletCubicle; }));
            }
        }
    }
    EXPECT_GE(restrooms, static_cast<int>(interior.floors.size()) - 3);
}
