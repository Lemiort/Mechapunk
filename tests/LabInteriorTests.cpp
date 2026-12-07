// Interiors of the building lab's homes (LabInterior.hpp): on every lot
// a home style accepts, each floor is cut into a core, a corridor and units
// that do not overlap, fill the floor, and meet the facade between windows.

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <vector>

#include "BuildingKit.hpp"
#include "LabInterior.hpp"

using mechapunk::KitParams;
using mechapunk::LabRect;
using mechapunk::LabSpace;
using mechapunk::LabStyle;

namespace {

constexpr float kTolerance = 0.01F;

bool Overlap(const LabRect& a, const LabRect& b) {
    return a.x0 < b.x1 - kTolerance && b.x0 < a.x1 - kTolerance && a.z0 < b.z1 - kTolerance && b.z0 < a.z1 - kTolerance;
}

bool Inside(const LabRect& inner, const LabRect& outer) {
    return inner.x0 >= outer.x0 - kTolerance && inner.x1 <= outer.x1 + kTolerance && inner.z0 >= outer.z0 - kTolerance &&
           inner.z1 <= outer.z1 + kTolerance;
}

float Area(const LabRect& rect) { return rect.Width() * rect.Depth(); }

void ExpectSound(const KitParams& raw, const char* what) {
    const KitParams params = mechapunk::Clamped(raw);
    const auto interior = mechapunk::PlanInterior(params);
    ASSERT_EQ(interior.floors.size(), params.floors) << what;
    const LabRect firstCore = interior.floors.front().core;
    for (const auto& plan : interior.floors) {
        std::vector<LabRect> spaces{plan.core};
        if (plan.corridor) {
            spaces.push_back({plan.inside.x0, plan.inside.x1, plan.corridorZ0, plan.corridorZ1});
        }
        // The core stands at the same place on every floor.
        EXPECT_NEAR(plan.core.x0, firstCore.x0, kTolerance) << what;
        EXPECT_NEAR(plan.core.x1, firstCore.x1, kTolerance) << what;
        EXPECT_GE(plan.core.Width(), 6.0F) << what;
        EXPECT_GE(plan.core.Depth(), 3.5F) << what;
        for (const auto& unit : plan.units) {
            EXPECT_TRUE(Inside(unit.rect, plan.inside)) << what << " floor " << plan.floor;
            EXPECT_GE(unit.rect.Depth(), 3.5F) << what;
            EXPECT_GT(unit.doorX, unit.rect.x0) << what;
            EXPECT_LT(unit.doorX, unit.rect.x1) << what;
            // Party walls stand on bay lines, or the unit runs to the outside wall.
            for (const float x : {unit.rect.x0, unit.rect.x1}) {
                const bool face = std::abs(x - plan.inside.x0) < kTolerance || std::abs(x - plan.inside.x1) < kTolerance;
                const bool bay = std::ranges::any_of(plan.bayLines, [&](float line) { return std::abs(line - x) < kTolerance; });
                EXPECT_TRUE(face || bay) << what << " x " << x;
            }
            if (params.style == LabStyle::Dorm) {
                EXPECT_TRUE(unit.kind == LabSpace::DormRoom || unit.kind == LabSpace::Shop || unit.kind == LabSpace::Lobby ||
                            unit.kind == LabSpace::SharedKitchen || unit.kind == LabSpace::ShowerRoom)
                    << what;
            }
            // Its rooms fill the unit without overlapping.
            float rooms = 0.0F;
            for (std::size_t a = 0; a < unit.rooms.size(); ++a) {
                const LabRect& room = unit.rooms[a].local;
                EXPECT_TRUE(Inside(room, {0.0F, unit.rect.Width(), 0.0F, unit.rect.Depth()})) << what;
                rooms += Area(room);
                for (std::size_t b = a + 1; b < unit.rooms.size(); ++b) {
                    EXPECT_FALSE(Overlap(room, unit.rooms[b].local)) << what << " " << mechapunk::LabSpaceName(unit.kind);
                }
            }
            EXPECT_NEAR(rooms, Area(unit.rect), 0.5F) << what << " " << mechapunk::LabSpaceName(unit.kind);
            spaces.push_back(unit.rect);
        }
        float area = 0.0F;
        for (std::size_t a = 0; a < spaces.size(); ++a) {
            area += Area(spaces[a]);
            for (std::size_t b = a + 1; b < spaces.size(); ++b) {
                EXPECT_FALSE(Overlap(spaces[a], spaces[b])) << what << " floor " << plan.floor << " spaces " << a << ", " << b;
            }
        }
        // Nothing of the floor is left over.
        EXPECT_NEAR(area, Area(plan.inside), 0.5F) << what << " floor " << plan.floor;
    }
    const bool lobby = std::ranges::any_of(interior.floors.front().units, [](const auto& unit) { return unit.kind == LabSpace::Lobby; });
    EXPECT_EQ(lobby, mechapunk::RulesOf(params.style).shopfront) << what;
}

}  // namespace

