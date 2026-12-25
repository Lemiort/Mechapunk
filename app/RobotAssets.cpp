// REQ-277
#include "RobotAssets.hpp"

#include <cmath>
#include <cstring>
#include <fstream>
#include <format>
#include <iterator>
#include <map>
#include <utility>

#include <glaze/glaze.hpp>

namespace mechapunk {
namespace {

// The header: magic, version, and the four counts.
constexpr std::size_t kHeaderBytes = 24;
constexpr std::size_t kLevelBytes = 8;
// Per shared vertex: uv, four joints, four weights.
constexpr std::size_t kSharedVertexBytes = 32;
// Per fit vertex: position, normal, tangent.
constexpr std::size_t kFitVertexBytes = 40;
// Weights add up to 1 within this.
constexpr float kWeightTolerance = 1.0e-3F;

// The cursor over a part file's bytes. Every read is in range: the file's
// size was checked against the header's counts before the first read. The
// values are read little-endian, as contracts/robot-assets.md sets and the
// game's machines are.
class FileCursor {
public:
    explicit FileCursor(std::string_view bytes) : bytes_(bytes) {}

    [[nodiscard]] std::uint32_t U32() {
        std::uint32_t value{};
        std::memcpy(&value, bytes_.data() + offset_, sizeof(value));
        offset_ += sizeof(value);
        return value;
    }

    [[nodiscard]] std::uint16_t U16() {
        std::uint16_t value{};
        std::memcpy(&value, bytes_.data() + offset_, sizeof(value));
        offset_ += sizeof(value);
        return value;
    }

    [[nodiscard]] float F32() {
        float value{};
        std::memcpy(&value, bytes_.data() + offset_, sizeof(value));
        offset_ += sizeof(value);
        return value;
    }

    [[nodiscard]] glm::vec2 Vec2() {
        return {F32(), F32()};
    }
    [[nodiscard]] glm::vec3 Vec3() {
        return {F32(), F32(), F32()};
    }
    [[nodiscard]] glm::vec4 Vec4() {
        return {F32(), F32(), F32(), F32()};
    }

