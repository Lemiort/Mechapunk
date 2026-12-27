// REQ-295
#include "LooseParts.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>
#include <limits>

#include <glm/common.hpp>

namespace mechapunk {
namespace {

constexpr std::array<std::string_view, 4> kStyles{"Standard", "Heavy", "Light", "Feminine"};

// A garment has a fit for each body style: the plain one where there is one,
// else the first of a style. A body part has the one for any.
std::size_t PlainFit(const std::vector<std::string>& fits) {
    for (const std::string_view wanted : {std::string_view{"Any"}, kStyles[0], kStyles[1], kStyles[2], kStyles[3]}) {
        if (const auto found = std::ranges::find(fits, wanted); found != fits.end()) {
            return static_cast<std::size_t>(found - fits.begin());
        }
    }
    for (const std::string_view style : kStyles) {
        const auto found = std::ranges::find_if(fits, [&](const std::string& fit) { return fit.starts_with(style); });
        if (found != fits.end()) {
            return static_cast<std::size_t>(found - fits.begin());
        }
    }
    return 0;
}

ModelData PlainMesh(const RobotPartFile& file, const RobotFit& fit) {
    ModelData model;
    model.vertices.reserve(file.uvs.size());
    for (std::size_t vertex = 0; vertex < file.uvs.size(); ++vertex) {
        const glm::vec3& position = fit.positions[vertex];
        const glm::vec3& normal = fit.normals[vertex];
        const glm::vec4& tangent = fit.tangents[vertex];
        model.vertices.push_back({.position = {position.x, position.y, position.z},
                                  .normal = {normal.x, normal.y, normal.z},
                                  .uv = {file.uvs[vertex].x, file.uvs[vertex].y},
                                  .tangent = {tangent.x, tangent.y, tangent.z, tangent.w}});
    }
    model.indices = file.indices;
    for (std::size_t level = 1; level < file.levels.size(); ++level) {
        // A part's levels end where it has none: it keeps the one before.
        if (file.levels[level].indexCount == 0) {
            break;
        }
        ModelLod lod;
        lod.error = RobotLevelError(level);
        lod.parts.push_back({file.levels[level].firstIndex, file.levels[level].indexCount});
        model.lods.push_back(std::move(lod));
    }
    // The first level is what is drawn close by.
    model.parts.push_back({.material = {}, .firstIndex = file.levels[0].firstIndex,
                           .indexCount = file.levels[0].indexCount});
    return model;
}

}  // namespace

std::expected<LooseItem, std::string> MakeLooseItem(const RobotCatalogue& catalogue,
                                                    const std::filesystem::path& directory, std::string_view design) {
    if (!catalogue.designs || !catalogue.designs->contains(std::string{design})) {
        return std::unexpected(std::format("the catalogue has no design \"{}\"", design));
    }
    LooseItem item;
    for (const std::string& name : catalogue.designs->at(std::string{design})) {
        const auto entry = std::ranges::find(catalogue.parts, name, &RobotCataloguePart::name);
        if (entry == catalogue.parts.end()) {
            return std::unexpected(std::format("the catalogue has no part \"{}\"", name));
        }
        const auto file = ReadRobotPartFile(directory / entry->file, catalogue.joints.size());
        if (!file) {
            return std::unexpected(std::format("{}: {}", entry->file, file.error()));
        }
        const std::size_t fit = PlainFit(entry->fits);
        if (file->levels.empty() || fit >= file->fits.size()) {
            return std::unexpected(std::format("{}: no geometry", entry->file));
        }
        item.pieces.push_back({.entry = *entry, .model = PlainMesh(*file, file->fits[fit])});
    }

    // The box round what is drawn close by.
    glm::vec3 low{std::numeric_limits<float>::max()};
    glm::vec3 high{std::numeric_limits<float>::lowest()};
    for (const LoosePiece& piece : item.pieces) {
        const ModelPart& part = piece.model.parts.front();
        for (std::size_t index = part.firstIndex; index < part.firstIndex + part.indexCount; ++index) {
            const auto& position = piece.model.vertices[piece.model.indices[index]].position;
            const glm::vec3 point{position[0], position[1], position[2]};
            low = glm::min(low, point);
            high = glm::max(high, point);
        }
    }
    if (low.x > high.x) {
        return std::unexpected(std::format("the design \"{}\" has no triangles", design));
    }
    item.shift = {-(low.x + high.x) * 0.5F, -low.y, -(low.z + high.z) * 0.5F};
    item.size = high - low;
    for (LoosePiece& piece : item.pieces) {
        for (ModelVertex& vertex : piece.model.vertices) {
            for (int axis = 0; axis < 3; ++axis) {
                vertex.position[static_cast<std::size_t>(axis)] += item.shift[axis];
            }
        }
    }
    return item;
}

}  // namespace mechapunk
