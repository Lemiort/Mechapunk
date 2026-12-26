// REQ-287
// See Photograph.hpp.

#include "Photograph.hpp"

#include <glad/gl.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <stdexcept>
#include <string>

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include "Camera.hpp"
#include "GBuffer.hpp"
#include "Scene.hpp"
#include "Shader.hpp"

namespace mechapunk::bake {
namespace {

using glm::vec3;
using glm::vec4;
using trial::kScale;
using trial::TrialBuilding;

constexpr int kTexels = kTileTexels * kTileTexels;
constexpr int kSamples = 5;  // Across and down a texel.
constexpr float kPaneRoughness = 0.08F;  // InteriorWindow.fsh's.

float ToLinear(float v) { return v <= 0.04045F ? v / 12.92F : std::pow((v + 0.055F) / 1.055F, 2.4F); }
float ToSrgb(float v) {
    v = std::clamp(v, 0.0F, 1.0F);
    return v <= 0.0031308F ? v * 12.92F : (1.055F * std::pow(v, 1.0F / 2.4F)) - 0.055F;
}
std::uint8_t Byte(float v) { return static_cast<std::uint8_t>(std::lround(std::clamp(v, 0.0F, 1.0F) * 255.0F)); }

// Sums of what a texel's samples saw. Without panes: a pane is drawn by the
// shader, and its colour must not run into the wall's from afar.
struct Texel {
    vec3 color{0.0F};
    vec3 normal{0.0F};
    float metallic{};
    float roughness{};
    float wall{};  // Samples of the wall.
    float pane{};
    std::array<std::uint16_t, 4> spot{};
};

// Texels no wall was seen in get the average of the rest: the shader draws
// their panes, and from afar, averaged with their neighbours, they must not
// tint the wall, which their frames would.
void FillPanes(std::vector<Texel>& texels, int across, int up) {
    Texel mean;
    const auto each = [&](auto&& use) {
        for (int y = 0; y < up; ++y) {
            for (int x = 0; x < across; ++x) {
                use(texels[static_cast<std::size_t>((y * kTileTexels) + x)]);
            }
        }
    };
    each([&](const Texel& texel) {
        mean.color += texel.color;
        mean.normal += texel.normal;
        mean.metallic += texel.metallic;
        mean.roughness += texel.roughness;
        mean.wall += texel.wall;
    });
    if (mean.wall < 1.0F) {
        throw std::runtime_error("no wall in the picture");
    }
    each([&](Texel& texel) {
        if (texel.wall < 1.0F || texel.spot[0] != 0) {
            const auto spot = texel.spot;
            texel = mean;
            texel.spot = spot;
        }
    });
}

// Which pane a texel shows and where in it, by the panes' own boxes.
void PlacePanes(const TileExample& example, std::vector<Texel>& texels) {
    const FacadeWall& wall = example.wall;
    const float length = glm::distance(wall.left, wall.right);
    const vec3 right = (wall.right - wall.left) / length;
    const float cell = length / static_cast<float>(wall.cells);
    for (int ty = 0; ty < example.patch.rows * kCellTexels; ++ty) {
        for (int tx = 0; tx < example.patch.cells * kCellTexels; ++tx) {
            Texel& texel = texels[static_cast<std::size_t>((ty * kTileTexels) + tx)];
            if (texel.pane <= texel.wall) {
                continue;
            }
            const float along = (static_cast<float>(example.patch.firstCell) + ((static_cast<float>(tx) + 0.5F) / kCellTexels)) * cell;
            const float height = (static_cast<float>(static_cast<int>(wall.firstFloor) + example.patch.firstRow) +
                                  ((static_cast<float>(ty) + 0.5F) / kCellTexels)) * wall.floorHeight;
            const auto middle = [&](const WallPane& pane) {
                return glm::dot(trial::CenterOf(example.pieces[pane.piece]) - wall.left, right);
            };
            const WallPane* nearest = nullptr;
            for (const WallPane& pane : example.panes) {
                if (static_cast<int>(pane.column) == tx / kCellTexels && static_cast<int>(pane.row) == ty / kCellTexels &&
                    (nearest == nullptr || std::abs(middle(pane) - along) < std::abs(middle(*nearest) - along))) {
                    nearest = &pane;
                }
            }
            if (nearest == nullptr) {
                continue;
            }
            const KitPiece& piece = example.pieces[nearest->piece];
            const vec3 size = piece.maximum - piece.minimum;
            const float width = std::max(size.x, size.z);
            const auto share = [](float v) { return static_cast<std::uint16_t>(std::lround(std::clamp(v, 0.0F, 1.0F) * 65535.0F)); };
            texel.spot = {static_cast<std::uint16_t>((nearest->number + 1) | (piece.kind == PieceKind::Panorama ? 256U : 0U)),
                          share(((along - middle(*nearest)) / width) + 0.5F), share((height - piece.minimum.y) / size.y),
                          static_cast<std::uint16_t>((std::min(255L, std::lround(width * 8.0F)) << 8) | std::min(255L, std::lround(size.y * 32.0F)))};
        }
    }
}

// From the two sides and a little above, as the city is mostly seen, through a
// long lens.
void Look(GameRenderer& renderer, const trial::Batches& batches, const TileExample& example, std::vector<Texel>& texels) {
    const FacadeWall& wall = example.wall;
    const TilePatch& patch = example.patch;
    const vec3 left = wall.left * kScale;
    const vec3 cell = ((wall.right - wall.left) * kScale) / static_cast<float>(wall.cells);
    const vec3 right = glm::normalize(cell);
    const float floor = wall.floorHeight * kScale;
    const float width = glm::length(cell) * static_cast<float>(patch.cells);
    const float height = floor * static_cast<float>(patch.rows);
    const float base = static_cast<float>(static_cast<int>(wall.firstFloor) + patch.firstRow) * floor;
    const vec3 center = left + (cell * (static_cast<float>(patch.firstCell) + (static_cast<float>(patch.cells) * 0.5F))) +
                        vec3{0.0F, base + (height * 0.5F), 0.0F};
    const int pixelsHigh = 1300;
    const int pixelsWide = std::clamp(static_cast<int>(1300.0F * width / height), 200, 2600);
    renderer.Resize(pixelsWide, pixelsHigh);
    const float aspect = static_cast<float>(pixelsWide) / static_cast<float>(pixelsHigh);
    const float shown = std::max(height, width / aspect) * 1.3F;
    const float distance = shown * 0.5F / std::tan(glm::radians(1.0F));
    const float reach = (width * 0.5F) + (height * 0.5F) + (4.0F * kScale);
    const int across = patch.cells * kCellTexels;
    const int up = patch.rows * kCellTexels;
    const Scene dark;
    for (const float yaw : {-32.0F, 32.0F}) {
        const float y = glm::radians(yaw);
        const float pitch = glm::radians(16.0F);
        const vec3 from = ((wall.outward * std::cos(y)) + (right * std::sin(y))) * std::cos(pitch) + vec3{0.0F, std::sin(pitch), 0.0F};
        const Camera camera(pixelsWide, pixelsHigh, 2.0F, distance - reach, distance + (reach * 2.0F),
                            center + (from * distance), -from, {0.0F, 1.0F, 0.0F});
        RenderQueue queue;
        for (const MeshBatch& batch : batches) {
            queue.SubmitOpaqueBatch(batch);
        }
        renderer.Render(dark, queue, camera);
        std::array<std::vector<vec4>, 4> buffer;  // Position, colour, normal, metallic and roughness.
        for (unsigned index = 0; index < buffer.size(); ++index) {
            buffer.at(index).resize(static_cast<std::size_t>(pixelsWide) * static_cast<std::size_t>(pixelsHigh));
            glGetTextureImage(BuildingTrial::Buffer(renderer).GetTexture(index), 0, GL_RGBA, GL_FLOAT,
                              static_cast<GLsizei>(buffer.at(index).size() * sizeof(vec4)), buffer.at(index).data());
        }
        const glm::mat4 toClip = camera.GetViewProjectionMatrix();
        for (int ty = 0; ty < up; ++ty) {
            for (int tx = 0; tx < across; ++tx) {
                Texel& texel = texels[static_cast<std::size_t>((ty * kTileTexels) + tx)];
                for (int sample = 0; sample < kSamples * kSamples; ++sample) {
                    const float u = (static_cast<float>(tx) + ((static_cast<float>(sample % kSamples) + 0.5F) / kSamples)) / static_cast<float>(across);
                    const float v = (static_cast<float>(ty) + ((static_cast<float>(sample / kSamples) + 0.5F) / kSamples)) / static_cast<float>(up);
                    const vec4 clip = toClip * vec4(center + (right * ((u - 0.5F) * width)) + vec3{0.0F, (v - 0.5F) * height, 0.0F}, 1.0F);
                    const int px = static_cast<int>(((clip.x / clip.w * 0.5F) + 0.5F) * static_cast<float>(pixelsWide));
                    const int py = static_cast<int>(((clip.y / clip.w * 0.5F) + 0.5F) * static_cast<float>(pixelsHigh));
                    if (px < 0 || py < 0 || px >= pixelsWide || py >= pixelsHigh) {
                        continue;
                    }
                    const auto at = static_cast<std::size_t>((py * pixelsWide) + px);
                    if (buffer[0][at].w < 0.5F) {
                        continue;
                    }
                    const vec4 surface = buffer[3][at];
                    if (surface.x > 0.98F && std::abs(surface.y - kPaneRoughness) < 0.01F) {
                        texel.pane += 1.0F;
                        continue;
                    }
                    const vec4 color = buffer[1][at];
                    texel.color += vec3(ToLinear(color.x), ToLinear(color.y), ToLinear(color.z));
                    const vec3 normal(buffer[2][at]);
                    texel.normal += vec3(glm::dot(normal, right), normal.y, glm::dot(normal, wall.outward));
                    texel.metallic += surface.x;
                    texel.roughness += surface.y;
                    texel.wall += 1.0F;
                }
            }
        }
    }
}

}  // namespace

MarkedPanes::MarkedPanes(RenderAssets& assets) : assets_(assets) {
    std::string source = ReadShaderSource("shaders/InteriorWindow.fsh");
    const std::string old = "fColor3 = vec4(0.0, roughness";
    const auto at = source.find(old);
    if (at == std::string::npos) {
        throw std::runtime_error("InteriorWindow.fsh changed: no '" + old + "'");
    }
    source.replace(at, old.size(), "fColor3 = vec4(roughness < 0.1 ? 1.0 : 0.0, roughness");
    auto shader = std::make_shared<Shader>();
    shader->AddShader(ReadShaderSource("shaders/InteriorWindow.vsh"), ShaderType::Vertex);
    shader->AddShader(source, ShaderType::Fragment);
    shader->Link();
    before_ = assets.windows->Get(WindowRoom::Home, false, false)->GetGeometryPassShader();
    Use(shader);
}

MarkedPanes::~MarkedPanes() { Use(before_); }

void MarkedPanes::Use(const std::shared_ptr<Shader>& shader) {
    for (std::size_t room = 0; room < kWindowRooms; ++room) {
        for (unsigned look = 0; look < 32; ++look) {
            const auto material = assets_.windows->Get(static_cast<WindowRoom>(room), (look & 1U) != 0, (look & 2U) != 0,
                                                       (look & 4U) != 0, (look & 8U) != 0, (look & 16U) != 0);
            const_cast<Material&>(*material).SetGeometryPassShader(shader);  // The tool's own renderer.
        }
    }
}

TilePictures Photograph(GameRenderer& renderer, CityView& view, const TileExample& example) {
    TrialBuilding building{.params = example.params, .room = [](std::uint32_t) { return WindowRoom::Home; }, .shape = {}, .pieces = example.pieces};
    // Each by itself, in the pieces' order: where two surfaces lie on each other
    // the first drawn is seen, and BatchCopies orders by address.
    trial::Batches batches;
    for (const StaticCopy& copy : BuildingTrial::ItemsOf(view, building, [](const KitPiece&) { return true; })) {
        batches.emplace_back(*copy.mesh, gsl_lite::not_null{copy.material}, std::vector{copy.transform});
    }
    std::vector<Texel> texels(kTexels);
    Look(renderer, batches, example, texels);
    PlacePanes(example, texels);
    const int across = example.patch.cells * kCellTexels;
    const int up = example.patch.rows * kCellTexels;
    FillPanes(texels, across, up);

    TilePictures pictures{.base = std::vector<std::uint8_t>(kTexels * 3), .surface = std::vector<std::uint8_t>(kTexels * 4),
                          .panes = std::vector<std::uint8_t>(kTexels * 8)};
    for (int ty = 0; ty < kTileTexels; ++ty) {
        for (int tx = 0; tx < kTileTexels; ++tx) {
            // A smaller patch is repeated over the tile.
            const Texel& texel = texels[static_cast<std::size_t>(((ty % up) * kTileTexels) + (tx % across))];
            const auto to = static_cast<std::size_t>((ty * kTileTexels) + tx);
            const vec3 color = texel.color / texel.wall;
            const vec3 normal = glm::length(texel.normal) > 0.01F ? glm::normalize(texel.normal) : vec3{0.0F, 0.0F, 1.0F};
            pictures.base[to * 3] = Byte(ToSrgb(color.x));
            pictures.base[(to * 3) + 1] = Byte(ToSrgb(color.y));
            pictures.base[(to * 3) + 2] = Byte(ToSrgb(color.z));
            pictures.surface[to * 4] = Byte((normal.x * 0.5F) + 0.5F);
            pictures.surface[(to * 4) + 1] = Byte((normal.y * 0.5F) + 0.5F);
            pictures.surface[(to * 4) + 2] = Byte(texel.metallic / texel.wall);
            pictures.surface[(to * 4) + 3] = Byte(texel.roughness / texel.wall);
            for (std::size_t number = 0; number < 4; ++number) {
                pictures.panes[(to * 8) + (number * 2)] = static_cast<std::uint8_t>(texel.spot.at(number) & 255U);
                pictures.panes[(to * 8) + (number * 2) + 1] = static_cast<std::uint8_t>(texel.spot.at(number) >> 8U);
            }
            pictures.glassShare += (texel.spot[0] != 0 ? 1.0F : 0.0F) / static_cast<float>(kTexels);
        }
    }
    return pictures;
}

}  // namespace mechapunk::bake
