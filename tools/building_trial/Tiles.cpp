// REQ-285
// See Tiles.hpp.

#include "Tiles.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <format>
#include <fstream>
#include <print>
#include <stdexcept>
#include <utility>

#include <glm/geometric.hpp>
#include <glm/trigonometric.hpp>

#include "Camera.hpp"
#include "GBuffer.hpp"
#include "Scene.hpp"
#include "Shader.hpp"

namespace mechapunk::trial {
namespace {

using glm::vec3;
using glm::vec4;

constexpr int kTexels = kTileTexels * kTileTexels;
constexpr int kSamples = 5;  // Across and down a texel.
constexpr float kPaneRoughness = 0.08F;

float ToLinear(float v) { return v <= 0.04045F ? v / 12.92F : std::pow((v + 0.055F) / 1.055F, 2.4F); }
float ToSrgb(float v) {
    v = std::clamp(v, 0.0F, 1.0F);
    return v <= 0.0031308F ? v * 12.92F : (1.055F * std::pow(v, 1.0F / 2.4F)) - 0.055F;
}
std::uint8_t Byte(float v) { return static_cast<std::uint8_t>(std::lround(std::clamp(v, 0.0F, 1.0F) * 255.0F)); }

void Replace(std::string& text, const std::string& old, const std::string& next) {
    const auto at = text.find(old);
    if (at == std::string::npos) {
        throw std::runtime_error("InteriorWindow.fsh changed: no '" + old + "'");
    }
    text.replace(at, old.size(), next);
}

// Every look of every room.
template <typename Change>
void ForEachWindow(const RenderAssets& assets, Change change) {
    for (std::size_t room = 0; room < kWindowRooms; ++room) {
        for (unsigned look = 0; look < 32; ++look) {
            const auto material = assets.windows->Get(static_cast<WindowRoom>(room), (look & 1U) != 0, (look & 2U) != 0,
                                                      (look & 4U) != 0, (look & 8U) != 0, (look & 16U) != 0);
            change(const_cast<Material&>(*material));  // The trial's own renderer.
        }
    }
}

struct Example {
    const TrialBuilding* building{};
    std::uint32_t wall{};
    int score{-1};
};

// The part of its wall a tile shows.
struct Patch {
    int cells{};
    int rows{};
    int firstCell{};
    int firstRow{};
};

Patch PatchOf(const FacadeWall& wall) {
    Patch patch{.cells = std::min(kTileCells, static_cast<int>(wall.cells))};
    int rows = static_cast<int>(wall.endFloor - wall.firstFloor);
    // The ground floor has doors: not on every floor of a tile.
    if (wall.firstFloor == 0 && rows > 1) {
        --rows;
        patch.firstRow = 1;
    }
    patch.rows = std::min(kTileCells, rows);
    patch.firstRow += (rows - patch.rows) / 2;
    patch.firstCell = (static_cast<int>(wall.cells) - patch.cells) / 2;
    return patch;
}

struct Layer {
    std::vector<vec4> color = std::vector<vec4>(kTexels, vec4(0.0F));
    std::vector<vec4> room = std::vector<vec4>(kTexels, vec4(0.0F));
    std::vector<vec4> surface = std::vector<vec4>(kTexels, vec4(0.0F));  // .w counts the wall's samples
    std::vector<vec3> normal = std::vector<vec3>(kTexels, vec3(0.0F));
    std::vector<glm::u16vec4> pane = std::vector<glm::u16vec4>(kTexels, glm::u16vec4(0));
};

// Photographs a patch from the two sides and a little above, as the city is
// mostly seen, through a long lens.
void Photograph(GameRenderer& renderer, const Batches& batches, const TrialBuilding& building, const FacadeWall& wall,
                const Patch& patch, Layer& layer) {
    const vec3 left = ToWorld(building, wall.left);
    const vec3 outward = Turned(building, wall.outward);
    const vec3 cell = (ToWorld(building, wall.right) - left) / static_cast<float>(wall.cells);
    const vec3 right = glm::normalize(cell);
    const float floor = wall.floorHeight * kScale;
    const float width = glm::length(cell) * static_cast<float>(patch.cells);
    const float height = floor * static_cast<float>(patch.rows);
    const float base = static_cast<float>(wall.firstFloor + static_cast<std::uint32_t>(patch.firstRow)) * floor;
    const vec3 center = left + (cell * (static_cast<float>(patch.firstCell) + (static_cast<float>(patch.cells) * 0.5F))) +
                        vec3{0.0F, base + (height * 0.5F), 0.0F};
    const int pixelsHigh = 1300;
    const int pixelsWide = std::clamp(static_cast<int>(1300.0F * width / height), 200, 2600);
    renderer.Resize(pixelsWide, pixelsHigh);
    const float aspect = static_cast<float>(pixelsWide) / static_cast<float>(pixelsHigh);
    const float shown = std::max(height, width / aspect) * 1.3F;
    const float distance = shown * 0.5F / std::tan(glm::radians(1.0F));
    // Nothing further out than a balcony comes between.
    const float reach = (width * 0.3F) + (height * 0.2F) + (2.5F * kScale);
    const int across = patch.cells * kCellTexels;
    const int up = patch.rows * kCellTexels;
    const Scene dark;
    for (const float yaw : {-32.0F, 32.0F}) {
        const float y = glm::radians(yaw);
        const float pitch = glm::radians(16.0F);
        const vec3 from = ((outward * std::cos(y)) + (right * std::sin(y))) * std::cos(pitch) + vec3{0.0F, std::sin(pitch), 0.0F};
        const Camera camera(pixelsWide, pixelsHigh, 2.0F, distance - reach, distance + (reach * 2.0F),
                            center + (from * distance), -from, {0.0F, 1.0F, 0.0F});
        RenderQueue queue;
        for (const MeshBatch& batch : batches) {
            queue.SubmitOpaqueBatch(batch);
        }
        renderer.Render(dark, queue, camera);
        std::array<std::vector<vec4>, 5> buffer;
        for (unsigned index = 0; index < 5; ++index) {
            buffer.at(index).resize(static_cast<std::size_t>(pixelsWide) * static_cast<std::size_t>(pixelsHigh));
            glGetTextureImage(BuildingTrial::Buffer(renderer).GetTexture(index), 0, GL_RGBA, GL_FLOAT,
                              static_cast<GLsizei>(buffer.at(index).size() * sizeof(vec4)), buffer.at(index).data());
        }
        const glm::mat4 toClip = camera.GetViewProjectionMatrix();
        for (int ty = 0; ty < up; ++ty) {
            for (int tx = 0; tx < across; ++tx) {
                const auto to = static_cast<std::size_t>((ty * kTileTexels) + tx);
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
                    const vec4 color = buffer[1][at];
                    layer.color[to] += vec4(ToLinear(color.x), ToLinear(color.y), ToLinear(color.z), 1.0F);
                    const vec4 surface = buffer[3][at];
                    if (IsPane(surface.x, surface.y)) {
                        layer.room[to] += vec4(vec3(buffer[4][at]), 1.0F);
                    } else {
                        layer.surface[to] += vec4(surface.x, surface.y, 0.0F, 1.0F);
                        const vec3 normal(buffer[2][at]);
                        layer.normal[to] += vec3(glm::dot(normal, right), normal.y, glm::dot(normal, outward));
                    }
                }
            }
        }
    }
}

// The number of the pane a texel of the patch shows, by the panes' own boxes.
void NumberPanes(const TrialBuilding& building, std::uint32_t wallIndex, const Patch& patch, Layer& layer) {
    const FacadeWall& wall = building.facades.walls[wallIndex];
    const vec3 along = wall.right - wall.left;
    const float length = glm::length(along);
    for (int cy = 0; cy < patch.rows; ++cy) {
        for (int cx = 0; cx < patch.cells; ++cx) {
            struct Spot {
                float middle{};  // Along the cell.
                const WallPane* pane{};
            };
            std::vector<Spot> panes;
            for (const WallPane& pane : building.facades.panes) {
                if (pane.wall == wallIndex && static_cast<int>(pane.column) == cx + patch.firstCell &&
                    static_cast<int>(pane.row) == cy + patch.firstRow) {
                    const float at = glm::dot(CenterOf(building.pieces[pane.piece]) - wall.left, along / length) / length;
                    panes.emplace_back((at * static_cast<float>(wall.cells)) - static_cast<float>(pane.column), &pane);
                }
            }
            for (int ty = cy * kCellTexels; ty < (cy + 1) * kCellTexels; ++ty) {
                for (int tx = cx * kCellTexels; tx < (cx + 1) * kCellTexels; ++tx) {
                    const auto to = static_cast<std::size_t>((ty * kTileTexels) + tx);
                    if (panes.empty() || layer.room[to].w * 2.0F <= layer.color[to].w) {
                        continue;
                    }
                    const float at = (static_cast<float>(tx % kCellTexels) + 0.5F) / kCellTexels;
                    const auto nearest = std::ranges::min_element(panes, {}, [at](const Spot& spot) { return std::abs(spot.middle - at); });
                    const KitPiece& piece = building.pieces[nearest->pane->piece];
                    const vec3 size = piece.maximum - piece.minimum;
                    const float width = std::max(size.x, size.z);
                    const float cellWide = length / static_cast<float>(wall.cells);
                    const float height = (static_cast<float>(wall.firstFloor + nearest->pane->row) +
                                          ((static_cast<float>(ty % kCellTexels) + 0.5F) / kCellTexels)) * wall.floorHeight;
                    const float s = ((at - nearest->middle) * cellWide / width) + 0.5F;
                    const float t = (height - piece.minimum.y) / size.y;
                    const auto share = [](float v) { return static_cast<std::uint16_t>(std::lround(std::clamp(v, 0.0F, 1.0F) * 65535.0F)); };
                    // The number, the room, whether it is a hall; where in the
                    // pane; the pane's width and height in 1/32 of a metre.
                    layer.pane[to] = {static_cast<std::uint16_t>((nearest->pane->number + 1) | (static_cast<unsigned>(wall.kind.room) << 4U) |
                                                                 (piece.kind == PieceKind::Panorama ? 256U : 0U)),
                                      share(s), share(t),
                                      static_cast<std::uint16_t>((std::min(255L, std::lround(width * 32.0F / 4.0F)) << 8) | std::min(255L, std::lround(size.y * 32.0F)))};
                }
            }
        }
    }
}

}  // namespace

