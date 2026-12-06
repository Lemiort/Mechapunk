#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "Interior.hpp"
#include "Massing.hpp"
#include "Plates.hpp"
#include "mechapunk/sim/BuildingForm.hpp"

namespace sim = mechapunk::sim;
using mechapunk::FacadeOf;
using mechapunk::MassingOf;
using mechapunk::RoofOf;
using mechapunk::SignHeightMeters;

namespace {

constexpr sim::BuildingStyle kStyles[] = {
    sim::BuildingStyle::Slab,       sim::BuildingStyle::Setback,   sim::BuildingStyle::Terraced,
    sim::BuildingStyle::Gallery,    sim::BuildingStyle::Stacked,   sim::BuildingStyle::Staggered,
    sim::BuildingStyle::PointTower, sim::BuildingStyle::Skyscraper, sim::BuildingStyle::TwinTowers,
    sim::BuildingStyle::Shed};

constexpr float kHalfWidth = mechapunk::kFootprintWidthMeters * 0.5F;
constexpr float kHalfDepth = mechapunk::kFootprintDepthMeters * 0.5F;

sim::Building Make(sim::BuildingStyle style, std::uint32_t floors, std::uint64_t id,
                   sim::BuildingKind kind = sim::BuildingKind::Habitat) {
    sim::Building building;
    building.id = sim::EntityId{id};
    building.kind = kind;
    building.style = style;
    building.floors = floors;
    return building;
}

// Whether (x, z) is on the plate of a floor.
bool OnPlate(const sim::Building& building, std::uint32_t floor, float x, float z,
             float slack = 0.01F) {
    const auto rects = mechapunk::RectsOf(sim::PlateOf(building, floor), sim::CoreOf(building.style));
    return std::ranges::any_of(rects, [&](const mechapunk::PlateRect& rect) {
        return x >= rect.x0 - slack && x <= rect.x1 + slack && z >= rect.z0 - slack &&
               z <= rect.z1 + slack;
    });
}

}  // namespace

TEST(Massing, BoxesCoverEveryPlateAndNothingElse) {
    for (const sim::BuildingStyle style : kStyles) {
        for (const std::uint32_t floors : {1U, 3U, 6U, 9U, 17U, 30U}) {
            const sim::Building building = Make(style, floors, 7);
            const auto boxes = MassingOf(building);
            ASSERT_FALSE(boxes.empty());
            for (const auto& box : boxes) {
                EXPECT_GE(box.x0, -kHalfWidth - 0.01F);
                EXPECT_LE(box.x1, kHalfWidth + 0.01F);
                EXPECT_GE(box.z0, -kHalfDepth - 0.01F);
                EXPECT_LE(box.z1, kHalfDepth + 0.01F);
                EXPECT_LT(box.firstFloor, box.endFloor);
                EXPECT_LE(box.endFloor, floors);
                // Every floor a box spans has the box's middle on its plate.
                for (std::uint32_t floor = box.firstFloor; floor < box.endFloor; ++floor) {
                    EXPECT_TRUE(OnPlate(building, floor, (box.x0 + box.x1) * 0.5F,
                                        (box.z0 + box.z1) * 0.5F));
                }
            }
            // The ground floor is whole: the street face runs the full width.
            const bool street = std::ranges::any_of(boxes, [](const auto& box) {
                return box.firstFloor == 0 && box.z1 >= kHalfDepth - 0.01F;
            });
            EXPECT_TRUE(street);
        }
    }
}

TEST(Massing, WindowsSitOnTheWallsOfTheirFloor) {
    for (const sim::BuildingStyle style : kStyles) {
        const sim::Building building = Make(style, 20, 3);
        const auto panes = FacadeOf(building);
        ASSERT_FALSE(panes.empty());
        for (const auto& pane : panes) {
            ASSERT_LT(pane.floor, building.floors);
            const float base = static_cast<float>(pane.floor) * mechapunk::kFloorHeightMeters;
            EXPECT_GE(pane.y - (pane.sizeY * 0.5F), base - 0.01F);
            EXPECT_LE(pane.y + (pane.sizeY * 0.5F), base + mechapunk::kFloorHeightMeters + 0.01F);
            // Its middle lies on the edge of its floor's plate, standing proud
            // of it by no more than a rail.
            EXPECT_TRUE(OnPlate(building, pane.floor, pane.x, pane.z, 0.2F))
                << static_cast<int>(style) << " floor " << pane.floor;
        }
    }
}

