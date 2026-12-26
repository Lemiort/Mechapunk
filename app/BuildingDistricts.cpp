// REQ-289
// See BuildingDistricts.hpp.

#include "BuildingDistricts.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <tuple>

#include <glm/geometric.hpp>

#include "BuildingBatches.hpp"
#include "FacadeLook.hpp"

namespace mechapunk {
namespace {

using glm::vec3;

// How SimpleFacade.fsh's wall attribute packs its numbers.
constexpr std::uint32_t kWayStep = 1024;
constexpr std::uint32_t kRoomStep = 4096;
constexpr float kSizeStep = 4096.0F;

// The corners of the form's walls in the world, four a wall; its windows start
// at `firstCell` of the window map.
std::vector<ModelVertex> WallsOf(const SimpleForm& form, const Placement& placement, std::uint32_t firstCell) {
    std::vector<ModelVertex> vertices;
    vertices.reserve(form.walls.size() * 4);
    for (const SimpleWall& simple : form.walls) {
        const FacadeWall& wall = simple.wall;
        const std::uint32_t rows = wall.endFloor - wall.firstFloor;
        const auto cells = static_cast<float>(wall.cells);
        const vec3 normal = placement.Turned(wall.outward);
        // Which of the building's own ways it faces: +z, -z, +x, -x.
        const std::uint32_t way = wall.outward.z > 0.5F ? 0 : wall.outward.z < -0.5F ? 1 : wall.outward.x > 0.5F ? 2 : 3;
        const std::array<float, 4> tag{
            static_cast<float>(simple.tile + (kWayStep * way) + (kRoomStep * static_cast<std::uint32_t>(wall.kind.room))),
            static_cast<float>(firstCell + simple.firstCell),
            // With a cell's width and height in centimetres.
            cells + (kSizeStep * std::round(glm::distance(wall.left, wall.right) / cells * 100.0F)),
            static_cast<float>(rows) + (kSizeStep * std::round(wall.floorHeight * 100.0F))};
        for (const auto& [corner, u, v] : {std::tuple{wall.left, 0.0F, 0U}, std::tuple{wall.right, cells, 0U},
                                           std::tuple{wall.right, cells, rows}, std::tuple{wall.left, 0.0F, rows}}) {
            const vec3 at = placement.ToWorld(corner + vec3{0.0F, static_cast<float>(wall.firstFloor + v) * wall.floorHeight, 0.0F});
            vertices.push_back({.position = {at.x, at.y, at.z},
                                .normal = {normal.x, normal.y, normal.z},
                                .uv = {u, static_cast<float>(v)},
                                .tangent = tag});
        }
    }
    return vertices;
}

}  // namespace

DistrictPlan::Square DistrictPlan::SquareOf(vec3 middle) const {
    return {static_cast<int>(std::floor(middle.x / size_)), static_cast<int>(std::floor(middle.z / size_))};
}

float DistrictPlan::DistanceTo(Square square, vec3 eye) const {
    const vec3 low{static_cast<float>(square.first) * size_, 0.0F, static_cast<float>(square.second) * size_};
    return DistanceToBox(eye, low, low + vec3{size_, 0.0F, size_});
}

void DistrictPlan::Add(std::uint64_t building, vec3 middle) {
    Remove(building);
    places_[building] = {.square = SquareOf(middle)};
}

void DistrictPlan::Remove(std::uint64_t building) {
    const auto place = places_.find(building);
    if (place == places_.end()) {
        return;
    }
    if (const auto district = districts_.find(place->second.square); district != districts_.end()) {
        district->second.waiting.erase(building);
        if (district->second.simple.erase(building) > 0) {
            district->second.now = true;
        }
    }
    places_.erase(place);
}

void DistrictPlan::Want(std::uint64_t building, bool simple, bool atOnce) {
    Place& place = places_.at(building);
    if (place.wanted == simple) {
        // Already waiting, but may be in more of a hurry now.
        if (place.simple != simple && atOnce) {
            districts_[place.square].now = true;
        }
        return;
    }
    place.wanted = simple;
    District& district = districts_[place.square];
    if (place.simple == simple) {
        district.waiting.erase(building);
        return;
    }
    district.waiting.insert(building);
    district.now = district.now || atOnce;
}

bool DistrictPlan::IsSimple(std::uint64_t building) const {
    const auto place = places_.find(building);
    return place != places_.end() && place->second.simple;
}

DistrictPlan::Work DistrictPlan::Update(vec3 eye, bool everything, double budget, const Make& make) {
    Work work;
    const auto remake = [&](Square square, District& district) {
        for (const std::uint64_t building : district.waiting) {
            Place& place = places_.at(building);
            place.simple = place.wanted;
            if (place.simple) {
                district.simple.insert(building);
            } else {
                district.simple.erase(building);
            }
        }
        district.waiting.clear();
        district.now = false;
        district.cost = make(square, district.simple);
        ++work.districts;
        work.milliseconds += district.cost;
        work.longest = std::max(work.longest, district.cost);
    };
    std::vector<std::pair<float, Square>> later;
    for (auto& [square, district] : districts_) {
        if (district.now || (everything && !district.waiting.empty())) {
            remake(square, district);
        } else if (!district.waiting.empty()) {
            later.emplace_back(DistanceTo(square, eye), square);
        }
    }
    std::ranges::sort(later);
    for (const auto& [distance, square] : later) {
        District& district = districts_.at(square);
        // One is always made, so that none waits for ever.
        if (work.districts > 0 && work.milliseconds + district.cost > budget) {
            break;
        }
        remake(square, district);
    }
    std::erase_if(districts_, [](const auto& one) { return one.second.simple.empty() && one.second.waiting.empty() && !one.second.now; });
    return work;
}

BuildingDistricts::BuildingDistricts(std::shared_ptr<FacadeLook> look, float unitsPerMeter)
    : look_(std::move(look)), plan_(kDistrictMeters * unitsPerMeter) {}

BuildingDistricts::~BuildingDistricts() {
    for (const auto& [building, parts] : parts_) {
        look_->RemoveWindows(parts.firstCell, parts.cells);
    }
}

void BuildingDistricts::Set(std::uint64_t building, const SimpleForm& form, const Placement& placement,
                            std::span<const StaticCopy> boxes) {
    Remove(building);
    Parts parts{.cells = static_cast<std::uint32_t>(form.windows.size())};
    parts.firstCell = look_->AddWindows(form.windows);
    parts.walls = WallsOf(form, placement, parts.firstCell);
    struct Copies {
        std::shared_ptr<const Material> material;
        std::vector<Transform> transforms;
    };
    std::map<std::pair<const Mesh*, const Material*>, Copies> groups;
    for (const StaticCopy& copy : boxes) {
        Copies& group = groups[{copy.mesh, copy.material.get()}];
        group.material = copy.material;
        group.transforms.push_back(copy.transform);
    }
    for (const auto& [key, group] : groups) {
        parts.boxes.push_back({.mesh = key.first,
                               .material = group.material,
                               .copies = BuildMeshBatchData(key.first->GetBounds(), group.transforms)});
    }
    parts_.insert_or_assign(building, std::move(parts));
    plan_.Add(building, placement.center);
}

void BuildingDistricts::Remove(std::uint64_t building) {
    if (const auto parts = parts_.find(building); parts != parts_.end()) {
        look_->RemoveWindows(parts->second.firstCell, parts->second.cells);
        parts_.erase(parts);
        plan_.Remove(building);
    }
}

DistrictPlan::Work BuildingDistricts::Update(vec3 eye, bool everything) {
    return plan_.Update(eye, everything, kLevelBudget, [this](DistrictPlan::Square square, const DistrictPlan::Buildings& buildings) {
        return Make(square, buildings);
    });
}

double BuildingDistricts::Make(DistrictPlan::Square square, const DistrictPlan::Buildings& buildings) {
    const auto start = std::chrono::steady_clock::now();
    if (buildings.empty()) {
        meshes_.erase(square);
    } else {
        ModelData walls;
        std::map<std::pair<const Mesh*, const Material*>, Group> groups;
        for (const std::uint64_t building : buildings) {
            const Parts& parts = parts_.at(building);
            walls.vertices.insert(walls.vertices.end(), parts.walls.begin(), parts.walls.end());
            for (const Group& part : parts.boxes) {
                Group& group = groups[{part.mesh, part.material.get()}];
                if (group.mesh == nullptr) {
                    group = part;
                    continue;
                }
                MeshBatchData& all = group.copies;
                all.instances.insert(all.instances.end(), part.copies.instances.begin(), part.copies.instances.end());
                all.bounds.Grow(part.copies.bounds);
                all.largestScale = std::max(all.largestScale, part.copies.largestScale);
            }
        }
        walls.indices.reserve(walls.vertices.size() / 4 * 6);
        for (std::uint32_t quad = 0; quad < walls.vertices.size(); quad += 4) {
            for (const std::uint32_t corner : {0U, 1U, 2U, 0U, 2U, 3U}) {
                walls.indices.push_back(quad + corner);
            }
        }
        Meshes meshes;
        if (!walls.indices.empty()) {
            meshes.walls = std::make_unique<Mesh>(gsl_lite::not_null{look_->Walls()}, std::move(walls));
        }
        meshes.boxes.reserve(groups.size());
        for (const auto& [key, group] : groups) {
            meshes.boxes.emplace_back(*group.mesh, gsl_lite::not_null{group.material}, group.copies);
        }
        meshes_.insert_or_assign(square, std::move(meshes));
    }
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
}

void BuildingDistricts::Submit(RenderQueue& queue) const {
    for (const auto& [square, meshes] : meshes_) {
        if (meshes.walls != nullptr) {
            queue.SubmitOpaqueMesh(*meshes.walls, Transform{}, look_->Walls());
        }
        for (const MeshBatch& batch : meshes.boxes) {
            queue.SubmitOpaqueBatch(batch);
        }
    }
}

}  // namespace mechapunk