bool IsPane(float metallic, float roughness) { return metallic > 0.98F && std::abs(roughness - kPaneRoughness) < 0.01F; }

WindowPictures::WindowPictures(RenderAssets& assets, WindowPicture picture) : assets_(assets) {
    std::string source = ReadShaderSource("shaders/InteriorWindow.fsh");
    // Panes stand on whole centimetres, where the processor and the graphics
    // card may round to different sides: kNudge moves the steps off them.
    const std::string nudge = std::format(" + {:.4f}", kNudge);
    Replace(source, "floor(paneCenter * 3.0 / meter)", "floor(paneCenter * 3.0 / meter" + nudge + ")");
    Replace(source, "floor(paneCenter.y * 2.0 / meter)", "floor(paneCenter.y * 2.0 / meter" + nudge + ")");
    Replace(source, "floor(dot(paneCenter, outAxis) * 2.0 / meter)", "floor(dot(paneCenter, outAxis) * 2.0 / meter" + nudge + ")");
    if (picture != WindowPicture::Game) {
        Replace(source, "fColor3 = vec4(0.0, roughness", "fColor3 = vec4(roughness < 0.1 ? 1.0 : 0.0, roughness");
    }
    if (picture == WindowPicture::Room) {
        Replace(source, "LightColor(lamp, type) * strength", "vec3(1.0 / kRoomLight)");
        Replace(source, "(0.8 + 0.4 * Roll(lamp, 12u))", "1.0");
        Replace(source, "emissive *= 1.0 - fresnel;", "");
        Replace(source, "LightToLinear(emissive) * exposureScale", "ToLinear(emissive)");
    } else if (picture == WindowPicture::Light) {
        Replace(source, "Write(diffuse, emissive, 0.08)",
                "Write(diffuse, dot(emissiveColor, vec3(1.0)) > 0.0 ? LightColor(lamp, type) * (0.8 + 0.4 * Roll(lamp, 12u)) : vec3(0.0), 0.08)");
        Replace(source, "LightToLinear(emissive) * exposureScale", "emissive");
    }
    auto shader = std::make_shared<Shader>();
    shader->AddShader(ReadShaderSource("shaders/InteriorWindow.vsh"), ShaderType::Vertex);
    shader->AddShader(source, ShaderType::Fragment);
    shader->Link();
    before_ = assets.windows->Get(WindowRoom::Home, false, false)->GetGeometryPassShader();
    ForEachWindow(assets, [&](Material& material) { material.SetGeometryPassShader(shader); });
}