    // The four bytes of the magic.
    [[nodiscard]] std::string_view Take(std::size_t count) {
        const std::string_view view(bytes_.data() + offset_, count);
        offset_ += count;
        return view;
    }

private:
    std::string_view bytes_;
    std::size_t offset_{};
};

}  // namespace

std::expected<RobotPartFile, std::string> ReadRobotPartFile(
    const std::filesystem::path& path, std::size_t jointCount) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        return std::unexpected(std::format("cannot open '{}'", path.string()));
    }
    const std::string bytes((std::istreambuf_iterator<char>(file)),
                            std::istreambuf_iterator<char>());
    FileCursor cursor(bytes);

    if (bytes.size() < kHeaderBytes) {
        return std::unexpected(std::format(
            "is cut off: {} bytes, the header needs at least {}",
            bytes.size(), kHeaderBytes));
    }
    if (cursor.Take(4) != "MPRT") {
        return std::unexpected("is not a robot part file");
    }
    const std::uint32_t version = cursor.U32();
    if (version != kRobotPartFileVersion) {
        return std::unexpected(std::format("has version {}; the game reads "
                                           "version {}",
                                           version, kRobotPartFileVersion));
    }
    const std::uint32_t vertexCount = cursor.U32();
    const std::uint32_t indexCount = cursor.U32();
    const std::uint32_t fitCount = cursor.U32();
    const std::uint32_t levelCount = cursor.U32();
    if (levelCount != kRobotLevelCount) {
        return std::unexpected(std::format("has {} levels; the game reads {}",
                                           levelCount, kRobotLevelCount));
    }

    // No count can exceed the file's size; this also keeps the sum below
    // from overflowing.
    if (vertexCount == 0 || fitCount == 0 || vertexCount > bytes.size() ||
        indexCount > bytes.size() || fitCount > bytes.size()) {
        return std::unexpected(std::format(
            "has counts its {} bytes cannot hold: {} vertices, {} indices, "
            "{} fits",
            bytes.size(), vertexCount, indexCount, fitCount));
    }

    // The whole file, block by block, as the header asks for it: a shorter
    // file is cut off, a longer one no longer carries the format it claims.
    const std::uint64_t asked =
        kHeaderBytes +
        std::uint64_t(levelCount) * kLevelBytes +
        std::uint64_t(vertexCount) * kSharedVertexBytes +
        std::uint64_t(indexCount) * sizeof(std::uint32_t) +
        std::uint64_t(fitCount) * vertexCount * kFitVertexBytes;
    if (bytes.size() != asked) {
        return std::unexpected(std::format(
            "is cut off: {} bytes, the header asks for {}", bytes.size(),
            asked));
    }

    RobotPartFile part;
    part.levels.reserve(levelCount);
    // The levels the part has follow one another and fill the indices: NEE
    // takes level 0 to end where the first later level starts.
    std::uint64_t nextFirst = 0;
    for (std::uint32_t level = 0; level < levelCount; ++level) {
        const std::uint32_t firstIndex = cursor.U32();
        const std::uint32_t count = cursor.U32();
        if (level == 0 && count == 0) {
            return std::unexpected("has no geometry at level 0");
        }
        if (count > 0) {
            if (firstIndex != nextFirst) {
                return std::unexpected(std::format(
                    "level {} starts at index {}, not at {}", level,
                    firstIndex, nextFirst));
            }
            if (std::uint64_t(firstIndex) + count > indexCount) {
                return std::unexpected(std::format(
                    "level {} reaches past the file's {} indices", level,
                    indexCount));
            }
            if (count % 3 != 0) {
                return std::unexpected(std::format(
                    "level {} is not whole triangles", level));
            }
        }
        nextFirst += count;
        part.levels.push_back({firstIndex, count});
    }
    if (nextFirst != indexCount) {
        return std::unexpected(std::format(
            "has levels covering {} of its {} indices", nextFirst,
            indexCount));
    }

    part.uvs.reserve(vertexCount);
    part.skin.reserve(vertexCount);
    for (std::uint32_t vertex = 0; vertex < vertexCount; ++vertex) {
        part.uvs.push_back(cursor.Vec2());
        VertexSkin skin;
        for (std::uint16_t& joint : skin.joints) {
            joint = cursor.U16();
            if (joint >= jointCount) {
                return std::unexpected(std::format(
                    "vertex {} uses joint {}; the catalogue names {} "
                    "joints",
                    vertex, joint, jointCount));
            }
        }
        for (float& weight : skin.weights) {
            weight = cursor.F32();
        }
        const float sum = skin.weights[0] + skin.weights[1] +
                          skin.weights[2] + skin.weights[3];
        if (std::fabs(sum - 1.0F) > kWeightTolerance) {
            return std::unexpected(std::format(
                "vertex {}'s weights add up to {}, not 1", vertex, sum));
        }
        part.skin.push_back(skin);
    }

    part.indices.reserve(indexCount);
    for (std::uint32_t index = 0; index < indexCount; ++index) {
        const std::uint32_t vertex = cursor.U32();
        if (vertex >= vertexCount) {
            return std::unexpected(std::format(
                "index {} is out of range; the part has {} vertices", vertex,
                vertexCount));
        }
        part.indices.push_back(vertex);
    }

    part.fits.reserve(fitCount);
    for (std::uint32_t fit = 0; fit < fitCount; ++fit) {
        RobotFit geometry;
        geometry.positions.reserve(vertexCount);
        geometry.normals.reserve(vertexCount);
        geometry.tangents.reserve(vertexCount);
        for (std::uint32_t vertex = 0; vertex < vertexCount; ++vertex) {
            geometry.positions.push_back(cursor.Vec3());
            geometry.normals.push_back(cursor.Vec3());
            geometry.tangents.push_back(cursor.Vec4());
        }
        part.fits.push_back(std::move(geometry));
    }
    return part;
}

