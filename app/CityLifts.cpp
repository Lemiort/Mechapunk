// The lifts of an open floor: each car where the simulation has it, and the
// doors on this floor, which stand open while it is here.
// REQ-349, REQ-355

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include <glm/common.hpp>
#include <glm/ext/vector_float3.hpp>

#include "CityView.hpp"
#include "CityViewInternal.hpp"
#include "FurnitureLook.hpp"
#include "LiftRide.hpp"
#include "LiftShafts.hpp"
#include "GameRenderer.hpp"

namespace mechapunk {

using glm::vec3;

void CityView::SubmitOrnament(RenderQueue& queue, Ornament ornament, const Transform& place, const KitDraw& look, vec3 soft,
                              Shelter shelter) const {
    const auto at = static_cast<std::size_t>(ornament);
    const auto submit = [&](const Mesh* mesh, const auto& material) {
        if (mesh != nullptr) {
            queue.SubmitOpaqueMesh(*mesh, place, material);
        }
    };
    submit(kitMeshes_.at(at).get(), assets_.palette->Get(look.color, look.finish, look.pattern, shelter));
    submit(kitSofts_.at(at).get(), assets_.palette->Get(soft, PrintOf(ornament).value_or(Finish::Matte), Pattern::None, shelter));
    submit(kitDarks_.at(at).get(), assets_.palette->Get(kDarkPart, Finish::Plastic, Pattern::None, shelter));
    submit(kitAccents_.at(at).get(), assets_.palette->GetGlowing(look.glow, look.glow, Finish::Gloss, shelter));
}

void CityView::SubmitLifts(RenderQueue& queue, const sim::Building& building, const BuildingShape& shape, std::uint32_t floor,
                           double renderTick) {
    if (lifts_ == nullptr) {
        return;
    }
    const InteriorReplan& replan = ReplanOf(building);
    const std::uint32_t cars = sim::CarsOf(building.floors, sim::ElevatorRules{});
    if (floor >= replan.floorRead.size()) {
        return;
    }
    const InteriorRead& read = replan.reads.at(replan.floorRead.at(floor));
    const std::vector<LiftShaft> shafts = LiftShaftsOf(read.params, read.interior, floor);
    const vec3 half{static_cast<float>(read.params.lotWidth) * 0.5F, 0.0F, static_cast<float>(read.params.lotDepth) * 0.5F};
    constexpr vec3 kSteel{0.27F, 0.28F, 0.30F};
    constexpr vec3 kLamp{1.0F, 0.86F, 0.66F};
    const KitDraw steel{.color = kSteel, .glow = kLamp, .finish = Finish::Satin};
    const auto put = [&](Ornament ornament, vec3 foot, float yaw, vec3 scale) {
        SubmitOrnament(queue, ornament,
                       {.position = ToWorld(shape, floor, foot - half),
                        .rotationDegrees = {0.0F, yaw + ShapeYawDegrees(shape), 0.0F},
                        .scale = scale * kS},
                       steel, kSteel, Shelter::Indoors);
    };
    // The floor's covering over the height robots and props are placed at.
    const float top = read.params.slabThickness + 0.02F - kSlabMeters;
    const ModelSize carSize = ModelSizeOf(Ornament::LiftCar);
    const ModelSize leafSize = ModelSizeOf(Ornament::LiftDoor);
    for (std::size_t own = 0; own < shafts.size(); ++own) {
        const LiftShaft& shaft = shafts.at(own);
        const float yaw = shaft.toward > 0.0F ? 0.0F : 180.0F;
        // The dark shaft below.
        const vec3 low = ToWorld(shape, floor, vec3{shaft.rect.x0 + 0.15F, 0.0F, shaft.rect.z0} - half);
        const vec3 high = ToWorld(shape, floor, vec3{shaft.rect.x1 - 0.15F, top + 0.006F, shaft.rect.z1} - half);
        SubmitBox(queue, glm::min(low, high), glm::max(low, high), vec3(0.004F), false);
        // Its car, or those of a plan with fewer shafts than the city runs
        // cars. A low building's shaft has none: its doors stay shut.
        float open = 0.0F;
        for (auto car = static_cast<std::uint32_t>(own); car < cars; ++car) {
            if (std::min<std::size_t>(car, shafts.size() - 1) != own) {
                break;
            }
            open = std::max(open, lifts_->DoorsOpen(building.id, car, floor, renderTick));
            const float up = (static_cast<float>(lifts_->FloorAt(building.id, car, renderTick)) -
                              static_cast<float>(floor)) *
                             kFloorHeightMeters;
            // On the floor it is nearer to, where its riders are drawn, and
            // between the shaft's walls, close behind its doors.
            if (std::abs(up) <= kFloorHeightMeters * 0.5F) {
                const float deep = shaft.rect.Depth() - 0.25F;
                put(Ornament::LiftCar, {shaft.Middle(), up + top - 0.06F, shaft.DoorWall() - (shaft.toward * (0.17F + (deep * 0.5F)))}, yaw,
                    {(shaft.rect.Width() - 0.34F) / carSize.width, 1.0F, deep / carSize.depth});
            }
        }
        // The leaves slide into the walls beside them, no further than those
        // reach, and are cut as low.
        const float nearEdge = shaft.gap * open * 0.96F;
        const float farEdge = std::min(nearEdge + shaft.gap, (shaft.rect.Width() * 0.5F) - 0.02F);
        for (const float side : {-1.0F, 1.0F}) {
            put(Ornament::LiftDoor, {shaft.Middle() + (side * (nearEdge + farEdge) * 0.5F), top, shaft.DoorWall() - (shaft.toward * 0.075F)}, yaw,
                {(farEdge - nearEdge) / leafSize.width, (kLabCutHeight - 0.02F) / leafSize.height, 1.0F});
        }
    }
}

}  // namespace mechapunk
