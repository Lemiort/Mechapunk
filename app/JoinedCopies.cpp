// REQ-155
// See JoinedCopies.hpp.

#include "JoinedCopies.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace mechapunk {

ModelData JoinedCopies(const ModelData& model, std::span<const Socket> places) {
    ModelData joined;
    joined.vertices.reserve(model.vertices.size() * places.size());
    for (const Socket& place : places) {
        // Half a turn about the upright axis for one that faces back.
        const float turn = place.facesBack ? -1.0F : 1.0F;
        for (ModelVertex vertex : model.vertices) {
            vertex.position = {(vertex.position[0] * turn) + place.offset.x, vertex.position[1] + place.offset.y,
                               (vertex.position[2] * turn) + place.offset.z};
            for (const std::size_t axis : {std::size_t{0}, std::size_t{2}}) {
                vertex.normal.at(axis) *= turn;
                vertex.tangent.at(axis) *= turn;
            }
            joined.vertices.push_back(vertex);
        }
    }
    const auto append = [&](std::span<const IndexRange> ranges) {
        const auto first = static_cast<std::uint32_t>(joined.indices.size());
        for (std::size_t copy = 0; copy < places.size(); ++copy) {
            const auto base = static_cast<std::uint32_t>(copy * model.vertices.size());
            for (const IndexRange& range : ranges) {
                for (const std::uint32_t index : std::span(model.indices).subspan(range.firstIndex, range.indexCount)) {
                    joined.indices.push_back(base + index);
                }
            }
        }
        return IndexRange{.firstIndex = first, .indexCount = static_cast<std::uint32_t>(joined.indices.size()) - first};
    };
    // The original ends where the first simpler level begins.
    std::uint32_t original = static_cast<std::uint32_t>(model.indices.size());
    for (const ModelLod& lod : model.lods) {
        for (const IndexRange& range : lod.parts) {
            original = std::min(original, range.firstIndex);
        }
    }
    const std::vector<IndexRange> whole{{.firstIndex = 0, .indexCount = original}};
    const IndexRange all = append(whole);
    joined.parts.push_back({.material = {}, .firstIndex = all.firstIndex, .indexCount = all.indexCount});
    for (const ModelLod& lod : model.lods) {
        joined.lods.push_back({.error = lod.error, .parts = {append(lod.parts)}});
    }
    return joined;
}

}  // namespace mechapunk
