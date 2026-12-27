// REQ-294
#include "LabLevels.hpp"

#include <set>

#include "BuildingBatches.hpp"
#include "FacadeKinds.hpp"
#include "FacadeLook.hpp"
#include "FacadeTiles.hpp"
#include "InteriorWindowLook.hpp"
#include "KitLook.hpp"
#include "SimpleBuilding.hpp"

namespace mechapunk {
namespace {

// The walls of the building that no tile was made for, by name.
std::string WithoutTile(const Facades& facades, const TileCatalogue& tiles) {
    std::set<std::string> names;
    for (const FacadeWall& wall : facades.walls) {
        if (NeedsTile(wall.kind) && !tiles.Find(wall.kind)) {
            names.insert(NameOf(TileKindOf(wall.kind)));
        }
    }
    std::string list;
    for (const std::string& name : names) {
        list += (list.empty() ? "" : ", ") + name;
    }
    return list;
}

}  // namespace

void LabLevels::Clear() {
    medium_.clear();
    simple_.reset();
    whyNot_.clear();
}

void LabLevels::Make(const KitParams& params, std::span<const KitPiece> pieces, const LabLook& look,
                     ModelCache& models, RenderAssets& assets, float unitsPerMeter) {
    Clear();
    // Without the trim, as the game draws a building a little way off.
    std::vector<KitPiece> plain{pieces.begin(), pieces.end()};
    (void)TakeDetail(params, plain);
    medium_ = BuildLabBuilding(params, plain, look, models, assets, unitsPerMeter).batches;

    if (assets.facades == nullptr) {
        whyNot_ = "No simple form: the facade tiles did not load.";
        return;
    }
    const Facades facades =
        FacadesOf(params, pieces, [&](std::uint32_t) { return LabRoomOf(params.style); });
    std::optional<SimpleForm> form =
        MakeSimpleForm(params, pieces, facades, assets.facades->Tiles(), models.Kit());
    if (!form) {
        whyNot_ = "No simple form, as in the game: no facade tile for " +
                  WithoutTile(facades, assets.facades->Tiles()) + ".";
        return;
    }
    const Placement placement{.unitsPerMeter = unitsPerMeter};
    LightWindows(*form, params, pieces, facades, placement, look.litShare);

    std::vector<StaticCopy> boxes;
    for (const auto* draws : {&form->boxes, &form->lights, &form->loosePanes}) {
        for (const KitDraw& draw : *draws) {
            const Mesh* mesh = models.Of(draw);
            if (mesh == nullptr) {
                continue;
            }
            std::shared_ptr<const Material> material = draw.ad >= 0 ? assets.palette->GetPoster(draw.ad) : nullptr;
            if (material == nullptr) {
                material = draw.pane && assets.windows != nullptr
                               ? assets.windows->Get(LabRoomOf(params.style), draw.glow != glm::vec3(0.0F),
                                                     draw.panorama, draw.cornerLow, draw.cornerHigh, draw.outward < 0)
                           : draw.glow == glm::vec3(0.0F)
                               ? assets.palette->Get(draw.color, draw.finish, draw.pattern)
                               : assets.palette->GetGlowing(draw.color, draw.glow, draw.finish);
            }
            Transform placed = draw.transform;
            placed.position *= unitsPerMeter;
            placed.scale *= unitsPerMeter;
            boxes.push_back({.mesh = mesh, .transform = placed, .material = std::move(material)});
        }
    }
    simple_ = std::make_unique<BuildingDistricts>(assets.facades, unitsPerMeter);
    simple_->Set(1, *form, placement, boxes);
    simple_->Plan().Want(1, true, true);
    simple_->Update({}, false);
}

void LabLevels::Submit(RenderQueue& queue, int level) const {
    if (level == 2 && simple_ != nullptr) {
        simple_->Submit(queue);
        return;
    }
    for (const MeshBatch& batch : medium_) {
        queue.SubmitOpaqueBatch(batch);
    }
}

}  // namespace mechapunk