WindowPictures::~WindowPictures() {
    ForEachWindow(assets_, [&](Material& material) { material.SetGeometryPassShader(before_); });
}

std::string NameOf(const FacadeKind& kind) {
    return std::format("{} kit{} win{} room{} block{}{}{}", RulesOf(kind.style).name, static_cast<int>(kind.kit),
                       static_cast<int>(kind.window), static_cast<int>(kind.room), static_cast<int>(kind.block),
                       kind.walkway ? " walkway" : "", kind.shopfront ? " shopfront" : "");
}

namespace {
// The side of open walkways has its own pieces and no tile: its doors and
// windows follow the flats, so no two cells are alike.
bool OnWalkway(const TrialBuilding& building, const KitPiece& piece) {
    const vec3 size = piece.maximum - piece.minimum;
    return building.params.style == LabStyle::Gallery && std::max(size.x, size.z) > 0.5F &&
           piece.maximum.z > (static_cast<float>(building.params.lotDepth) * 0.5F) - 2.1F;
}

// A mast, a tank's legs: a frame that stands on a roof, seen against the sky.
bool StandsOnRoof(const TrialBuilding& building, const KitPiece& piece) {
    const KitParams& params = building.params;
    const vec3 middle = CenterOf(piece) + (vec3{static_cast<float>(params.lotWidth), 0.0F, static_cast<float>(params.lotDepth)} * 0.5F);
    if (piece.ornament != Ornament::None || piece.maximum.y - piece.minimum.y < 0.7F) {
        return false;
    }
    // Above every block under it: a block may stand on a lower one.
    float roof = 0.0F;
    for (const Mass& mass : MassingOf(params)) {
        if (middle.x > static_cast<float>(mass.x0) && middle.x < static_cast<float>(mass.x1) && middle.z > static_cast<float>(mass.z0) &&
            middle.z < static_cast<float>(mass.z1)) {
            roof = std::max(roof, static_cast<float>(mass.endFloor) * params.floorHeight);
        }
    }
    return roof > 0.0F && piece.minimum.y > roof - 0.1F;
}

}  // namespace

