#pragma once

// REQ-289
// Simple buildings, joined into a few meshes for each square of the city, a
// district (specs/005-building-lod/data-model.md "District", research.md R6
// and R7). A change to a building shows in the next picture; one that only
// changes its level may wait, and keeps its old look until its district is made
// again.

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <span>
#include <utility>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "Mesh.hpp"
#include "MeshBatch.hpp"
#include "RenderQueue.hpp"
#include "SimpleBuilding.hpp"

namespace mechapunk {

class FacadeLook;
struct StaticCopy;

inline constexpr float kDistrictMeters = 400.0F;
// For changes of level alone, in milliseconds a picture.
inline constexpr double kLevelBudget = 2.0;

// Which buildings are simple, and which districts are to be made again. No
// graphics card is needed here.
class DistrictPlan {
public:
    using Square = std::pair<int, int>;
    using Buildings = std::set<std::uint64_t>;  // In id order.
    // Makes a district from these buildings and says how long that took, in
    // milliseconds. No buildings: the district is dropped.
    using Make = std::function<double(Square, const Buildings&)>;
    struct Work {
        std::size_t districts{};
        double milliseconds{};
        double longest{};
    };

    explicit DistrictPlan(float size) : size_(size) {}

    // A new building, or a changed one in place of the old; not simple yet.
    void Add(std::uint64_t building, glm::vec3 middle);
    void Remove(std::uint64_t building);
    [[nodiscard]] bool Has(std::uint64_t building) const { return places_.contains(building); }
    // Says how the building is to be drawn; `atOnce` when more than its
    // distance changed.
    void Want(std::uint64_t building, bool simple, bool atOnce);
    // Whether its district shows it now.
    [[nodiscard]] bool IsSimple(std::uint64_t building) const;
    [[nodiscard]] Square SquareOf(glm::vec3 middle) const;

    // Makes the districts that cannot wait, then the others, nearest to `eye`
    // first, while `budget` lasts; with `everything` all of them.
    Work Update(glm::vec3 eye, bool everything, double budget, const Make& make);

private:
    struct Place {
        Square square;
        bool simple{false};
        bool wanted{false};
    };
    struct District {
        Buildings simple;
        std::set<std::uint64_t> waiting;  // Wanted otherwise than drawn.
        bool now{false};
        double cost{0.0};  // Of the last time it was made.
    };
    [[nodiscard]] float DistanceTo(Square square, glm::vec3 eye) const;

    float size_;
    std::map<std::uint64_t, Place> places_;
    std::map<Square, District> districts_;
};

// The meshes. Must be created and destroyed while the OpenGL context is
// current.
class BuildingDistricts {
public:
    BuildingDistricts(std::shared_ptr<FacadeLook> look, float unitsPerMeter);
    ~BuildingDistricts();
    BuildingDistricts(const BuildingDistricts&) = delete;
    BuildingDistricts& operator=(const BuildingDistricts&) = delete;

    // `boxes` are the form's boxes, lights and loose panes in the world.
    void Set(std::uint64_t building, const SimpleForm& form, const Placement& placement, std::span<const StaticCopy> boxes);
    void Remove(std::uint64_t building);
    [[nodiscard]] DistrictPlan& Plan() { return plan_; }
    [[nodiscard]] const DistrictPlan& Plan() const { return plan_; }
    DistrictPlan::Work Update(glm::vec3 eye, bool everything);
    void Submit(RenderQueue& queue) const;

private:
    struct Group {
        const Mesh* mesh{};
        std::shared_ptr<const Material> material;
        MeshBatchData copies;
    };
    // A building ready to be joined with others.
    struct Parts {
        std::vector<ModelVertex> walls;  // Four a wall.
        std::vector<Group> boxes;
        std::uint32_t firstCell{};
        std::uint32_t cells{};
    };
    struct Meshes {
        std::unique_ptr<Mesh> walls;
        std::vector<MeshBatch> boxes;
    };
    double Make(DistrictPlan::Square square, const DistrictPlan::Buildings& buildings);

    std::shared_ptr<FacadeLook> look_;
    DistrictPlan plan_;
    std::map<std::uint64_t, Parts> parts_;
    std::map<DistrictPlan::Square, Meshes> meshes_;
};

}  // namespace mechapunk
