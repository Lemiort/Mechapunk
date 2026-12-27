#pragma once

// REQ-290
// The metro's viaducts and rails as static batches by square of the city, so
// that squares out of view are skipped and a viaduct far away is drawn as plain
// beams (InfraLook.hpp, BeamOf; specs/005-building-lod/data-model.md "Metro cells").

#include <cstdint>
#include <map>
#include <optional>
#include <utility>
#include <vector>

#include "Bounds.hpp"
#include "BuildingBatches.hpp"
#include "BuildingLevel.hpp"
#include "MeshBatch.hpp"
#include "RenderQueue.hpp"

namespace mechapunk {

struct BuildingTrial;

class TrackCells {
public:
    // Forgets everything, for track that is laid anew.
    void Clear();
    // `fromAfar` takes the place of `copy` in far views; without one `copy` stays.
    void Add(StaticCopy copy, std::optional<StaticCopy> fromAfar, float unitsPerMeter);
    // Makes the batches of what was added.
    void Batch();
    void Submit(RenderQueue& queue, glm::vec3 eye, float unitsPerMeter);
    // Off to compare a viaduct with its beams (tools/building_trial).
    bool beams{true};

private:
    friend struct BuildingTrial;  // REQ-259: tools/building_trial
    struct Cell {
        std::vector<StaticCopy> nearCopies;
        std::vector<StaticCopy> farCopies;
        std::vector<StaticCopy> alwaysCopies;
        std::vector<MeshBatch> close;
        std::vector<MeshBatch> distant;
        std::vector<MeshBatch> always;
        Bounds box;
        std::optional<BuildingLevel> level;
    };
    std::map<std::pair<std::int64_t, std::int64_t>, Cell> cells_;
};

}  // namespace mechapunk