TEST(LabInterior, EveryHomeIsCutCleanlyOnEveryLot) {
    for (const auto style : {LabStyle::Dorm, LabStyle::Slab, LabStyle::Setback, LabStyle::Terraced, LabStyle::Gallery}) {
        const auto& rules = mechapunk::RulesOf(style);
        for (int size = 0; size < 3; ++size) {
            for (std::uint64_t seed = 1; seed <= 4; ++seed) {
                KitParams params = mechapunk::DefaultsOf(style);
                params.seed = seed;
                if (size != 1) {
                    params.lotWidth = size == 0 ? rules.minWidth : rules.maxWidth;
                    params.lotDepth = size == 0 ? rules.minDepth : rules.maxDepth;
                    params.floors = size == 0 ? rules.minFloors : rules.maxFloors;
                }
                ExpectSound(params, rules.name);
            }
        }
    }
}

namespace {

std::array<int, mechapunk::kLabSpaces> Count(const mechapunk::LabInterior& interior) {
    std::array<int, mechapunk::kLabSpaces> count{};
    for (const auto& plan : interior.floors) {
        for (const auto& unit : plan.units) {
            count.at(static_cast<std::size_t>(unit.kind)) += 1;
        }
    }
    return count;
}
int Of(const std::array<int, mechapunk::kLabSpaces>& count, LabSpace kind) { return count.at(static_cast<std::size_t>(kind)); }

}  // namespace

TEST(LabInterior, TheArchitectCutsWhatIsWanted) {
    KitParams params = mechapunk::DefaultsOf(LabStyle::Slab);
    params.demand = {500, 0, 0, 0};
    const auto studios = Count(mechapunk::PlanInterior(mechapunk::Clamped(params)));
    params.demand = {0, 0, 0, 500};
    const auto big = Count(mechapunk::PlanInterior(mechapunk::Clamped(params)));
    EXPECT_GT(Of(studios, LabSpace::Studio), 20);
    EXPECT_EQ(Of(studios, LabSpace::ThreeBed), 0);
    EXPECT_GT(Of(big, LabSpace::ThreeBed), 4);
    EXPECT_EQ(Of(big, LabSpace::Studio), 0);
    EXPECT_GT(Of(studios, LabSpace::Studio), Of(big, LabSpace::ThreeBed));
    // A small demand is met; past it the bays make homes bigger, so more
    // bedrooms rather than more studios.
    params.demand = {0, 3, 2, 0};
    const auto few = Count(mechapunk::PlanInterior(mechapunk::Clamped(params)));
    EXPECT_GE(Of(few, LabSpace::TwoBed), 2);
    EXPECT_GE(Of(few, LabSpace::OneBed) + Of(few, LabSpace::TwoBed) + Of(few, LabSpace::ThreeBed), 5);
}