bool IsBoxOfSimple(const TrialBuilding& building, const KitPiece& piece) {
    const vec3 size = piece.maximum - piece.minimum;
    switch (piece.kind) {
        case PieceKind::Neon:
        case PieceKind::Sign:
        case PieceKind::Beacon:
        case PieceKind::Parapet: return true;
        case PieceKind::Clutter: return std::max({size.x, size.y, size.z}) > 0.5F && std::max(std::min(size.x, size.z), std::min(std::max(size.x, size.z), size.y)) > 0.08F;
        case PieceKind::Roof: return std::min(size.x, size.z) > 0.8F;
        case PieceKind::Slab:
        case PieceKind::Rail:
            return OnWalkway(building, piece);
        case PieceKind::Wall:
        case PieceKind::Frame: {
            if (OnWalkway(building, piece) || StandsOnRoof(building, piece)) {
                return true;
            }
            // A portico: columns and a roof standing before the walls.
            const vec3 middle = CenterOf(piece) + (vec3{static_cast<float>(building.params.lotWidth), 0.0F, static_cast<float>(building.params.lotDepth)} * 0.5F);
            return piece.ornament == Ornament::None && std::min(size.x, size.z) > 0.7F &&
                   std::ranges::none_of(MassingOf(building.params), [&](const Mass& mass) {
                       return middle.x > static_cast<float>(mass.x0) && middle.x < static_cast<float>(mass.x1) &&
                              middle.z > static_cast<float>(mass.z0) && middle.z < static_cast<float>(mass.z1);
                   });
        }
        default: return false;
    }
}