std::expected<RobotCatalogue, std::string> ReadRobotCatalogue(
    const std::filesystem::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        return std::unexpected(std::format("cannot open '{}'", path.string()));
    }
    const std::string text((std::istreambuf_iterator<char>(file)),
                           std::istreambuf_iterator<char>());
    RobotCatalogue catalogue;
    // The catalogue names fields the game does not read yet - the pictures,
    // the outfits, the designs - so the read tolerates unknown keys; the
    // fields it reads must all be there.
    if (const auto error = glz::read<
            glz::opts{.error_on_unknown_keys = false,
                      .error_on_missing_keys = true}>(catalogue, text)) {
        return std::unexpected(std::format("cannot parse: {}",
                                           glz::format_error(error, text)));
    }
    if (catalogue.version != kRobotCatalogueVersion) {
        return std::unexpected(std::format(
            "has version {}; the game reads version {}", catalogue.version,
            kRobotCatalogueVersion));
    }
    return catalogue;
}

std::expected<std::vector<ModelData>, std::string> BuildRobotFitModels(
    const RobotPartFile& part, std::span<const std::string> jointNames,
    const Skeleton& skeleton) {
    if (part.levels.size() != kRobotLevelCount) {
        return std::unexpected(std::format(
            "the part has {} levels; the game reads {}",
            part.levels.size(), kRobotLevelCount));
    }

    // The skeleton's joints by node name: the first joint bound to a node,
    // as NEE numbers them (Mesh.cpp's JointIndex adds a joint per node and
    // bind matrix, so a node's first joint is the one to bind to).
    std::map<std::string_view, std::size_t> jointByName;
    for (std::size_t joint = 0; joint < skeleton.joints.size(); ++joint) {
        const std::size_t node = skeleton.joints[joint].node;
        if (node >= skeleton.nodes.size()) {
            continue;
        }
        jointByName.emplace(skeleton.nodes[node].name, joint);
    }

    // The shared skin with its joints matched by name.
    std::vector<VertexSkin> skin(part.skin.size());
    for (std::size_t vertex = 0; vertex < part.skin.size(); ++vertex) {
        skin[vertex].weights = part.skin[vertex].weights;
        for (std::size_t corner = 0; corner < 4; ++corner) {
            const std::size_t source = part.skin[vertex].joints[corner];
            if (source >= jointNames.size()) {
                return std::unexpected(std::format(
                    "joint {} is out of range; the catalogue names {} "
                    "joints",
                    source, jointNames.size()));
            }
            const auto found = jointByName.find(jointNames[source]);
            if (found == jointByName.end()) {
                return std::unexpected(std::format(
                    "skeleton lacks the joint '{}'", jointNames[source]));
            }
            skin[vertex].joints[corner] =
                static_cast<std::uint16_t>(found->second);
        }
    }

    // One ModelData per fit: the shared indices and skin, this fit's
    // geometry, and the level errors baked in. A level the part does not
    // have becomes an empty range at the end of the indices, so every part
    // carries the same five errors and nothing is drawn at the missing
    // level (research.md R2, contracts/robot-assets.md).
    std::vector<ModelData> models;
    models.reserve(part.fits.size());
    const std::size_t totalIndices = part.indices.size();
    for (const RobotFit& fit : part.fits) {
        ModelData model;
        model.vertices.reserve(part.uvs.size());
        for (std::size_t vertex = 0; vertex < part.uvs.size(); ++vertex) {
            const glm::vec3& position = fit.positions[vertex];
            const glm::vec3& normal = fit.normals[vertex];
            const glm::vec4& tangent = fit.tangents[vertex];
            model.vertices.push_back({.position = {position.x, position.y,
                                                   position.z},
                                      .normal = {normal.x, normal.y,
                                                 normal.z},
                                      .uv = {part.uvs[vertex].x,
                                             part.uvs[vertex].y},
                                      .tangent = {tangent.x, tangent.y,
                                                  tangent.z, tangent.w}});
        }
        model.indices = part.indices;
        model.skin = skin;
        // `parts` stays empty: one part covering the original indices.
        for (std::size_t level = 1; level < kRobotLevelCount; ++level) {
            const RobotLevelRange& range = part.levels[level];
            ModelLod lod;
            lod.error = RobotLevelError(level);
            if (range.indexCount > 0) {
                lod.parts.push_back({range.firstIndex, range.indexCount});
            } else {
                lod.parts.push_back(
                    {static_cast<std::uint32_t>(totalIndices), 0});
            }
            model.lods.push_back(std::move(lod));
        }
        models.push_back(std::move(model));
    }
    return models;
}

}  // namespace mechapunk