TEST(LabInterior, NoRoomIsLongAndThin) {
    using mechapunk::LabRoomKind;
    for (const auto style : {LabStyle::Slab, LabStyle::Setback, LabStyle::Terraced, LabStyle::Gallery}) {
        const auto& rules = mechapunk::RulesOf(style);
        for (int size = 0; size < 3; ++size) {
            for (const std::array<std::uint16_t, 4> demand : {std::array<std::uint16_t, 4>{200, 0, 0, 0},
                                                              {0, 200, 0, 0}, {0, 0, 0, 200}, {3, 3, 3, 3}}) {
                KitParams params = mechapunk::DefaultsOf(style);
                params.demand = demand;
                if (size != 1) {
                    params.lotWidth = size == 0 ? rules.minWidth : rules.maxWidth;
                    params.lotDepth = size == 0 ? rules.minDepth : rules.maxDepth;
                }
                for (const auto& plan : mechapunk::PlanInterior(mechapunk::Clamped(params)).floors) {
                    for (const auto& unit : plan.units) {
                        for (const auto& room : unit.rooms) {
                            const bool lived = room.kind == LabRoomKind::Living || room.kind == LabRoomKind::Bedroom ||
                                               room.kind == LabRoomKind::Kitchen || room.kind == LabRoomKind::Study;
                            const float lo = std::min(room.local.Width(), room.local.Depth());
                            const float hi = std::max(room.local.Width(), room.local.Depth());
                            if (lived) {
                                EXPECT_LE(hi, 2.6F * lo) << rules.name << " " << mechapunk::LabSpaceName(unit.kind) << " "
                                                         << mechapunk::LabRoomName(room.kind) << " " << room.local.Width()
                                                         << " x " << room.local.Depth();
                            }
                        }
                    }
                }
            }
        }
    }
}

TEST(LabInterior, FloorsOfOtherShapesGetOtherPlans) {
    // A terraced block's tiers step back: its floors are not all alike.
    KitParams params = mechapunk::DefaultsOf(LabStyle::Terraced);
    params.demand = {20, 20, 20, 20};
    const auto interior = mechapunk::PlanInterior(mechapunk::Clamped(params));
    ASSERT_GT(interior.floors.size(), 2U);
    std::vector<std::vector<int>> plans;
    for (const auto& plan : interior.floors) {
        std::vector<int> kinds;
        for (const auto& unit : plan.units) {
            kinds.push_back(static_cast<int>(unit.kind) * 100 + static_cast<int>(unit.bays));
        }
        std::ranges::sort(kinds);
        plans.push_back(kinds);
    }
    std::ranges::sort(plans);
    EXPECT_GT(std::ranges::distance(plans.begin(), std::ranges::unique(plans).begin()), 1);
}

TEST(LabInterior, ADormHasSharedRoomsForItsResidents) {
    KitParams params = mechapunk::DefaultsOf(LabStyle::Dorm);
    const auto dorm = mechapunk::PlanInterior(mechapunk::Clamped(params));
    for (const auto& plan : dorm.floors) {
        if (plan.floor == 0 && mechapunk::RulesOf(LabStyle::Dorm).shopfront) {
            continue;
        }
        const auto has = [&](LabSpace kind) {
            return std::ranges::count_if(plan.units, [&](const auto& unit) { return unit.kind == kind; });
        };
        EXPECT_GT(has(LabSpace::DormRoom), 6) << plan.floor;
        EXPECT_GE(has(LabSpace::ShowerRoom), 1) << plan.floor;
        EXPECT_GE(has(LabSpace::SharedKitchen), 1) << plan.floor;
        // Toilets each in a cubicle of its own.
        for (const auto& unit : plan.units) {
            if (unit.kind == LabSpace::ShowerRoom) {
                EXPECT_TRUE(std::ranges::any_of(unit.rooms, [](const auto& room) { return room.kind == mechapunk::LabRoomKind::ToiletCubicle; }));
                EXPECT_TRUE(std::ranges::any_of(unit.rooms, [](const auto& room) { return room.kind == mechapunk::LabRoomKind::ShowerCubicle; }));
            }
        }
    }
    params.dormPerShower = 2;
    const auto crowded = Count(mechapunk::PlanInterior(mechapunk::Clamped(params)));
    EXPECT_GT(Of(crowded, LabSpace::ShowerRoom), Of(Count(dorm), LabSpace::ShowerRoom));
}

TEST(LabInterior, TowersOfHomesHaveNoInteriorsYet) {
    EXPECT_TRUE(mechapunk::PlanInterior(mechapunk::Clamped(mechapunk::DefaultsOf(LabStyle::PointTower))).floors.empty());
    EXPECT_FALSE(mechapunk::PlanInterior(mechapunk::Clamped(mechapunk::DefaultsOf(LabStyle::Skyscraper))).floors.empty());
    KitParams params = mechapunk::DefaultsOf(LabStyle::Slab);
    const auto with = mechapunk::GenerateBuilding(params);
    params.interiors = false;
    const auto without = mechapunk::GenerateBuilding(params);
    EXPECT_GT(std::ranges::count(with, mechapunk::PieceKind::Partition, &mechapunk::KitPiece::kind), 50);
    EXPECT_EQ(std::ranges::count(without, mechapunk::PieceKind::Partition, &mechapunk::KitPiece::kind), 0);
}