TEST(Massing, PlantFloorsAreLouvresAndGalleriesHaveRails) {
    const auto sky = FacadeOf(Make(sim::BuildingStyle::Skyscraper, 30, 1));
    EXPECT_TRUE(std::ranges::any_of(sky, [](const auto& pane) {
        return pane.kind == mechapunk::PaneKind::Louvre;
    }));
    const auto deck = FacadeOf(Make(sim::BuildingStyle::Gallery, 6, 1));
    EXPECT_TRUE(std::ranges::any_of(deck, [](const auto& pane) {
        return pane.kind == mechapunk::PaneKind::Rail;
    }));
    const auto slab = FacadeOf(Make(sim::BuildingStyle::Slab, 6, 1));
    EXPECT_FALSE(std::ranges::any_of(slab, [](const auto& pane) {
        return pane.kind != mechapunk::PaneKind::Window;
    }));
}

TEST(Massing, RoofsAreSettledByTheIdAndStayOnTheBuilding) {
    for (const sim::BuildingStyle style : kStyles) {
        for (std::uint64_t id = 1; id <= 12; ++id) {
            const sim::Building building = Make(style, 18, id);
            const auto first = RoofOf(building);
            const auto again = RoofOf(building);
            ASSERT_EQ(first.size(), again.size());
            ASSERT_FALSE(first.empty());
            for (std::size_t index = 0; index < first.size(); ++index) {
                EXPECT_EQ(first[index].x, again[index].x);
                EXPECT_EQ(first[index].z, again[index].z);
                EXPECT_LE(std::abs(first[index].x), kHalfWidth + 0.5F);
                EXPECT_LE(std::abs(first[index].z), kHalfDepth + 0.5F);
                EXPECT_GE(first[index].y, mechapunk::kFloorHeightMeters - 0.01F);
            }
        }
    }
    // Clutter differs from building to building.
    bool differs = false;
    const auto one = RoofOf(Make(sim::BuildingStyle::Slab, 5, 1));
    for (std::uint64_t id = 2; id <= 12; ++id) {
        const auto other = RoofOf(Make(sim::BuildingStyle::Slab, 5, id));
        differs = differs || other.size() != one.size() || other.back().x != one.back().x;
    }
    EXPECT_TRUE(differs);
}

TEST(Massing, SetbacksGetParapetsAndHabitatTerracesGetPlanters) {
    const auto pieces = RoofOf(Make(sim::BuildingStyle::Terraced, 12, 4));
    const float top = 12.0F * mechapunk::kFloorHeightMeters;
    EXPECT_TRUE(std::ranges::any_of(pieces, [&](const auto& piece) {
        return piece.material == mechapunk::RoofMaterial::Concrete && piece.y < top - 1.0F;
    }));
    EXPECT_TRUE(std::ranges::any_of(pieces, [](const auto& piece) {
        return piece.material == mechapunk::RoofMaterial::Planter;
    }));
    const auto shed = RoofOf(Make(sim::BuildingStyle::Shed, 2, 4, sim::BuildingKind::Workplace));
    EXPECT_TRUE(std::ranges::any_of(shed, [](const auto& piece) {
        return piece.material == mechapunk::RoofMaterial::Glass;
    }));
}

TEST(Massing, TheSignHangsOnAWholeStreetFace) {
    for (const sim::BuildingStyle style : kStyles) {
        for (const std::uint32_t floors : {1U, 4U, 12U, 30U}) {
            const sim::Building building = Make(style, floors, 2);
            const float sign = SignHeightMeters(building);
            EXPECT_GT(sign, 0.0F);
            const auto floor = static_cast<std::uint32_t>(sign / mechapunk::kFloorHeightMeters);
            ASSERT_LT(floor, std::max(floors, 1U));
            EXPECT_TRUE(OnPlate(building, floor, 0.0F, kHalfDepth))
                << static_cast<int>(style) << " " << floors;
        }
    }
}
