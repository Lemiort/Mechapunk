#pragma once

// REQ-286
// The outside of every finished building as static batches of its own, split so
// that one further away is drawn without its trim (BuildingLevel.hpp;
// specs/005-building-lod/data-model.md "BuildingBatches"), and one far away by
// its district instead (BuildingDistricts.hpp). And batches for the rest of the
// city's statics.

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "Bounds.hpp"
#include "BuildingDistricts.hpp"
#include "BuildingKit.hpp"
#include "BuildingLevel.hpp"
#include "Material.hpp"
#include "Mesh.hpp"
#include "MeshBatch.hpp"
#include "RenderQueue.hpp"
#include "Transform.hpp"

namespace mechapunk {

// A mesh that never moves.
struct StaticCopy {
    const Mesh* mesh{};
    Transform transform;
    std::shared_ptr<const Material> material;
};

// One batch for each mesh and material.
[[nodiscard]] std::vector<MeshBatch> BatchCopies(std::span<const StaticCopy> copies);

// Takes the pieces only the full level draws out of `pieces`, GenerateBuilding's
// for `params`: the frames of windows and other trim. Frames that stand on a
// roof, such as masts, stay: they are seen against the sky.
[[nodiscard]] std::vector<KitPiece> TakeDetail(const KitParams& params, std::vector<KitPiece>& pieces);

// Whether the piece is a mast, a tank's legs or the like, on the roof of the
// highest of `masses` under it.
[[nodiscard]] bool StandsOnRoof(const KitParams& params, std::span<const Mass> masses, const KitPiece& piece);

// Which of a building's batches are drawn: none while it is open.
struct PartsDrawn {
    bool always{};
    bool detail{};
    bool operator==(const PartsDrawn&) const = default;
};
[[nodiscard]] PartsDrawn PartsAt(BuildingLevel level, bool open);

class BuildingBatches {
public:
    struct Entry {
        std::vector<MeshBatch> always;
        std::vector<MeshBatch> detail;
        Bounds box;  // Around all of it, in the world.
        std::optional<BuildingLevel> level;  // None until first drawn.
    };

    // Replaces what was drawn for the building.
    void Set(std::uint64_t building, std::span<const StaticCopy> always, std::span<const StaticCopy> detail);
    // REQ-289: gives the building, after `Set`, a simple form for far away.
    // `boxes` as BuildingDistricts::Set takes them.
    void SetSimple(const std::shared_ptr<FacadeLook>& look, std::uint64_t building, const SimpleForm& form,
                   const Placement& placement, std::span<const StaticCopy> boxes);
    void Remove(std::uint64_t building);
    // Queues every building but the open one, seen from `eye`: `Update`, then
    // `Submit`.
    void Submit(RenderQueue& queue, glm::vec3 eye, float unitsPerMeter, std::uint64_t open);
    // Chooses each building's level, and makes districts again.
    void Update(glm::vec3 eye, float unitsPerMeter, std::uint64_t open);
    // Draws the building by its district at once, wherever the camera is; for
    // pictures of it alone.
    void Simplify(std::uint64_t building);
    // Whether its district draws the building, and not its own batches.
    [[nodiscard]] bool IsSimple(std::uint64_t building) const {
        return districts_ != nullptr && districts_->Plan().IsSimple(building);
    }
    static void Submit(RenderQueue& queue, const Entry& entry, PartsDrawn parts);

    [[nodiscard]] const std::map<std::uint64_t, Entry>& Entries() const { return entries_; }
    // None while no building has a simple form.
    [[nodiscard]] const BuildingDistricts* Districts() const { return districts_.get(); }
    // What the last `Submit` spent on districts.
    [[nodiscard]] const DistrictPlan::Work& LastWork() const { return work_; }

private:
    std::map<std::uint64_t, Entry> entries_;
    std::unique_ptr<BuildingDistricts> districts_;
    std::optional<glm::vec3> eye_;  // Of the last picture.
    DistrictPlan::Work work_;
};

}  // namespace mechapunk