TEST(LabInterior, EveryHomeIsFurnishedAndNothingOverlaps) {
    using mechapunk::Ornament;
    using mechapunk::PieceKind;
    for (const auto style : {LabStyle::Dorm, LabStyle::Slab, LabStyle::Setback, LabStyle::Terraced, LabStyle::Gallery}) {
        const KitParams params = mechapunk::Clamped(mechapunk::DefaultsOf(style));
        const auto interior = mechapunk::PlanInterior(params);
        std::vector<mechapunk::KitPiece> pieces;
        mechapunk::BuildInterior(params, interior, pieces);
        std::vector<mechapunk::KitPiece> furniture;
        std::ranges::copy_if(pieces, std::back_inserter(furniture), [](const auto& piece) { return piece.kind == PieceKind::Furniture; });
        ASSERT_FALSE(furniture.empty()) << mechapunk::RulesOf(style).name;
        for (std::size_t a = 0; a < furniture.size(); ++a) {
            const auto& one = furniture[a];
            const auto& plan = interior.floors.at(one.floor);
            EXPECT_TRUE(Inside({one.minimum.x, one.maximum.x, one.minimum.z, one.maximum.z}, plan.inside))
                << mechapunk::RulesOf(style).name << " " << mechapunk::OrnamentName(one.ornament);
            for (std::size_t b = a + 1; b < furniture.size(); ++b) {
                const auto& two = furniture[b];
                if (two.floor != one.floor || one.ornament == Ornament::WallScreen || two.ornament == Ornament::WallScreen) {
                    continue;
                }
                EXPECT_FALSE(Overlap({one.minimum.x, one.maximum.x, one.minimum.z, one.maximum.z},
                                     {two.minimum.x, two.maximum.x, two.minimum.z, two.maximum.z}))
                    << mechapunk::RulesOf(style).name << " " << mechapunk::OrnamentName(one.ornament) << " and "
                    << mechapunk::OrnamentName(two.ornament);
            }
        }
        // Every home has a bed in it; every shop a counter.
        for (const auto& plan : interior.floors) {
            for (const auto& unit : plan.units) {
                const bool home = mechapunk::IsHome(unit.kind);
                const auto in = [&](Ornament ornament) {
                    return std::ranges::any_of(furniture, [&](const auto& piece) {
                        const float x = (piece.minimum.x + piece.maximum.x) * 0.5F;
                        const float z = (piece.minimum.z + piece.maximum.z) * 0.5F;
                        return piece.floor == plan.floor && piece.ornament == ornament && x > unit.rect.x0 && x < unit.rect.x1 &&
                               z > unit.rect.z0 && z < unit.rect.z1;
                    });
                };
                if (home) {
                    EXPECT_TRUE(in(Ornament::Bed) || in(Ornament::BedSingle))
                        << mechapunk::RulesOf(style).name << " floor " << plan.floor << " " << mechapunk::LabSpaceName(unit.kind);
                }
                if (unit.kind == LabSpace::Shop) {
                    EXPECT_TRUE(in(Ornament::ShopCounter)) << mechapunk::RulesOf(style).name;
                }
                // Nothing tall stands against a home's windows.
                if (mechapunk::IsHome(unit.kind)) {
                    const float window = unit.windowsOnPlusZ ? unit.rect.z1 : unit.rect.z0;
                    for (const auto& piece : furniture) {
                        const bool tall = piece.ornament == Ornament::Wardrobe || piece.ornament == Ornament::Fridge ||
                                          piece.ornament == Ornament::Kitchen;
                        const float x = (piece.minimum.x + piece.maximum.x) * 0.5F;
                        const float z = (piece.minimum.z + piece.maximum.z) * 0.5F;
                        if (tall && piece.floor == plan.floor && x > unit.rect.x0 && x < unit.rect.x1 && z > unit.rect.z0 &&
                            z < unit.rect.z1) {
                            EXPECT_GE(std::min(std::abs(piece.maximum.z - window), std::abs(piece.minimum.z - window)), 0.85F)
                                << mechapunk::RulesOf(style).name << " " << mechapunk::OrnamentName(piece.ornament);
                        }
                    }
                }
            }
        }
    }
}
