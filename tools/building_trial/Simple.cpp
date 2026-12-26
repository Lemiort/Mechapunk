// REQ-285
// See Simple.hpp.

#include "Simple.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <utility>

#include <glm/geometric.hpp>

#include "KitLook.hpp"
#include "Shader.hpp"

namespace mechapunk::trial {
namespace {

using glm::vec3;
using Clock = std::chrono::steady_clock;

constexpr int kMapWidth = 2048;
constexpr std::uint32_t kSteps = 42;  // SimpleFacade.fsh's.

double Since(Clock::time_point start) {
    return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

// InteriorWindow.fsh's dice.
std::uint32_t Hash(std::uint32_t x, std::uint32_t y, std::uint32_t z) {
    std::uint32_t h = (x * 2654435761U) ^ (y * 2246822519U) ^ (z * 3266489917U);
    h ^= h >> 15U;
    h *= 2246822519U;
    h ^= h >> 13U;
    h *= 3266489917U;
    h ^= h >> 16U;
    return h;
}
float Roll(std::uint32_t h, std::uint32_t salt) {
    return static_cast<float>(Hash(h, salt, 7U) & 65535U) / 65535.0F;
}
std::uint32_t Cell(float at) { return static_cast<std::uint32_t>(static_cast<int>(std::floor(at + kNudge)) + 100000); }

// Which of SimpleFacade.fsh's lights (InteriorWindow.fsh's LightColor).
std::uint32_t LightIndex(std::uint32_t lamp, WindowRoom room) {
    const float r = Roll(lamp, 11U);
    if (room == WindowRoom::Leisure && r < 0.5F) {
        return r < 0.25F ? 0 : 1;
    }
    return r < 0.5F ? 2 : r < 0.7F ? 3 : r < 0.88F ? 4 : 5;
}

}  // namespace

std::uint8_t LightByte(const TrialBuilding& building, const KitPiece& pane) {
    if (!WindowLit(building.params.seed, pane.floor, pane.index)) {
        return 0;
    }
    const WindowRoom room = building.room(pane.floor);
    const vec3 size = pane.maximum - pane.minimum;
    const vec3 center = ToWorld(building, CenterOf(pane));
    constexpr float kMeter = kScale;
    std::uint32_t lamp = 0;
    if (pane.kind == PieceKind::Panorama) {
        // The pane's box turns with the building, not with its wall.
        const vec3 out = Turned(building, size.x < size.z ? vec3{1.0F, 0.0F, 0.0F} : vec3{0.0F, 0.0F, 1.0F});
        lamp = Hash(Cell(center.y * 2.0F / kMeter), Cell(glm::dot(center, out) * 2.0F / kMeter), 3U);
    } else {
        lamp = Hash(Cell(center.x * 3.0F / kMeter), Cell(center.y * 3.0F / kMeter), Cell(center.z * 3.0F / kMeter));
    }
    const auto step = static_cast<std::uint32_t>(std::lround(Roll(lamp, 12U) * static_cast<float>(kSteps - 1)));
    return static_cast<std::uint8_t>(1 + (LightIndex(lamp, room) * kSteps) + step);
}

glm::uvec2 DiceOf(const TrialBuilding& building, const KitPiece& pane) {
    const vec3 size = pane.maximum - pane.minimum;
    const vec3 center = ToWorld(building, CenterOf(pane)) / kScale;
    if (pane.kind != PieceKind::Panorama) {
        return {Hash(Cell(center.x * 3.0F), Cell(center.y * 3.0F), Cell(center.z * 3.0F)), 0U};
    }
    const bool thinX = size.x < size.z;
    const vec3 out = Turned(building, thinX ? vec3{1.0F, 0.0F, 0.0F} : vec3{0.0F, 0.0F, 1.0F});
    const vec3 along = Turned(building, thinX ? vec3{0.0F, 0.0F, 1.0F} : vec3{1.0F, 0.0F, 0.0F});
    const std::uint32_t storey = Cell(center.y * 2.0F);
    const std::uint32_t wall = Cell(glm::dot(center, out) * 2.0F);
    return {Hash(Cell(glm::dot(center, along) * 2.0F), storey, wall), ((storey - 99000U) << 20U) | wall};
}

SimpleCity::SimpleCity(GameRenderer& renderer, CityView& view, const Tiles& tiles,
                       const std::vector<const TrialBuilding*>& buildings) {
    const auto start = Clock::now();
    auto& palette = *renderer.Assets().palette;
    const auto roof = palette.Get(PieceColor(PieceKind::Slab), PieceFinish(PieceKind::Slab), PiecePattern(PieceKind::Slab));
    std::vector<std::array<std::uint8_t, 4>> windows;
    std::vector<std::array<glm::uvec2, 4>> dice;
    for (const TrialBuilding* building : buildings) {
        SimpleForm form;
        const Facades& facades = building->facades;
        std::vector<std::size_t> first;
        for (const FacadeWall& wall : facades.walls) {
            first.push_back(windows.size());
            if (wall.kind.walkway) {
                continue;
            }
            const std::uint32_t rows = wall.endFloor - wall.firstFloor;
            const auto cells = static_cast<float>(wall.cells);
            const vec3 normal = Turned(*building, wall.outward);
            // Which of the building's own ways it faces: +z, -z, +x, -x.
            const int way = wall.outward.z > 0.5F ? 0 : wall.outward.z < -0.5F ? 1 : wall.outward.x > 0.5F ? 2 : 3;
            const glm::vec4 tag{static_cast<float>(tiles.layers.at(wall.kind) + (1024 * way)), static_cast<float>(windows.size()),
                                // With a cell's width and height in centimetres.
                                cells + (4096.0F * std::round(glm::distance(wall.left, wall.right) / cells * 100.0F)),
                                static_cast<float>(rows) + (4096.0F * std::round(wall.floorHeight * 100.0F))};
            windows.resize(windows.size() + (static_cast<std::size_t>(wall.cells) * rows));
            for (const auto& [corner, u, v] : {std::tuple{wall.left, 0.0F, 0U}, std::tuple{wall.right, cells, 0U},
                                               std::tuple{wall.right, cells, rows}, std::tuple{wall.left, 0.0F, rows}}) {
                const float up = static_cast<float>(wall.firstFloor + v) * wall.floorHeight;
                const vec3 at = ToWorld(*building, corner + vec3{0.0F, up, 0.0F});
                form.walls.push_back({.position = {at.x, at.y, at.z},
                                      .normal = {normal.x, normal.y, normal.z},
                                      .uv = {u, static_cast<float>(v)},
                                      .tangent = {tag.x, tag.y, tag.z, tag.w}});
            }
        }
        dice.resize(windows.size());
        for (const WallPane& pane : facades.panes) {
            const std::size_t cell = first[pane.wall] + (static_cast<std::size_t>(pane.row) * facades.walls[pane.wall].cells) + pane.column;
            windows[cell].at(pane.number) = LightByte(*building, building->pieces[pane.piece]);
            dice[cell].at(pane.number) = DiceOf(*building, building->pieces[pane.piece]);
        }
        // A roof on every block, then what stands on the roofs and hangs on
        // the walls, and the panes that lie on no wall.
        const KitParams& params = building->params;
        for (const Mass& mass : MassingOf(params)) {
            const vec3 middle{(static_cast<float>(mass.x0 + mass.x1 - params.lotWidth) * 0.5F),
                              static_cast<float>(mass.endFloor) * params.floorHeight,
                              (static_cast<float>(mass.z0 + mass.z1 - params.lotDepth) * 0.5F)};
            const vec3 size{static_cast<float>(mass.x1 - mass.x0), params.slabThickness, static_cast<float>(mass.z1 - mass.z0)};
            form.boxes.push_back({.mesh = renderer.Assets().cube.get(),
                                  .transform = {.position = ToWorld(*building, middle),
                                                .rotationDegrees = {0.0F, 90.0F * static_cast<float>(building->shape.facing), 0.0F},
                                                .scale = size * kScale},
                                  .material = roof});
        }
        const auto more = BuildingTrial::ItemsOf(view, *building, [&](const KitPiece& piece) {
            const auto index = static_cast<std::uint32_t>(&piece - building->pieces.data());
            return IsBoxOfSimple(*building, piece) || std::ranges::find(facades.loosePanes, index) != facades.loosePanes.end();
        }, true);
        form.boxes.insert(form.boxes.end(), more.begin(), more.end());
        places_[building->id] = building->shape.center;
        forms_[building->id] = std::move(form);
    }
    cells_ = windows.size();
    const int rows = static_cast<int>((windows.size() + kMapWidth - 1) / kMapWidth);
    windows.resize(static_cast<std::size_t>(rows) * kMapWidth);
    glCreateTextures(GL_TEXTURE_2D, 1, &windows_);
    glTextureStorage2D(windows_, 1, GL_RGBA8UI, kMapWidth, rows);
    glTextureSubImage2D(windows_, 0, 0, 0, kMapWidth, rows, GL_RGBA_INTEGER, GL_UNSIGNED_BYTE, windows.data());
    dice.resize(windows.size());
    glCreateTextures(GL_TEXTURE_2D, 1, &dice_);
    glTextureStorage2D(dice_, 1, GL_RG32UI, kMapWidth * 4, rows);
    glTextureSubImage2D(dice_, 0, 0, 0, kMapWidth * 4, rows, GL_RG_INTEGER, GL_UNSIGNED_INT, dice.data());
    for (const GLuint map : {windows_, dice_}) {
        glTextureParameteri(map, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTextureParameteri(map, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    }

    auto shader = std::make_shared<Shader>();
    shader->AddShader(ReadShaderSource("shaders/SimpleFacade.vsh"), ShaderType::Vertex);
    // The rooms' own functions, so that both levels draw the same rooms.
    const std::string rooms = ReadShaderSource("shaders/InteriorWindow.fsh");
    const auto begin = rooms.find("const vec3 kGlass");
    std::string source = ReadShaderSource("shaders/SimpleFacade.fsh");
    const std::string marker = "// InteriorWindow.fsh's functions";
    source.replace(source.find(marker), marker.size(), rooms.substr(begin, rooms.find("void Write(") - begin));
    shader->AddShader(source, ShaderType::Fragment);
    shader->Link();
    surface_ = std::make_shared<Material>(gsl_lite::not_null{BuildingTrial::Surface(renderer)});
    facade_ = std::make_shared<Material>(gsl_lite::not_null{BuildingTrial::Surface(renderer)});
    facade_->SetGeometryPassShader(shader);
    for (std::size_t picture = 0; picture < kTilePictures; ++picture) {
        facade_->SetTexture(tiles.pictures.at(picture), Material::kFirstCustomTextureUnit + 1 + static_cast<unsigned>(picture));
    }
    // As InteriorWindowLook's: gSampler5 is its atlas.
    facade_->SetTexture(renderer.Assets().windows->Atlas(), Material::kFirstCustomTextureUnit);
    facade_->SetVector("atlas", {static_cast<float>(kRoomVariants), static_cast<float>(kWindowRooms), static_cast<float>(kFaceTexels), kFurnitureDepth});
    facade_->SetTexture(windows_, Material::kFirstCustomTextureUnit + kTilePictures + 1);
    facade_->SetTexture(dice_, Material::kFirstCustomTextureUnit + kTilePictures + 2);
    Compare(false);
    formSeconds_ = Since(start) / 1000.0;
}

SimpleCity::~SimpleCity() { glDeleteTextures(1, &windows_); glDeleteTextures(1, &dice_); }

void SimpleCity::SetDistricts(float meters) {
    size_ = meters * kScale;
    districts_.clear();
}

void SimpleCity::Set(std::uint64_t building, bool simple) {
    const vec3 place = places_.at(building);
    District& district = districts_[{static_cast<int>(std::floor(place.x / size_)), static_cast<int>(std::floor(place.z / size_))}];
    if (simple ? district.simple.insert(building).second : district.simple.erase(building) > 0) {
        district.stale = true;
    }
}

void SimpleCity::Build(District& district) {
    ModelData model;
    std::vector<Item> boxes;
    for (const std::uint64_t id : district.simple) {
        const SimpleForm& form = forms_.at(id);
        const auto base = static_cast<std::uint32_t>(model.vertices.size());
        model.vertices.insert(model.vertices.end(), form.walls.begin(), form.walls.end());
        for (std::uint32_t quad = 0; quad < form.walls.size(); quad += 4) {
            for (const std::uint32_t corner : {0U, 1U, 2U, 0U, 2U, 3U}) {
                model.indices.push_back(base + quad + corner);
            }
        }
        boxes.insert(boxes.end(), form.boxes.begin(), form.boxes.end());
    }
    district.triangles = model.indices.size() / 3;
    for (const Item& box : boxes) {
        district.triangles += static_cast<std::size_t>(box.mesh->GetNumFaces());
    }
    district.walls = model.indices.empty() ? nullptr : std::make_unique<Mesh>(gsl_lite::not_null{surface_}, std::move(model));
    district.boxes = BatchCopies(boxes);
    district.stale = false;
}

SimpleCity::Work SimpleCity::Update(double budget) {
    Work work;
    for (auto& [square, district] : districts_) {
        if (district.stale && work.milliseconds < budget) {
            const auto start = Clock::now();
            Build(district);
            const double spent = Since(start);
            work.milliseconds += spent;
            work.longest = std::max(work.longest, spent);
            ++work.districts;
        }
    }
    return work;
}

void SimpleCity::Submit(RenderQueue& queue) const {
    for (const auto& [square, district] : districts_) {
        if (district.walls != nullptr) {
            queue.SubmitOpaqueMesh(*district.walls, Transform{}, facade_);
        }
        for (const MeshBatch& batch : district.boxes) {
            queue.SubmitOpaqueBatch(batch);
        }
    }
}

std::size_t SimpleCity::Draws() const {
    std::size_t draws = 0;
    for (const auto& [square, district] : districts_) {
        draws += district.boxes.size() + (district.walls != nullptr ? 1 : 0);
    }
    return draws;
}

std::size_t SimpleCity::Triangles() const {
    std::size_t triangles = 0;
    for (const auto& [square, district] : districts_) {
        triangles += district.triangles;
    }
    return triangles;
}

}  // namespace mechapunk::trial
