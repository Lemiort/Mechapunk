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
    if (!kitLoaded_) {
        LoadKitMeshes();
    }
    const KitParams params = PlanParamsOf(building);
    // REQ-116
    std::vector<KitPiece> pieces = GenerateBuilding(params);
    // REQ-289: before the pieces are parted, as the facades name them by place.
    std::optional<SimpleForm> simple;
    if (assets_.facades != nullptr) {
        const auto room = [&building](std::uint32_t floor) { return WindowRoomOf(building, floor); };
        const Facades facades = FacadesOf(params, pieces, room);
        simple = MakeSimpleForm(params, pieces, facades, assets_.facades->Tiles(), kitMeshBounds_);
        if (simple) {
            LightWindows(*simple, params, pieces, facades, PlacementOf(shape));
        } else {
            assets_.facades->Missing(facades);
        }
    }
    // REQ-286
    const std::vector<KitPiece> detail = TakeDetail(params, pieces);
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
    buildings_.Set(building.id.value, itemsOf(LookOf(pieces, params.seed, kitMeshBounds_)),
                   itemsOf(LookOf(detail, params.seed, kitMeshBounds_)));
    if (simple) {
        std::vector<KitDraw> boxes = std::move(simple->boxes);
        boxes.insert(boxes.end(), simple->lights.begin(), simple->lights.end());
        boxes.insert(boxes.end(), simple->loosePanes.begin(), simple->loosePanes.end());
        buildings_.SetSimple(assets_.facades, building.id.value, *simple, PlacementOf(shape), itemsOf(boxes));
    }
}

// A building going up: its finished floors as bare concrete plates on columns,
// wrapped in scaffolding (poles a little out from the walls, a plank deck and a
// guard rail at every floor) that rises with it, and a tower crane behind it.
// All lengths in meters, on the lot as the building stands on it: x along its
// street, +z towards the street, turned by `facing` as `ShapeToWorld` turns a
// building's pieces, so a site on a street that runs north-south stands on
// its lot and not across the street.
void CityView::AddScaffold(std::uint32_t floors, vec3 center,
                           std::uint32_t lotWidth, std::uint32_t lotDepth,
                           std::uint8_t facing) {
    constexpr vec3 kScaffoldSteel{0.78F, 0.56F, 0.14F};
    constexpr vec3 kPlank{0.42F, 0.31F, 0.18F};
    constexpr float kOut = 1.3F;          // Scaffold poles out from the walls.
    constexpr float kDeck = 0.9F;         // Width of the plank deck.
    constexpr float kPole = 0.12F;
    constexpr float kPoleSpacing = 3.0F;
    constexpr float kRail = 1.0F;         // Guard rail over each deck.
    const float halfW = static_cast<float>(lotWidth) * 0.5F;
    const float halfD = static_cast<float>(lotDepth) * 0.5F;
    const float floorMeters = kFloorHeight / kS;
    const float top = static_cast<float>(floors) * floorMeters;
    const BuildingShape turn{.center = center, .facing = facing};
    const auto box = [&](float x0, float y0, float z0, float x1, float y1, float z1, vec3 color) {
        const vec3 a = ShapeToWorld(turn, {x0, y0, z0});
        const vec3 b = ShapeToWorld(turn, {x1, y1, z1});
        AddStaticBox(glm::min(a, b), glm::max(a, b), color);
    };

    // The floor plates, the lowest just clear of the ground so the two never
    // share a plane, and the columns that carry them.
    for (std::uint32_t floor = 0; floor < floors; ++floor) {
        const float base = (static_cast<float>(floor) * floorMeters) + (floor == 0 ? 0.03F : 0.0F);
        box(-halfW, base, -halfD, halfW, base + kSlabMeters, halfD, kConcrete);
    }
    for (const float x : {-halfW + 0.3F, 0.0F, halfW - 0.8F}) {
        for (const float z : {-halfD + 0.3F, halfD - 0.8F}) {
            box(x, 0.0F, z, x + 0.5F, top, z + 0.5F, kConcrete);
        }
    }

    // Poles along the four sides, out from the walls.
    const float outerW = halfW + kOut;
    const float outerD = halfD + kOut;
    const auto poles = [&](float from, float to, bool alongX, float at) {
        const int count = std::max(2, static_cast<int>((to - from) / kPoleSpacing) + 1);
        for (int index = 0; index < count; ++index) {
            const float t = from + ((to - from) * static_cast<float>(index) / static_cast<float>(count - 1));
            const float x = alongX ? t : at;
            const float z = alongX ? at : t;
            box(x - (kPole * 0.5F), 0.0F, z - (kPole * 0.5F), x + (kPole * 0.5F), top + kRail,
                z + (kPole * 0.5F), kScaffoldSteel);
        }
    };
    poles(-outerW, outerW, true, -outerD);
    poles(-outerW, outerW, true, outerD);
    poles(-outerD, outerD, false, -outerW);
    poles(-outerD, outerD, false, outerW);

    // A plank deck and a guard rail at every floor, up to the one going up now.
    for (std::uint32_t level = 1; level <= floors; ++level) {
        const float y = static_cast<float>(level) * floorMeters;
        const float inW = outerW - kDeck;
        const float inD = outerD - kDeck;
        box(-outerW, y, -outerD, outerW, y + 0.06F, -inD, kPlank);
        box(-outerW, y, inD, outerW, y + 0.06F, outerD, kPlank);
        box(-outerW, y, -inD, -inW, y + 0.06F, inD, kPlank);
        box(inW, y, -inD, outerW, y + 0.06F, inD, kPlank);
        const float rail = y + kRail;
        box(-outerW, rail, -outerD - 0.04F, outerW, rail + 0.08F, -outerD + 0.04F, kScaffoldSteel);
        box(-outerW, rail, outerD - 0.04F, outerW, rail + 0.08F, outerD + 0.04F, kScaffoldSteel);
        box(-outerW - 0.04F, rail, -outerD, -outerW + 0.04F, rail + 0.08F, outerD, kScaffoldSteel);
        box(outerW - 0.04F, rail, -outerD, outerW + 0.04F, rail + 0.08F, outerD, kScaffoldSteel);
    }

    // A tower crane behind the building, away from the street, its jib
    // reaching over the building to its front and a counterweight behind; it
    // stands a few meters over the floors going up.
    const float mastZ = -(outerD + 2.5F);
    const float craneTop = top + 8.0F;
    box(-0.8F, 0.0F, mastZ - 0.8F, 0.8F, craneTop, mastZ + 0.8F, kScaffoldSteel);
    box(-0.5F, craneTop, mastZ - 0.8F, 0.5F, craneTop + 1.0F, halfD, kScaffoldSteel);
    box(-0.5F, craneTop, mastZ - 8.0F, 0.5F, craneTop + 1.0F, mastZ - 0.8F, kScaffoldSteel);
    box(-1.0F, craneTop - 2.0F, mastZ - 8.0F, 1.0F, craneTop, mastZ - 5.5F, kConcrete);
    box(0.8F, craneTop - 2.2F, mastZ - 0.8F, 2.4F, craneTop - 0.2F, mastZ + 1.2F, kScaffoldSteel);
    // The hook's cable and its load, hanging over the middle of the building.
    box(-0.05F, top + 2.0F, -0.05F, 0.05F, craneTop, 0.05F, kConcrete);
    box(-1.0F, top + 1.2F, -0.6F, 1.0F, top + 2.0F, 0.6F, kPlank);
}

}  // namespace mechapunk
