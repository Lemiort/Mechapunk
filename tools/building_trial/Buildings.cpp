// REQ-285
// See Buildings.hpp.

#include "Buildings.hpp"

#include <stdexcept>
#include <string>

#include <algorithm>
#include <iterator>
#include <span>
#include <unordered_map>
#include <utility>

#include <glm/common.hpp>

#include "CityViewInternal.hpp"
#include "KitLook.hpp"
#include "mechapunk/sim/architect/BuildingPlan.hpp"

namespace mechapunk {
namespace trial {

glm::vec3 ToWorld(const TrialBuilding& building, glm::vec3 meters) { return ShapeToWorld(building.shape, meters); }

glm::vec3 Turned(const TrialBuilding& building, glm::vec3 direction) {
    return (ShapeToWorld(building.shape, direction) - ShapeToWorld(building.shape, glm::vec3{0.0F})) / kScale;
}

glm::vec3 CenterOf(const KitPiece& piece) { return (piece.minimum + piece.maximum) * 0.5F; }

TrialBuilding MakeBuilding(std::uint64_t id, const KitParams& params, std::function<WindowRoom(std::uint32_t)> room,
                           const CityView::BuildingShape& shape) {
    TrialBuilding made{.id = id, .params = Clamped(params), .room = std::move(room), .shape = shape};
    made.pieces = GenerateBuilding(params);
    made.facades = FacadesOf(params, made.pieces, made.room);
    glm::vec3 low{1.0e9F};
    glm::vec3 high{-1.0e9F};
    for (const KitPiece& piece : made.pieces) {
        for (const glm::vec3 corner : {piece.minimum, piece.maximum}) {
            low = glm::min(low, ToWorld(made, corner));
            high = glm::max(high, ToWorld(made, corner));
        }
    }
    made.low = low;
    made.high = high;
    return made;
}

}  // namespace trial

BuildingBatches BuildingTrial::TakeBuildings(CityView& view, const sim::City& city,
                                             std::vector<trial::TrialBuilding>& buildings) {
    for (const sim::Building& building : city.buildings) {
        const auto shape = view.shapes_.find(building.id.value);
        if (shape == view.shapes_.end() || shape->second.scaffold || !HasKit(building.style)) {
            continue;
        }
        buildings.push_back(trial::MakeBuilding(
            building.id.value, PlanParamsOf(building),
            [&building](std::uint32_t floor) { return WindowRoomOf(building, floor); }, shape->second));
    }
    return std::exchange(view.buildings_, {});
}

std::vector<trial::Item> BuildingTrial::ItemsOf(CityView& view, const trial::TrialBuilding& building,
                                                const std::function<bool(const KitPiece&)>& keep) {
    std::vector<KitPiece> kept;
    std::ranges::copy_if(building.pieces, std::back_inserter(kept), keep);
    return ItemsOf(view, building, LookOf(kept, building.params.seed, Meshes(view)));
}

void BuildingTrial::SetSimple(CityView& view, const trial::TrialBuilding& building, BuildingBatches& batches) {
    const auto& facades = view.assets_.facades;
    if (facades == nullptr) {
        throw std::runtime_error("no facade tiles");
    }
    auto form = MakeSimpleForm(building.params, building.pieces, building.facades, facades->Tiles(), Meshes(view));
    if (!form) {
        throw std::runtime_error(std::string("a wall without a tile: ") + RulesOf(building.params.style).name);
    }
    const Placement placement{.center = building.shape.center, .facing = building.shape.facing, .unitsPerMeter = trial::kScale};
    LightWindows(*form, building.params, building.pieces, building.facades, placement);
    std::vector<KitDraw> boxes;
    for (const auto* draws : {&form->boxes, &form->lights, &form->loosePanes}) {
        boxes.insert(boxes.end(), draws->begin(), draws->end());
    }
    batches.SetSimple(facades, building.id, *form, placement, ItemsOf(view, building, boxes));
}

const KitMeshes& BuildingTrial::Meshes(CityView& view) {
    if (!view.kitLoaded_) {
        view.LoadKitMeshes();
    }
    return view.kitMeshBounds_;
}

std::vector<trial::Item> BuildingTrial::ItemsOf(CityView& view, const trial::TrialBuilding& building, std::span<const KitDraw> draws) {
    std::vector<trial::Item> items;
    const float turn = ShapeYawDegrees(building.shape);
    RenderAssets& assets = view.assets_;
    for (const KitDraw& draw : draws) {
        const auto ornament = static_cast<std::size_t>(draw.ornament);
        const Mesh* mesh = draw.ornament == Ornament::None ? assets.cube.get()
                           : draw.accent                   ? view.kitAccents_.at(ornament).get()
                           : draw.soft                     ? view.kitSofts_.at(ornament).get()
                           : draw.dark                     ? view.kitDarks_.at(ornament).get()
                                                           : view.kitMeshes_.at(ornament).get();
        std::shared_ptr<const Material> material = draw.ad >= 0 ? assets.palette->GetPoster(draw.ad) : nullptr;
        if (material == nullptr) {
            material = draw.pane && assets.windows != nullptr
                           ? assets.windows->Get(building.room(draw.floor), draw.glow != glm::vec3(0.0F), draw.panorama,
                                                 draw.cornerLow, draw.cornerHigh, draw.outward < 0)
                       : draw.glow == glm::vec3(0.0F) ? assets.palette->Get(draw.color, draw.finish, draw.pattern)
                                                      : assets.palette->GetGlowing(draw.color, draw.glow, draw.finish);
        }
        items.push_back({.mesh = mesh,
                         .transform = {.position = trial::ToWorld(building, draw.transform.position),
                                       .rotationDegrees = draw.transform.rotationDegrees + glm::vec3{0.0F, turn, 0.0F},
                                       .scale = draw.transform.scale * trial::kScale},
                         .material = std::move(material)});
    }
    return items;
}

}  // namespace mechapunk
