#pragma once

// The robot assets: the catalogue and the part files of
// specs/004-animated-robots/contracts/robot-assets.md, read into NEE's
// ModelData, one per fit, with the joints matched by name to the skeleton of
// clips.glb (task T009, REQ-277). Pure CPU work: the files are read here,
// the GPU upload stays with the meshes the crowds build from the result.
//
// The level errors of research.md R2 are baked in, so every part's crowd
// picks the same level for a robot without an engine change: NEE picks an
// instance's level from the errors the mesh carries (InstanceGroup reads
// them from the mesh), and all parts share one BakedClips built on the
// stand-in body, so the bounds agree too.

#include <array>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include <glm/ext/vector_float2.hpp>
#include <glm/ext/vector_float3.hpp>
#include <glm/ext/vector_float4.hpp>

#include "Animation.hpp"
#include "ModelLoader.hpp"

namespace mechapunk {

// The versions the game reads (contracts/robot-assets.md): a file with
// another version is refused with a reason.
inline constexpr std::uint32_t kRobotPartFileVersion = 1;
inline constexpr std::uint32_t kRobotCatalogueVersion = 1;

// The six levels of detail every part carries; a part may lack a level,
// which its file marks with a zero count and the crowds draw as nothing.
inline constexpr std::size_t kRobotLevelCount = 6;

// The robot's height in metres: the box figure's top today (app/Props.cpp -
// the head box stands at 1.5 m with 0.28 m of height). The packed models'
// height is settled with the assets (task T015); the level errors are
// measured against this until then.
inline constexpr float kRobotHeight = 1.78F;

// The height in pixels at which each level takes over, research.md R2: the
// geometric midpoints of the pixel heights the levels were made for
// (870, 400, 175, 80, 50, 14). Level 0 takes over at the near limit and
// carries no error.
inline constexpr std::array<float, 5> kRobotLevelSwitchPixels{
    590.0F, 265.0F, 118.0F, 63.0F, 26.0F};

// The error NEE picks levels with for `level` (1..5): the robot's height
// divided by the pixel height at which the level takes over (research.md
// R2). The crowds bake it into every part's ModelData, so a robot's parts
// all switch at the same height.
[[nodiscard]] inline float RobotLevelError(std::size_t level) {
    return kRobotHeight / kRobotLevelSwitchPixels[level - 1];
}

// One level's share of the shared index array: where its triangles start
// and how many there are. indexCount 0 for a level the part does not have.
struct RobotLevelRange {
    std::uint32_t firstIndex{};
    std::uint32_t indexCount{};
};

// One fit's geometry: what differs between the fits of a part. The fits of
// a part share triangles, texture coordinates and joint weights, which the
// file stores once.
struct RobotFit {
    std::vector<glm::vec3> positions;
    std::vector<glm::vec3> normals;
    // As in glTF: w is the sign of the bitangent.
    std::vector<glm::vec4> tangents;
};

// What one `<part>.mpart` file holds, read and checked (task T008). The
// skin's joints index the catalogue's joint list; BuildRobotFitModels
// matches them by name to a skeleton. Little-endian, metres, Y up, facing
// +Z, feet at 0, as contracts/robot-assets.md sets.
struct RobotPartFile {
    // Per vertex, shared by every fit: the texture coordinates in the
    // packed picture, the four joints and their weights.
    std::vector<glm::vec2> uvs;
    std::vector<VertexSkin> skin;
    // The shared triangles, one run per level, level 0 first.
    std::vector<std::uint32_t> indices;
    // The six levels, in level order.
    std::vector<RobotLevelRange> levels;
    // One geometry per fit, in the file's order.
    std::vector<RobotFit> fits;
};

// Reads one part file. `jointCount` is the catalogue's joint count, against
// which the file's joints are checked. Every refusal names what is wrong:
// the version, a cut-off file, an index or joint out of range, weights that
// do not add up to 1, a level out of its bounds.
[[nodiscard]] std::expected<RobotPartFile, std::string> ReadRobotPartFile(
    const std::filesystem::path& path, std::size_t jointCount);

// One part of the catalogue: its name, its file, the fits it is drawn with,
// in order, its pictures and how strongly it glows.
struct RobotCataloguePart {
    std::string name;
    std::string file;
    std::vector<std::string> fits;
    std::optional<std::vector<std::string>> pictures;
    std::optional<float> emissiveStrength;
};

// One piece of a catalogue outfit, by names.
struct RobotCataloguePiece {
    std::string part;
    std::string fit;
};

struct RobotCatalogueOutfit {
    std::string style;
    std::string suit;
    std::vector<RobotCataloguePiece> parts;
};

// The catalogue (catalogue.json): the version, the joint names every part
// indexes, the parts, the outfits and the parts of each design.
struct RobotCatalogue {
    std::uint32_t version{};
    std::vector<std::string> joints;
    std::vector<RobotCataloguePart> parts;
    std::optional<std::vector<RobotCatalogueOutfit>> outfits;
    std::optional<std::map<std::string, std::vector<std::string>>> designs;
    // Metres of ground in one round of the walking clip.
    std::optional<float> walkStride;
};

// Reads the catalogue at `path`. Every refusal names what is wrong.
[[nodiscard]] std::expected<RobotCatalogue, std::string> ReadRobotCatalogue(
    const std::filesystem::path& path);

// One ModelData per fit of a part, in the part file's fit order: the shared
// indices and skin, this fit's positions, normals and tangents, the joints
// matched by name to `skeleton` - the catalogue's joint name to its node to
// the first joint bound to that node, as NEE numbers them - and the level
// errors of research.md R2 baked in (RobotLevelError). A level the part
// does not have becomes an empty range at the end of the indices, so every
// part carries the same five errors and the same six levels. Pure CPU.
[[nodiscard]] std::expected<std::vector<ModelData>, std::string>
BuildRobotFitModels(const RobotPartFile& part,
                    std::span<const std::string> jointNames,
                    const Skeleton& skeleton);

}  // namespace mechapunk
