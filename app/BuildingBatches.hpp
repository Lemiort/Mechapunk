#pragma once

// REQ-286
// The outside of every finished building as static batches of its own, split so
// that one further away is drawn without its trim (BuildingLevel.hpp;
// specs/005-building-lod/data-model.md "BuildingBatches"). And batches for the
// rest of the city's statics.

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "Bounds.hpp"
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
    void Remove(std::uint64_t building) { entries_.erase(building); }
    // Queues every building but the open one, seen from `eye`.
    void Submit(RenderQueue& queue, glm::vec3 eye, float unitsPerMeter, std::uint64_t open);
    static void Submit(RenderQueue& queue, const Entry& entry, PartsDrawn parts);

    [[nodiscard]] const std::map<std::uint64_t, Entry>& Entries() const { return entries_; }

private:
    std::map<std::uint64_t, Entry> entries_;
};

}  // namespace mechapunk
