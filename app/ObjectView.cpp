// REQ-260

#include "ObjectView.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <utility>

#include <glm/common.hpp>

#include <spdlog/spdlog.h>

#include "Light.hpp"
#include "LooseParts.hpp"
#include "PlaceholderItems.hpp"
#include "StreetLamp.hpp"
#include "TrainLights.hpp"

namespace mechapunk {

namespace {

using glm::vec3;

constexpr vec3 kHidden{0.0F, -1000.0F, 0.0F};

// Small, middle and big parks, in meters.
constexpr std::array<std::array<std::int32_t, 2>, 3> kParks{{{24, 14}, {40, 24}, {80, 32}}};

}  // namespace

ObjectView::ObjectView(RenderAssets& assets, Scene& scene, ModelCache& models, float unitsPerMeter)
    : assets_(assets), scene_(scene), models_(models), unitsPerMeter_(unitsPerMeter),
      robot_(assets, unitsPerMeter, "robots"), lamp_(scene.GetSpotLights().size()), beams_(lamp_ + 1), saloons_(scene.GetPointLights().size()) {
    // A spot's strength is set by the height it is made at, so it is made at
    // the height the bulb hangs, not where it waits.
    scene_.AddSpotLight(StreetLampSpot(kStreetLampBulbMeters * unitsPerMeter));
    for (int car = 0; car < 2; ++car) {
        scene_.AddSpotLight(SpotLight(0.0F, kHidden.y, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, kHidden.y, 0.0F,
                                      kHeadlampCutoff, WorldIntensity(0.0F)));
        scene_.AddPointLight(PointLight(0.0F, kHidden.y, 0.0F, 0.0F, 0.0F, 0.0F, WorldIntensity(kLampPower)));
    }
    LightTrain(0.0F);
}

void ObjectView::LightTrain(float night) {
    for (std::size_t car = 0; car < 2; ++car) {
        SpotLight& beam = scene_.GetSpotLights()[beams_ + car];
        if (night > 0.0F && car < trainLamps_.beams.size()) {
            const vec3 from = trainLamps_.beams[car].headlamp * unitsPerMeter_;
            const vec3 to = trainLamps_.beams[car].beamTarget * unitsPerMeter_;
            beam.SetPos(from);
            beam.SetTarget(to);
            // As bright half way down the beam as CityLights makes it.
            beam.SetIntensity(WorldIntensity(glm::dot(to - from, to - from) * 0.25F));
            beam.SetColor(LinearColor(kHeadlampColor) * night);
        } else {
            beam.SetPos(kHidden);
            beam.SetTarget(kHidden);
            beam.SetColor(vec3(0.0F));
        }
        PointLight& saloon = scene_.GetPointLights()[saloons_ + car];
        const bool lit = night > 0.0F && car < trainLamps_.saloons.size();
        saloon.SetPos(lit ? trainLamps_.saloons[car] * unitsPerMeter_ : kHidden);
        saloon.SetColor(lit ? LinearColor(kSaloonLampColor) * night : vec3(0.0F));
    }
}

bool ObjectView::Offers(const Object& object) {
    switch (object.kind) {
        case ObjectKind::Building:
        case ObjectKind::Ornament:
        case ObjectKind::Prop:
        case ObjectKind::Park:
        case ObjectKind::Sign:
        case ObjectKind::Item:
        case ObjectKind::Train:
        case ObjectKind::Platform:
        case ObjectKind::Viaduct:
        case ObjectKind::BufferStop:
        case ObjectKind::Depot:
        case ObjectKind::Outfit:
        case ObjectKind::Design: return true;
        default: return false;
    }
}

std::vector<ObjectDraw> ObjectView::DrawsOf(const Object& object, const ObjectState& state) {
    switch (object.kind) {
        case ObjectKind::Ornament:
            return OrnamentDraws(static_cast<Ornament>(object.source), models_.Kit(),
                                 static_cast<std::uint32_t>(state.upholstery));
        case ObjectKind::Prop: return PropDraws(static_cast<PropKind>(object.source));
        case ObjectKind::Sign: return SignDraws(state.poster);
        case ObjectKind::Item: return PlaceholderDraws(static_cast<sim::ItemKind>(object.source));
        case ObjectKind::Park: {
            const auto [width, depth] = kParks.at(static_cast<std::size_t>(state.parkSize));
            sim::Pcg32 random = sim::Pcg32::FromSeed(static_cast<std::uint64_t>(state.parkSeed), 1);
            return ParkDraws({.x0 = 0, .z0 = 0, .x1 = width, .z1 = depth}, random);
        }
        case ObjectKind::Train: return TrainObjectDraws(state.train);
        case ObjectKind::Platform: return MetroObjectDraws(PlatformSample());
        case ObjectKind::Viaduct: return MetroObjectDraws(ViaductSample());
        case ObjectKind::BufferStop: return MetroObjectDraws(BufferStopSample());
        case ObjectKind::Depot:
            return MetroObjectDraws(DepotSample(state.depotRoof, static_cast<std::uint32_t>(state.depotSidings)));
        default: return {};
    }
}

std::shared_ptr<const Material> ObjectView::MaterialOf(const ObjectDraw& draw) const {
    MaterialPalette& palette = *assets_.palette;
    if (draw.poster >= 0) {
        if (std::shared_ptr<const Material> poster = palette.GetPoster(draw.poster); poster != nullptr) {
            return poster;
        }
    }
    return draw.glow == vec3(0.0F) ? palette.Get(draw.color, draw.finish, draw.pattern)
                                   : palette.GetGlowing(draw.color, draw.glow, draw.finish);
}

void ObjectView::Clear() {
    batches_.clear();
    panes_.clear();
    loose_.clear();
    lampShown_ = false;
    robotShown_ = false;
    trainLamps_ = {};
    LightTrain(0.0F);
    SpotLight& lamp = scene_.GetSpotLights()[lamp_];
    lamp.SetPos(kHidden);
    lamp.SetTarget(kHidden);
    lamp.SetColor(vec3(0.0F));
    drew_ = false;
    bounds_ = {};
}

void ObjectView::Show(const Object& object, const ObjectState& state) {
    Clear();
    if (object.kind == ObjectKind::Design) {
        ShowItem(object, state.upsideDown);
        return;
    }
    if (object.kind == ObjectKind::Outfit) {
        robot_.Show(state.robot);
        robotShown_ = true;
        // A standing robot's room, whatever it does, so the camera stays.
        bounds_ = {.minimum = {-0.5F, 0.0F, -0.5F}, .maximum = {0.5F, 1.85F, 0.5F}};
        drew_ = robot_.Ready();
        AddGrid();
        return;
    }
    const std::vector<ObjectDraw> draws = DrawsOf(object, state);
    bounds_ = BoundsOf(draws, [this](const std::string& path) {
        const Mesh* mesh = models_.Get(path);
        return mesh == nullptr ? DrawBounds{}
                               : DrawBounds{.minimum = mesh->GetBounds().min, .maximum = mesh->GetBounds().max};
    });
    // Over the middle of the ground; what hangs keeps its height, what reaches
    // below the ground is lifted onto it.
    const vec3 shift{-(bounds_.minimum.x + bounds_.maximum.x) * 0.5F, std::max(0.0F, -bounds_.minimum.y),
                     -(bounds_.minimum.z + bounds_.maximum.z) * 0.5F};
    bounds_.minimum += shift;
    bounds_.maximum += shift;
    std::map<std::pair<const Mesh*, const Material*>,
             std::pair<std::shared_ptr<const Material>, std::vector<Transform>>>
        groups;
    for (const ObjectDraw& draw : draws) {
        const Mesh* mesh = draw.mesh.empty() ? assets_.cube.get() : models_.Get(draw.mesh);
        if (mesh == nullptr) {
            continue;
        }
        Transform placed = draw.transform;
        placed.position = (placed.position + shift) * unitsPerMeter_;
        placed.scale *= unitsPerMeter_;
        std::shared_ptr<const Material> material = MaterialOf(draw);
        drew_ = true;
        if (draw.glass) {
            panes_.push_back({.mesh = mesh, .transform = placed, .material = std::move(material), .opacity = draw.opacity});
            continue;
        }
        auto& group = groups[{mesh, material.get()}];
        group.first = std::move(material);
        group.second.push_back(placed);
    }
    AddGrid();
    if (object.kind == ObjectKind::Train) {
        trainLamps_ = TrainLampsOf(state.train);
        for (vec3& saloon : trainLamps_.saloons) {
            saloon += shift;
        }
        for (CarLights& beam : trainLamps_.beams) {
            beam.headlamp += shift;
            beam.beamTarget += shift;
        }
    }
    for (auto& [key, group] : groups) {
        batches_.emplace_back(*key.first, gsl_lite::not_null{group.first}, group.second);
    }
    if (object.kind == ObjectKind::Prop && static_cast<PropKind>(object.source) == PropKind::StreetLamp) {
        lampShown_ = true;
        bulb_ = (kStreetLampBulbMeters + shift) * unitsPerMeter_;
    }
}

// REQ-295
void ObjectView::ShowItem(const Object& object, bool upsideDown) {
    if (!robot_.Ready()) {
        return;
    }
    auto item = MakeLooseItem(robot_.Catalogue(), robot_.Directory(), sim::Designs().at(object.source).name);
    if (!item) {
        spdlog::error("missing file: {}", item.error());
        return;
    }
    bounds_ = {.minimum = {-item->size.x * 0.5F, 0.0F, -item->size.z * 0.5F},
               .maximum = {item->size.x * 0.5F, item->size.y, item->size.z * 0.5F}};
    for (LoosePiece& piece : item->pieces) {
        RobotTextures textures;
        for (std::size_t kind = 0; kind < textures.size(); ++kind) {
            const std::string name = piece.entry.name + kRobotPictures[kind].suffix;
            if (!piece.entry.pictures || !std::ranges::contains(*piece.entry.pictures, name)) {
                continue;
            }
            const std::string path = (robot_.Directory() / name).string();
            if (auto image = DecodeImage(path, kRobotPictures[kind].space)) {
                textures[kind] = std::make_shared<Texture2D>(std::move(*image));
            } else {
                spdlog::error("missing file: {}", path);
                drew_ = false;
                return;
            }
        }
        LooseMesh loose;
        loose.material = MakeRobotMaterial(*assets_.palette, piece.entry, textures);
        loose.mesh = std::make_unique<Mesh>(gsl_lite::not_null<std::shared_ptr<Material>>(loose.material),
                                            std::move(piece.model));
        // Turned over, it still stands on the ground over its place.
        loose.transform = {.position = {0.0F, upsideDown ? item->size.y * unitsPerMeter_ : 0.0F, 0.0F},
                           .rotationDegrees = {upsideDown ? 180.0F : 0.0F, 0.0F, 0.0F},
                           .scale = vec3(unitsPerMeter_)};
        loose_.push_back(std::move(loose));
    }
    drew_ = !loose_.empty();
    AddGrid();
}

// The ground: a dark plate with a line every meter and a stronger one every
// five.
void ObjectView::AddGrid() {
    const float reach = std::ceil(std::max({bounds_.maximum.x, bounds_.maximum.z, 1.0F})) + 4.0F;
    std::map<const Material*, std::pair<std::shared_ptr<const Material>, std::vector<Transform>>> lines;
    const auto box = [&](vec3 centre, vec3 size, std::shared_ptr<const Material> material) {
        auto& group = lines[material.get()];
        group.first = std::move(material);
        group.second.push_back({.position = centre * unitsPerMeter_, .rotationDegrees = vec3(0.0F),
                                .scale = size * unitsPerMeter_});
    };
    MaterialPalette& palette = *assets_.palette;
    box({0.0F, -0.22F, 0.0F}, {2.0F * reach, 0.2F, 2.0F * reach}, palette.Get(vec3{0.09F, 0.09F, 0.1F}));
    for (float at = -reach; at <= reach; at += 1.0F) {
        const bool major = static_cast<int>(at) % 5 == 0;
        const vec3 color = major ? vec3{0.2F, 0.32F, 0.36F} : vec3{0.09F, 0.12F, 0.14F};
        const auto material = palette.GetGlowing(color, color * 0.6F);
        const float width = major ? 0.02F : 0.01F;
        box({at, -0.02F, 0.0F}, {width, 0.002F, 2.0F * reach}, material);
        box({0.0F, -0.02F, at}, {2.0F * reach, 0.002F, width}, material);
    }
    for (auto& [key, group] : lines) {
        batches_.emplace_back(*assets_.cube, gsl_lite::not_null{group.first}, group.second);
    }
}

void ObjectView::Submit(RenderQueue& queue, float daylight, const Camera& camera, float seconds) {
    if (robotShown_) {
        robot_.Submit(queue, camera, seconds);
    }
    SpotLight& lamp = scene_.GetSpotLights()[lamp_];
    const bool lit = lampShown_ && daylight < 1.0F;
    lamp.SetPos(lampShown_ ? bulb_ : kHidden);
    lamp.SetTarget(lit ? vec3{bulb_.x, 0.0F, bulb_.z} : lampShown_ ? bulb_ : kHidden);
    lamp.SetColor(lit ? LinearColor(kStreetLampColor) * (1.0F - daylight) : vec3(0.0F));
    LightTrain(1.0F - daylight);
    for (const MeshBatch& batch : batches_) {
        queue.SubmitOpaqueBatch(batch);
    }
    for (const LooseMesh& loose : loose_) {
        queue.SubmitOpaqueMesh(*loose.mesh, loose.transform, loose.material);
    }
    for (const Pane& pane : panes_) {
        queue.SubmitTransparentMesh(*pane.mesh, pane.transform, pane.material, pane.opacity);
    }
}

}  // namespace mechapunk
