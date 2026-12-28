// REQ-286
// See BuildingBatches.hpp.

#include "BuildingBatches.hpp"

#include <algorithm>
#include <utility>

#include <glm/common.hpp>
#include <glm/geometric.hpp>

namespace mechapunk {
namespace {

// Lower frames on a roof are the edges of its hatches and lights.
constexpr float kMastMeters = 0.7F;
// A camera that moves further than this in a picture has jumped, and nobody
// sees the levels change.
constexpr float kJumpMeters = 200.0F;

}  // namespace

bool StandsOnRoof(const KitParams& params, std::span<const Mass> masses, const KitPiece& piece) {
    if (piece.ornament != Ornament::None || piece.maximum.y - piece.minimum.y < kMastMeters) {
        return false;
    }
    // Masses count from the lot's corner, pieces from its middle.
    const float x = ((piece.minimum.x + piece.maximum.x) + static_cast<float>(params.lotWidth)) * 0.5F;
    const float z = ((piece.minimum.z + piece.maximum.z) + static_cast<float>(params.lotDepth)) * 0.5F;
    // Above every block under it: a block may stand on a lower one.
    float roof = 0.0F;
    for (const Mass& mass : masses) {
        if (x > static_cast<float>(mass.x0) && x < static_cast<float>(mass.x1) && z > static_cast<float>(mass.z0) &&
            z < static_cast<float>(mass.z1)) {
            roof = std::max(roof, static_cast<float>(mass.endFloor) * params.floorHeight);
        }
    }
    return roof > 0.0F && piece.minimum.y > roof - 0.1F;
}

std::vector<MeshBatch> BatchCopies(std::span<const StaticCopy> copies) {
    struct Group {
        std::shared_ptr<const Material> material;
        std::vector<Transform> transforms;
    };
    std::map<std::pair<const Mesh*, const Material*>, Group> groups;
    for (const StaticCopy& copy : copies) {
        Group& group = groups[{copy.mesh, copy.material.get()}];
        group.material = copy.material;
        group.transforms.push_back(copy.transform);
    }
    std::vector<MeshBatch> batches;
    batches.reserve(groups.size());
    for (const auto& [key, group] : groups) {
        batches.emplace_back(*key.first, gsl_lite::not_null{group.material}, group.transforms);
    }
    return batches;
}

std::vector<KitPiece> TakeDetail(const KitParams& params, std::vector<KitPiece>& pieces) {
    const std::vector<Mass> masses = MassingOf(params);
    const auto detail = std::ranges::stable_partition(pieces, [&](const KitPiece& piece) {
        return piece.kind != PieceKind::Frame || piece.door || StandsOnRoof(params, masses, piece);
    });
    std::vector<KitPiece> taken(detail.begin(), detail.end());
    pieces.erase(detail.begin(), detail.end());
    return taken;
}

PartsDrawn PartsAt(BuildingLevel level, bool open) {
    return {.always = !open, .detail = !open && level == BuildingLevel::Full};
}

void BuildingBatches::Set(std::uint64_t building, std::span<const StaticCopy> always,
                          std::span<const StaticCopy> detail) {
    Entry entry{.always = BatchCopies(always), .detail = BatchCopies(detail)};
    bool first = true;
    for (const auto* batches : {&entry.always, &entry.detail}) {
        for (const MeshBatch& batch : *batches) {
            const Bounds& bounds = batch.GetBounds();
            entry.box.min = first ? bounds.min : glm::min(entry.box.min, bounds.min);
            entry.box.max = first ? bounds.max : glm::max(entry.box.max, bounds.max);
            first = false;
        }
    }
    entries_.insert_or_assign(building, std::move(entry));
}

// REQ-289
void BuildingBatches::SetSimple(const std::shared_ptr<FacadeLook>& look, std::uint64_t building, const SimpleForm& form,
                                const Placement& placement, std::span<const StaticCopy> boxes) {
    if (districts_ == nullptr) {
        districts_ = std::make_unique<BuildingDistricts>(look, placement.unitsPerMeter);
    }
    districts_->Set(building, form, placement, boxes);
}

void BuildingBatches::Simplify(std::uint64_t building) {
    districts_->Plan().Want(building, true, true);
    work_ = districts_->Update({}, false);
}

void BuildingBatches::Remove(std::uint64_t building) {
    entries_.erase(building);
    if (districts_ != nullptr) {
        districts_->Remove(building);
    }
}

void BuildingBatches::Update(glm::vec3 eye, float unitsPerMeter, std::uint64_t open) {
    for (auto& [building, entry] : entries_) {
        const float meters = DistanceToBox(eye, entry.box.min, entry.box.max) / unitsPerMeter;
        const bool hasSimple = districts_ != nullptr && districts_->Plan().Has(building);
        entry.level = LevelAt(meters, entry.level, hasSimple && building != open);
        if (hasSimple) {
            // An opened building leaves its district at once; one that only
            // changed its level may wait.
            districts_->Plan().Want(building, *entry.level == BuildingLevel::Simple, building == open);
        }
    }
    if (districts_ != nullptr) {
        const bool jumped = !eye_ || glm::distance(*eye_, eye) > kJumpMeters * unitsPerMeter;
        work_ = districts_->Update(eye, jumped);
    }
    eye_ = eye;
}

void BuildingBatches::Submit(RenderQueue& queue, glm::vec3 eye, float unitsPerMeter, std::uint64_t open) {
    Update(eye, unitsPerMeter, open);
    if (districts_ != nullptr) {
        districts_->Submit(queue);
    }
    // The others by their own batches, also those that wait to become simple.
    for (const auto& [building, entry] : entries_) {
        if (!IsSimple(building)) {
            Submit(queue, entry, PartsAt(*entry.level, building == open));
        }
    }
}

void BuildingBatches::Submit(RenderQueue& queue, const Entry& entry, PartsDrawn parts) {
    if (parts.always) {
        for (const MeshBatch& batch : entry.always) {
            queue.SubmitOpaqueBatch(batch);
        }
    }
    if (parts.detail) {
        for (const MeshBatch& batch : entry.detail) {
            queue.SubmitOpaqueBatch(batch);
        }
    }
}

}  // namespace mechapunk
