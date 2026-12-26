// REQ-285
// See Buildings.hpp.

#include "Buildings.hpp"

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

Batches BatchItems(const std::vector<Item>& items) {
    using Group = std::pair<std::shared_ptr<const Material>, std::vector<Transform>>;
    std::map<std::pair<const Mesh*, const Material*>, Group> groups;
    for (const Item& item : items) {
        Group& group = groups[{item.mesh, item.material.get()}];
        group.first = item.material;
        group.second.push_back(item.transform);
    }
    Batches batches;
    batches.reserve(groups.size());
    for (auto& [key, group] : groups) {
        batches.emplace_back(*key.first, gsl_lite::not_null{group.first}, std::span<const Transform>(group.second));
    }
    return batches;
}

}  // namespace trial

std::map<std::uint64_t, trial::Batches> BuildingTrial::TakeBuildings(CityView& view, const sim::City& city,
                                                                     std::vector<trial::TrialBuilding>& buildings) {
    std::map<std::uint64_t, trial::Batches> taken;
    for (const sim::Building& building : city.buildings) {
        const auto shape = view.shapes_.find(building.id.value);
        if (shape == view.shapes_.end() || shape->second.scaffold) {
            continue;
        }
        buildings.push_back(trial::MakeBuilding(
            building.id.value, PlanParamsOf(building),
            [&building](std::uint32_t floor) { return WindowRoomOf(building, floor); }, shape->second));
        taken[building.id.value];
    }
    std::vector<CityView::StaticBatch> rest;
    for (CityView::StaticBatch& batch : view.staticBatches_) {
        const auto owner = taken.find(batch.building);
        if (owner != taken.end()) {
            owner->second.push_back(std::move(batch.batch));
        } else {
            rest.push_back(std::move(batch));
        }
    }
    view.staticBatches_ = std::move(rest);
    return taken;
}

std::size_t BuildingTrial::DropSpans(CityView& view) {
    constexpr std::size_t kSpanTriangles = 578;
    std::size_t spans = 0;
    std::erase_if(view.staticBatches_, [&](const CityView::StaticBatch& batch) {
        const bool span = batch.batch.GetMesh().GetNumFaces() == kSpanTriangles;
        spans += span ? batch.batch.GetCount() : 0;
        return span;
    });
    return spans;
}

std::vector<trial::Item> BuildingTrial::ItemsOf(CityView& view, const trial::TrialBuilding& building,
                                                const std::function<bool(const KitPiece&)>& keep, bool plain) {
    if (!view.kitLoaded_) {
        view.LoadKitMeshes();
    }
    std::vector<KitPiece> kept;
    for (const KitPiece& piece : building.pieces) {
        if (keep(piece)) {
            kept.push_back(piece);
            const Ornament shape = piece.ornament;
            if (plain && (shape == Ornament::AirCon || shape == Ornament::WindowUnit || shape == Ornament::BoxFan)) {
                kept.back().ornament = Ornament::None;
            }
        }
    }
    std::vector<trial::Item> items;
    const float turn = ShapeYawDegrees(building.shape);
    RenderAssets& assets = view.assets_;
    // As CityView::KitItems.
    for (const KitDraw& draw : LookOf(kept, building.params.seed, view.kitMeshBounds_)) {
        const auto ornament = static_cast<std::size_t>(draw.ornament);
        const Mesh* mesh = draw.ornament == Ornament::None ? assets.cube.get()
                           : draw.accent                   ? view.kitAccents_.at(ornament).get()
                           : draw.soft                     ? view.kitSofts_.at(ornament).get()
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