Tiles BakeTiles(GameRenderer& renderer, CityView& view, const std::vector<const TrialBuilding*>& buildings,
                const std::filesystem::path& out) {
    const auto start = std::chrono::steady_clock::now();
    std::map<FacadeKind, Example> examples;
    for (const TrialBuilding* building : buildings) {
        for (std::uint32_t index = 0; index < building->facades.walls.size(); ++index) {
            const FacadeWall& wall = building->facades.walls[index];
            if (wall.kind.walkway) {
                continue;
            }
            const Patch patch = PatchOf(wall);
            const int score = (patch.cells * patch.rows * 100) + std::min(static_cast<int>(wall.cells), 20);
            Example& example = examples[wall.kind];
            if (score > example.score) {
                example = {.building = building, .wall = index, .score = score};
            }
        }
    }
    Tiles tiles;
    const auto count = static_cast<GLsizei>(examples.size());
    constexpr std::array<GLenum, kTilePictures> kFormats{GL_SRGB8_ALPHA8, GL_RGBA8, GL_RGBA16UI};
    for (std::size_t picture = 0; picture < kTilePictures; ++picture) {
        GLuint& texture = tiles.pictures.at(picture);
        const bool panes = picture == TilePane;
        glCreateTextures(GL_TEXTURE_2D_ARRAY, 1, &texture);
        glTextureStorage3D(texture, panes ? 1 : 9, kFormats.at(picture), kTileTexels, kTileTexels, count);
        glTextureParameteri(texture, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTextureParameteri(texture, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTextureParameteri(texture, GL_TEXTURE_MIN_FILTER, panes ? GL_NEAREST : GL_LINEAR_MIPMAP_LINEAR);
        glTextureParameteri(texture, GL_TEXTURE_MAG_FILTER, panes ? GL_NEAREST : GL_LINEAR);
        if (!panes) {
            glTextureParameterf(texture, GL_TEXTURE_MAX_ANISOTROPY, 8.0F);
        }
    }
    const WindowPictures rooms(renderer.Assets(), WindowPicture::Room);
    std::ofstream colors(out / "tiles.raw", std::ios::binary);
    std::ofstream names(out / "tiles.txt");
    for (const auto& [kind, example] : examples) {
        const TrialBuilding& building = *example.building;
        const FacadeWall& wall = building.facades.walls[example.wall];
        const Patch patch = PatchOf(wall);
        const Batches batches = BatchCopies(BuildingTrial::ItemsOf(
            view, building, [&](const KitPiece& piece) {
                const auto index = static_cast<std::uint32_t>(&piece - building.pieces.data());
                return !IsBoxOfSimple(building, piece) &&
                       std::ranges::find(building.facades.loosePanes, index) == building.facades.loosePanes.end();
            }));
        Layer layer;
        Photograph(renderer, batches, building, wall, patch, layer);
        NumberPanes(building, example.wall, patch, layer);
        std::array<std::vector<std::uint8_t>, kTilePictures> bytes;
        for (std::size_t picture = 0; picture < kTilePictures; ++picture) {
            bytes.at(picture).assign(static_cast<std::size_t>(kTexels) * (picture == TilePane ? 8U : 4U), 0);
        }
        float glassShare = 0.0F;
        for (int ty = 0; ty < kTileTexels; ++ty) {
            for (int tx = 0; tx < kTileTexels; ++tx) {
                // A smaller patch is repeated over the tile.
                const auto from = static_cast<std::size_t>(((ty % (patch.rows * kCellTexels)) * kTileTexels) + (tx % (patch.cells * kCellTexels)));
                const auto to = static_cast<std::size_t>((ty * kTileTexels) + tx);
                const float seen = std::max(layer.color[from].w, 1.0F);
                const float glass = layer.room[from].w / seen;
                const float solid = std::max(layer.surface[from].w, 1.0F);
                const vec3 normal = glm::length(layer.normal[from]) > 0.01F ? glm::normalize(layer.normal[from]) : vec3{0.0F, 0.0F, 1.0F};
                glassShare += glass / kTexels;
                for (int channel = 0; channel < 3; ++channel) {
                    const auto c = static_cast<std::size_t>(channel);
                    bytes[TileColor][(to * 4) + c] = Byte(ToSrgb(layer.color[from][channel] / seen));
                }
                bytes[TileColor][(to * 4) + 3] = 255;
                bytes[TileSurface][to * 4] = Byte((normal.x * 0.5F) + 0.5F);
                bytes[TileSurface][(to * 4) + 1] = Byte((normal.y * 0.5F) + 0.5F);
                bytes[TileSurface][(to * 4) + 2] = Byte(layer.surface[from].x / solid);
                bytes[TileSurface][(to * 4) + 3] = Byte(layer.surface[from].w > 0.0F ? layer.surface[from].y / solid : 0.5F);
                std::memcpy(&bytes[TilePane][to * 8], &layer.pane[from], 8);
            }
        }
        const int index = static_cast<int>(tiles.layers.size());
        tiles.layers[kind] = index;
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        for (std::size_t picture = 0; picture < kTilePictures; ++picture) {
            const bool panes = picture == TilePane;
            glTextureSubImage3D(tiles.pictures.at(picture), 0, 0, 0, index, kTileTexels, kTileTexels, 1,
                                panes ? GL_RGBA_INTEGER : GL_RGBA, panes ? GL_UNSIGNED_SHORT : GL_UNSIGNED_BYTE, bytes.at(picture).data());
        }
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        colors.write(reinterpret_cast<const char*>(bytes[TileColor].data()), static_cast<std::streamsize>(bytes[TileColor].size()));
        names << std::format("{} | {} | {}x{} cells, glass {:.2f}, building {}\n", index, NameOf(kind), patch.cells, patch.rows,
                             glassShare, building.id);
    }
    for (const TilePicture picture : {TileColor, TileSurface}) {
        glGenerateTextureMipmap(tiles.pictures.at(picture));
    }
    glFinish();
    tiles.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    return tiles;
}

}  // namespace mechapunk::trial
