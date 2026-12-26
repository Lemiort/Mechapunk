// REQ-290
// See TrackCells.hpp.

#include "TrackCells.hpp"

#include <cmath>

#include <glm/common.hpp>

namespace mechapunk {
namespace {

// Small enough to skip what is behind the camera, large enough that the view of
// the whole city does not draw hundreds of batches.
constexpr float kCellMeters = 200.0F;

}  // namespace

void TrackCells::Clear() { cells_.clear(); }

void TrackCells::Add(StaticCopy copy, std::optional<StaticCopy> fromAfar, float unitsPerMeter) {
    const float size = kCellMeters * unitsPerMeter;
    Cell& cell = cells_[{static_cast<std::int64_t>(std::floor(copy.transform.position.x / size)),
                         static_cast<std::int64_t>(std::floor(copy.transform.position.z / size))}];
    if (fromAfar) {
        cell.nearCopies.push_back(std::move(copy));
        cell.farCopies.push_back(std::move(*fromAfar));
    } else {
        cell.alwaysCopies.push_back(std::move(copy));
    }
}

void TrackCells::Batch() {
    for (auto& [at, cell] : cells_) {
        cell.close = BatchCopies(cell.nearCopies);
        cell.distant = BatchCopies(cell.farCopies);
        cell.always = BatchCopies(cell.alwaysCopies);
        cell.nearCopies = {};
        cell.farCopies = {};
        cell.alwaysCopies = {};
        bool first = true;
        for (const auto* batches : {&cell.close, &cell.always}) {
            for (const MeshBatch& batch : *batches) {
                const Bounds& bounds = batch.GetBounds();
                cell.box.min = first ? bounds.min : glm::min(cell.box.min, bounds.min);
                cell.box.max = first ? bounds.max : glm::max(cell.box.max, bounds.max);
                first = false;
            }
        }
    }
}

void TrackCells::Submit(RenderQueue& queue, glm::vec3 eye, float unitsPerMeter) {
    for (auto& [at, cell] : cells_) {
        // The distances of a building with a simple form, so that a line and
        // the buildings beside it change together.
        cell.level = LevelAt(DistanceToBox(eye, cell.box.min, cell.box.max) / unitsPerMeter, cell.level, beams);
        for (const auto* batches : {cell.level == BuildingLevel::Simple ? &cell.distant : &cell.close, &cell.always}) {
            for (const MeshBatch& batch : *batches) {
                queue.SubmitOpaqueBatch(batch);
            }
        }
    }
}

}  // namespace mechapunk
