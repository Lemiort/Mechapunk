// The outside of a finished building, from the building kit (task S, step
// S2): BuildingPlan gives the building's params, KitLook the look of each
// piece; this turns them to face the street and makes statics of them, its
// window panes looking into rooms (InteriorWindows.hpp). And the scaffold of a
// building going up.

#include <exception>
#include <filesystem>
#include <string>

#include <glm/common.hpp>
#include <spdlog/spdlog.h>

#include "BootAssets.hpp"
#include "CityViewInternal.hpp"
#include "ObjectDraws.hpp"
#include "FacadeLook.hpp"
#include "InteriorWindows.hpp"
#include "KitLook.hpp"
#include "mechapunk/sim/architect/BuildingPlan.hpp"

namespace mechapunk {
namespace {

Placement PlacementOf(const CityView::BuildingShape& shape) {
    return {.center = shape.center, .facing = shape.facing, .unitsPerMeter = kS};
}

}  // namespace

void CityView::LoadKitMeshes() {
    kitLoaded_ = true;
    for (int index = 1; index < kOrnaments; ++index) {
        const auto at = static_cast<std::size_t>(index);
        const std::string name = std::string("models/deco/") + OrnamentName(static_cast<Ornament>(index));
        // The boot's store first (task AH4): its ModelData when the file
        // was enqueued and imported, else the synchronous import as today.
        // A loss of the store's already drew this file's warning when the
        // boot's task failed - one warning per failed file - so the
        // fallback draws none; with nothing prepared the warning is
        // today's, and the only one.
        try {
            kitMeshes_.at(at) = ModelMesh(assets_.ground, name + ".obj", prepared_);
            const Bounds& bounds = kitMeshes_.at(at)->GetBounds();
            kitMeshBounds_.bounds.at(at) = KitMeshBounds{.minimum = bounds.min, .maximum = bounds.max};
        } catch (const std::exception& error) {
            if (prepared_ == nullptr) {
                spdlog::warn("ornament {} not loaded, drawn as its box: {}", name, error.what());
            }
            continue;
        }
        // Lit parts, drawn glowing in the building's neon colour. The boot
        // enqueued the variants that exist on disk (task AH4 moved the
        // check to the enqueue), so with the store consulted its membership
        // is the check; a variant it lacks draws no warning - the file was
        // not there, or its loss already warned when it landed.
        if (const ModelData* accent = PreparedModel(prepared_, name + "_accent.obj");
            accent != nullptr) {
            kitAccents_.at(at) = std::make_unique<Mesh>(gsl_lite::not_null{assets_.ground}, *accent);
            kitMeshBounds_.accent.at(at) = true;
        } else if (prepared_ == nullptr && std::filesystem::exists(name + "_accent.obj")) {
            try {
                kitAccents_.at(at) = std::make_unique<Mesh>(gsl_lite::not_null{assets_.ground}, name + "_accent.obj");
                kitMeshBounds_.accent.at(at) = true;
            } catch (const std::exception& error) {
                spdlog::warn("ornament {}_accent not loaded: {}", name, error.what());
            }
        }
        // Padding, drawn in fabric; the piece is fitted to both meshes' box.
        if (const ModelData* padding = PreparedModel(prepared_, name + "_soft.obj");
            padding != nullptr) {
            kitSofts_.at(at) = std::make_unique<Mesh>(gsl_lite::not_null{assets_.ground}, *padding);
            const Bounds& soft = kitSofts_.at(at)->GetBounds();
            KitMeshBounds& both = *kitMeshBounds_.bounds.at(at);
            both.minimum = glm::min(both.minimum, soft.min);
            both.maximum = glm::max(both.maximum, soft.max);
            kitMeshBounds_.soft.at(at) = true;
        } else if (prepared_ == nullptr && std::filesystem::exists(name + "_soft.obj")) {
            try {
                kitSofts_.at(at) = std::make_unique<Mesh>(gsl_lite::not_null{assets_.ground}, name + "_soft.obj");
                const Bounds& soft = kitSofts_.at(at)->GetBounds();
                KitMeshBounds& both = *kitMeshBounds_.bounds.at(at);
                both.minimum = glm::min(both.minimum, soft.min);
                both.maximum = glm::max(both.maximum, soft.max);
                kitMeshBounds_.soft.at(at) = true;
            } catch (const std::exception& error) {
                spdlog::warn("ornament {}_soft not loaded: {}", name, error.what());
            }
        }
    }
}

void CityView::AddKit(const sim::Building& building, const BuildingShape& shape) {
    KitPlan plan = kitPlans_.Take(building.id);
    // A sign over the door of each ground-floor unit, lit while it is a venue;
    // units open and close, so these are drawn every frame.
    // REQ-297
    for (const ShopSign& sign : plan.signs) {
        unitSigns_.push_back({.room = sign.room,
                              .panel = ShapeToWorld(shape, sign.base),
                              .width = sign.width * kS,
                              .light = ShapeToWorld(shape, sign.base + vec3{0.0F, 0.1F, 1.9F}),
                              .yawDegrees = ShapeYawDegrees(shape),
                              .onCanopy = sign.onCanopy});
        neonSigns_.push_back({.position = unitSigns_.back().light,
                              .color = vec3(0.0F),
                              .building = building.id,
                              .unit = sign.room});
    }
    std::optional<SimpleForm>& simple = plan.simple;
    if (assets_.facades != nullptr && !simple) {
        assets_.facades->Missing(plan.facades);
    }
    // The facing's quarter turn about +y turns the whole building; each
    // piece's own turn goes with it (ShapeYawDegrees, task X decision 6).
    // REQ-168
    const float turn = ShapeYawDegrees(shape);
    const auto itemsOf = [&](const std::vector<KitDraw>& draws) {
        std::vector<StaticItem> items;
        items.reserve(draws.size());
        for (const KitDraw& draw : draws) {
            const auto ornament = static_cast<std::size_t>(draw.ornament);
            const Mesh* mesh = draw.ornament == Ornament::None ? assets_.cube.get()
                               : draw.accent                   ? kitAccents_.at(ornament).get()
                               : draw.soft                     ? kitSofts_.at(ornament).get()
                                                               : kitMeshes_.at(ornament).get();
            const vec3 at = draw.transform.position;
            // A sign's poster when its texture loaded (task AG); else the pane or
            // the piece's own colour.
            auto material = draw.ad >= 0 ? assets_.palette->GetPoster(draw.ad) : nullptr;
            if (material == nullptr) {
                material = draw.pane && assets_.windows != nullptr
                               ? assets_.windows->Get(WindowRoomOf(building, draw.floor),
                                                      draw.glow != vec3(0.0F), draw.panorama,
                                                      draw.cornerLow, draw.cornerHigh, draw.outward < 0)
                               : draw.glow == vec3(0.0F)
                                     ? assets_.palette->Get(draw.color, draw.finish, draw.pattern)
                                     : assets_.palette->GetGlowing(draw.color, draw.glow, draw.finish);
            }
            items.push_back({.mesh = mesh,
                             .transform = {.position = ShapeToWorld(shape, at),
                                           .rotationDegrees = draw.transform.rotationDegrees + vec3{0.0F, turn, 0.0F},
                                           .scale = draw.transform.scale * kS},
                             .material = std::move(material)});
        }
        return items;
    };
    buildings_.Set(building.id.value, itemsOf(plan.pieces), itemsOf(plan.detail));
    if (simple) {
        std::vector<KitDraw> boxes = std::move(simple->boxes);
        boxes.insert(boxes.end(), simple->lights.begin(), simple->lights.end());
        boxes.insert(boxes.end(), simple->loosePanes.begin(), simple->loosePanes.end());
        buildings_.SetSimple(assets_.facades, building.id.value, *simple, PlacementOf(shape), itemsOf(boxes));
    }
}

// A building going up is a scaffold (`SiteBoxes`), turned as its lot stands, so
// that a site on a street that runs north-south stands on its lot and not
// across the street.
// REQ-168 REQ-259
void CityView::AddScaffold(std::uint32_t floors, vec3 center,
                           std::uint32_t lotWidth, std::uint32_t lotDepth,
                           std::uint8_t facing) {
    const BuildingShape turn{.center = center, .facing = facing};
    for (const SiteBox& box : SiteBoxes(floors, kFloorHeight / kS, lotWidth, lotDepth)) {
        const vec3 a = ShapeToWorld(turn, box.minimum);
        const vec3 b = ShapeToWorld(turn, box.maximum);
        AddStaticBox(glm::min(a, b), glm::max(a, b), box.color);
    }
}

}  // namespace mechapunk
