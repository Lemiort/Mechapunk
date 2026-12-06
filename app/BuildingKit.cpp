// The building lab's generator: a building of elemental pieces along the
// outlines of its plates. See BuildingKit.hpp.

#include "BuildingKit.hpp"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

#include <glm/common.hpp>

#include "Plates.hpp"

namespace mechapunk {
namespace {

using glm::vec3;

constexpr float kEpsilon = 0.01F;

std::uint32_t Hash(std::uint64_t id, std::uint32_t salt) {
    std::uint64_t hash = ((id + 1) * 0x9E3779B97F4A7C15ULL) + (salt * 0xC2B2AE3D27D4EB4FULL);
    hash ^= hash >> 31U;
    hash *= 0xD6E8FEB86659FD93ULL;
    hash ^= hash >> 29U;
    return static_cast<std::uint32_t>(hash >> 16U);
}

// A gap in a wall: `s0`..`s1` along it, `y0`..`y1` above the slab top.
struct Opening {
    float s0{};
    float s1{};
    float y0{};
    float y1{};
    enum class Fill : std::uint8_t { Glass, Louvre, Open } fill{Fill::Glass};
    bool mullions{false};
};

class Builder {
public:
    Builder(const KitParams& params, std::vector<KitPiece>& pieces)
        : p_(params), pieces_(pieces), core_(KitCore(params)) {}

    void Floor(std::uint32_t floor) {
        floor_ = floor;
        plate_ = KitPlate(p_, floor);
        base_ = static_cast<float>(floor) * p_.floorHeight;
        slabTop_ = base_ + p_.slabThickness;
        ceiling_ = base_ + p_.floorHeight;
        const FacadeKit kit = p_.kitFromStyle ? KitOfStyle(p_.style) : p_.kit;
        const bool curtain = kit == FacadeKit::Curtain || kit == FacadeKit::Fins;
        const float projection = curtain ? 0.0F : p_.slabProjection;
        for (const PlateRect& rect : RectsOf(plate_, core_)) {
            Add({rect.x0 - projection, base_, rect.z0 - projection},
                {rect.x1 + projection, slabTop_, rect.z1 + projection}, PieceKind::Slab);
        }
        for (const OutsideWall& wall : OutlineOf(plate_, core_)) {
            Wall(wall, kit);
        }
        const bool top = floor + 1 >= p_.floors;
        if (top || KitPlate(p_, floor + 1) != plate_) {
            Roof(top);
        }
    }

    void RoofGear() {
        const float top = (static_cast<float>(p_.floors) * p_.floorHeight) + p_.slabThickness;
        const std::uint32_t last = p_.floors - 1;
        floor_ = last;
        const sim::FloorPlate plate = KitPlate(p_, last);
        const std::vector<PlateRect> rects = RectsOf(plate, core_);
        const PlateRect& core = rects.front();
        const std::uint64_t id = p_.id;
        if (p_.style == sim::BuildingStyle::Shed) {
            // Monitor roofs: raised lanterns with glass sides.
            for (int lantern = 0; lantern < 3; ++lantern) {
                const float x0 = -10.0F + (7.5F * static_cast<float>(lantern));
                Add({x0, top, -6.0F}, {x0 + 0.2F, top + 1.6F, 6.0F}, PieceKind::Wall);
                Add({x0 + 4.8F, top, -6.0F}, {x0 + 5.0F, top + 1.6F, 6.0F}, PieceKind::Wall);
                for (const float z : {-6.0F, 5.95F}) {
                    Add({x0 + 0.2F, top + 0.2F, z}, {x0 + 4.8F, top + 1.4F, z + 0.05F},
                        PieceKind::Glass);
                }
                Add({x0 - 0.2F, top + 1.6F, -6.3F}, {x0 + 5.2F, top + 1.85F, 6.3F},
                    PieceKind::Roof);
            }
            return;
        }
        // The machine room over the core, a tank, vents and an aerial.
        const float roomTop = top + 3.0F;
        Add({core.x0 + 0.3F, top, std::max(core.z0 + 0.3F, -5.5F)},
            {core.x1 - 0.3F, roomTop, std::min(core.z1 - 0.3F, 1.5F)}, PieceKind::Roof);
        Add({core.x0 + 0.1F, roomTop, std::max(core.z0 + 0.1F, -5.7F)},
            {core.x1 - 0.1F, roomTop + 0.2F, std::min(core.z1 - 0.1F, 1.7F)}, PieceKind::Slab);
        if (!p_.roofGear) {
            return;
        }
        std::vector<const PlateRect*> wide;
        for (const PlateRect& rect : rects) {
            if (rect.kind != RectKind::Core && rect.x1 - rect.x0 > 3.0F && rect.z1 - rect.z0 > 4.0F) {
                wide.push_back(&rect);
            }
        }
        const auto spot = [&](std::uint32_t salt) {
            const PlateRect& rect = wide.empty() ? core : *wide.at(Hash(id, salt) % wide.size());
            const float u = static_cast<float>(Hash(id, salt + 50) % 100) / 100.0F;
            const float v = static_cast<float>(Hash(id, salt + 90) % 100) / 100.0F;
            return std::pair{rect.x0 + 1.5F + (u * std::max(0.0F, rect.x1 - rect.x0 - 3.0F)),
                             rect.z0 + 1.5F + (v * std::max(0.0F, rect.z1 - rect.z0 - 3.0F))};
        };
        const auto [tx, tz] = spot(1);
        for (const float dx : {-0.8F, 0.8F}) {
            for (const float dz : {-0.8F, 0.8F}) {
                Add({tx + dx - 0.08F, top, tz + dz - 0.08F}, {tx + dx + 0.08F, top + 1.2F, tz + dz + 0.08F},
                    PieceKind::Frame);
            }
        }
        Add({tx - 1.1F, top + 1.2F, tz - 1.1F}, {tx + 1.1F, top + 3.2F, tz + 1.1F}, PieceKind::Roof);
        const std::uint32_t vents = 2 + (Hash(id, 2) % 3);
        for (std::uint32_t vent = 0; vent < vents; ++vent) {
            const auto [vx, vz] = spot(10 + vent);
            const float h = 0.8F + (0.4F * static_cast<float>(Hash(id, 20 + vent) % 3));
            Add({vx - 0.4F, top, vz - 0.4F}, {vx + 0.4F, top + h, vz + 0.4F}, PieceKind::Roof);
            Add({vx - 0.5F, top + h, vz - 0.5F}, {vx + 0.5F, top + h + 0.1F, vz + 0.5F}, PieceKind::Frame);
        }
        const float ax = (core.x0 + core.x1) * 0.5F;
        Add({ax - 0.06F, roomTop, -2.0F}, {ax + 0.06F, roomTop + 5.0F, -1.88F}, PieceKind::Frame);
        Add({ax - 0.15F, roomTop + 5.0F, -2.09F}, {ax + 0.15F, roomTop + 5.3F, -1.79F}, PieceKind::Beacon);
        const bool tower = p_.style == sim::BuildingStyle::Skyscraper ||
                           p_.style == sim::BuildingStyle::PointTower ||
                           p_.style == sim::BuildingStyle::TwinTowers;
        if (tower) {
            // A crown of steel blades round the top.
            for (const OutsideWall& wall : OutlineOf(plate, core_)) {
                const float length = Length(wall);
                for (float s = 0.0F; s <= length + kEpsilon; s += 1.2F) {
                    AddAlong(wall, s - 0.08F, s + 0.08F, top, top + p_.crownHeight, -0.1F, 0.35F,
                             PieceKind::Fin);
                }
                AddAlong(wall, 0.0F, length, top + p_.crownHeight - 0.3F, top + p_.crownHeight,
                         -0.1F, 0.35F, PieceKind::Fin);
            }
        }
        if (p_.style == sim::BuildingStyle::Skyscraper) {
            const float cx = (core.x0 + core.x1) * 0.5F;
            for (float level = 0.0F; level < p_.spireHeight; level += 4.0F) {
                const float half = 0.6F * (1.0F - (level / (p_.spireHeight * 1.2F)));
                Add({cx - half, roomTop + level, -1.0F - half}, {cx + half, roomTop + level + 4.0F, -1.0F + half},
                    PieceKind::Fin);
            }
            Add({cx - 0.3F, roomTop + p_.spireHeight, -1.3F}, {cx + 0.3F, roomTop + p_.spireHeight + 0.6F, -0.7F},
                PieceKind::Beacon);
        }
    }

private:
    static float Length(const OutsideWall& wall) {
        return wall.z0 == wall.z1 ? wall.x1 - wall.x0 : wall.z1 - wall.z0;
    }

    void Add(vec3 a, vec3 b, PieceKind kind) {
        if (std::abs(b.x - a.x) < 1e-4F || std::abs(b.y - a.y) < 1e-4F || std::abs(b.z - a.z) < 1e-4F) {
            return;
        }
        KitPiece piece{.minimum = glm::min(a, b), .maximum = glm::max(a, b), .kind = kind, .floor = floor_};
        if (kind == PieceKind::Glass) {
            piece.index = glassIndex_++;
        }
        pieces_.push_back(piece);
    }

    // A block on a wall: `s0`..`s1` along it, `y0`..`y1` high, `d0`..`d1`
    // out from its line (negative inward).
    void AddAlong(const OutsideWall& wall, float s0, float s1, float y0, float y1, float d0, float d1,
                  PieceKind kind) {
        if (wall.z0 == wall.z1) {
            Add({wall.x0 + s0, y0, wall.z0 + (wall.outZ * d0)},
                {wall.x0 + s1, y1, wall.z0 + (wall.outZ * d1)}, kind);
        } else {
            Add({wall.x0 + (wall.outX * d0), y0, wall.z0 + s0},
                {wall.x0 + (wall.outX * d1), y1, wall.z0 + s1}, kind);
        }
    }

    // Stretches of a wall between bay edges: along x counted out from the
    // core, so they line up with the rooms; evenly on other walls.
    [[nodiscard]] std::vector<std::pair<float, float>> Bays(const OutsideWall& wall) const {
        std::vector<std::pair<float, float>> bays;
        const float length = Length(wall);
        const bool alongX = wall.z0 == wall.z1;
        if (alongX && !wall.core) {
            const float origin = wall.x0 >= CoreEast(core_) - kEpsilon ? CoreEast(core_) : CoreWest(core_);
            std::vector<float> edges{0.0F};
            const float first = std::ceil(((wall.x0 - origin) / kBayMeters) + kEpsilon);
            for (float bay = first;; bay += 1.0F) {
                const float s = origin + (bay * kBayMeters) - wall.x0;
                if (s >= length - kEpsilon) {
                    break;
                }
                if (s > kEpsilon) {
                    edges.push_back(s);
                }
            }
            edges.push_back(length);
            for (std::size_t index = 1; index < edges.size(); ++index) {
                bays.emplace_back(edges[index - 1], edges[index]);
            }
            return bays;
        }
        const int count = std::max(1, static_cast<int>(std::lround(length / kBayMeters)));
        for (int index = 0; index < count; ++index) {
            bays.emplace_back(length * static_cast<float>(index) / static_cast<float>(count),
                              length * static_cast<float>(index + 1) / static_cast<float>(count));
        }
        return bays;
    }

    [[nodiscard]] std::vector<Opening> Openings(const OutsideWall& wall, FacadeKit kit) const {
        std::vector<Opening> openings;
        const float length = Length(wall);
        const float clear = p_.floorHeight - p_.slabThickness;
        const bool street = floor_ == 0 && wall.outZ > 0.0F && wall.z0 >= kPlateHalfDepth - kEpsilon;
        const bool curtain = kit == FacadeKit::Curtain || kit == FacadeKit::Fins;
        const float pier = p_.pierWidth * 0.5F;
        if (plate_.plant) {
            openings.push_back({.s0 = 0.3F, .s1 = length - 0.3F, .y0 = 0.3F, .y1 = clear - 0.3F,
                                .fill = Opening::Fill::Louvre});
            return openings;
        }
        if (street) {
            for (const auto& [a, b] : Bays(wall)) {
                openings.push_back({.s0 = a + pier, .s1 = b - pier, .y0 = 0.0F,
                                    .y1 = std::min(p_.shopfrontHead, clear - 0.1F), .mullions = true});
            }
            return openings;
        }
        if (curtain) {
            openings.push_back({.s0 = 0.0F, .s1 = length, .y0 = 0.0F, .y1 = clear, .mullions = true});
            return openings;
        }
        if (wall.core) {
            for (const float middle : WindowsAlong(wall, core_)) {
                openings.push_back({.s0 = middle - (p_.slitWidth * 0.5F), .s1 = middle + (p_.slitWidth * 0.5F),
                                    .y0 = 0.4F, .y1 = clear - 0.3F});
            }
            return openings;
        }
        switch (kit) {
            case FacadeKit::Ribbon:
                if (length > (2.0F * p_.pierWidth) + 0.5F) {
                    openings.push_back({.s0 = p_.pierWidth, .s1 = length - p_.pierWidth, .y0 = p_.sill,
                                        .y1 = p_.head, .mullions = true});
                }
                break;
            case FacadeKit::Grid:
                for (const auto& [a, b] : Bays(wall)) {
                    if (b - a > p_.pierWidth + 0.4F) {
                        openings.push_back({.s0 = a + pier, .s1 = b - pier, .y0 = p_.sill, .y1 = p_.head,
                                            .mullions = true});
                    }
                }
                break;
            default:
                for (const float middle : WindowsAlong(wall, core_)) {
                    openings.push_back({.s0 = middle - (p_.windowWidth * 0.5F),
                                        .s1 = middle + (p_.windowWidth * 0.5F), .y0 = p_.sill,
                                        .y1 = p_.head});
                }
                break;
        }
        return openings;
    }

    void Wall(const OutsideWall& wall, FacadeKit kit) {
        const float length = Length(wall);
        const float clear = p_.floorHeight - p_.slabThickness;
        const float thick = p_.wallThickness;
        const bool curtain = kit == FacadeKit::Curtain || kit == FacadeKit::Fins;
        std::vector<Opening> openings = Openings(wall, kit);
        std::ranges::sort(openings, {}, &Opening::s0);
        // Solid wall round the openings.
        float cursor = 0.0F;
        const auto solid = [&](float s0, float s1, float y0, float y1) {
            if (s1 - s0 > 1e-3F && y1 - y0 > 1e-3F) {
                AddAlong(wall, s0, s1, slabTop_ + y0, slabTop_ + y1, -thick, 0.0F, PieceKind::Wall);
            }
        };
        for (const Opening& opening : openings) {
            const float s0 = std::clamp(opening.s0, 0.0F, length);
            const float s1 = std::clamp(opening.s1, 0.0F, length);
            solid(cursor, s0, 0.0F, clear);
            solid(s0, s1, 0.0F, opening.y0);
            solid(s0, s1, opening.y1, clear);
            Fill(wall, opening, s0, s1);
            cursor = std::max(cursor, s1);
        }
        solid(cursor, length, 0.0F, clear);
        if (curtain) {
            // Dark glass over the slab edge, so the glass reads as one skin.
            AddAlong(wall, 0.0F, length, base_, slabTop_ + 0.05F, -0.02F, 0.04F, PieceKind::Spandrel);
        }
        if (kit == FacadeKit::Fins && !wall.core) {
            for (float s = 0.0F; s <= length + kEpsilon; s += p_.finSpacing) {
                const float at = std::clamp(s, p_.finWidth * 0.5F, length - (p_.finWidth * 0.5F));
                AddAlong(wall, at - (p_.finWidth * 0.5F), at + (p_.finWidth * 0.5F), base_, ceiling_, 0.0F,
                         p_.finDepth, PieceKind::Fin);
            }
        }
        if (wall.gallery && !plate_.plant) {
            // The open deck along the corridor: the slab runs out, with a rail
            // and its posts at the edge.
            constexpr float kDeck = 1.5F;
            AddAlong(wall, 0.0F, length, base_, slabTop_, 0.0F, kDeck, PieceKind::Slab);
            AddAlong(wall, 0.0F, length, slabTop_ + 1.0F, slabTop_ + 1.08F, kDeck - 0.08F, kDeck,
                     PieceKind::Rail);
            for (float s = 0.05F; s < length; s += 1.75F) {
                AddAlong(wall, s, s + 0.06F, slabTop_, slabTop_ + 1.0F, kDeck - 0.07F, kDeck - 0.01F,
                         PieceKind::Rail);
            }
        }
    }

    void Fill(const OutsideWall& wall, const Opening& opening, float s0, float s1) {
        const float recess = std::min(p_.glassRecess, p_.wallThickness - 0.03F);
        const float y0 = slabTop_ + opening.y0;
        const float y1 = slabTop_ + opening.y1;
        switch (opening.fill) {
            case Opening::Fill::Open:
                return;
            case Opening::Fill::Louvre:
                for (float y = y0; y < y1; y += p_.louvreSpacing) {
                    AddAlong(wall, s0, s1, y, y + 0.05F, -recess - 0.12F, -recess, PieceKind::Louvre);
                }
                return;
            case Opening::Fill::Glass:
                break;
        }
        // One pane between each pair of mullions.
        std::vector<float> cuts{s0};
        if (opening.mullions && p_.mullionSpacing > 0.3F) {
            const int panes = std::max(1, static_cast<int>(std::lround((s1 - s0) / p_.mullionSpacing)));
            for (int pane = 1; pane < panes; ++pane) {
                cuts.push_back(s0 + ((s1 - s0) * static_cast<float>(pane) / static_cast<float>(panes)));
            }
        }
        cuts.push_back(s1);
        const float frame = p_.frameWidth * 0.5F;
        for (std::size_t index = 1; index < cuts.size(); ++index) {
            AddAlong(wall, cuts[index - 1], cuts[index], y0, y1, -recess - 0.03F, -recess, PieceKind::Glass);
        }
        for (std::size_t index = 1; index + 1 < cuts.size(); ++index) {
            AddAlong(wall, cuts[index] - frame, cuts[index] + frame, y0, y1, -recess - 0.05F, -recess + 0.05F,
                     PieceKind::Frame);
        }
        // Frame round the opening: head and sill.
        AddAlong(wall, s0, s1, y1 - p_.frameWidth, y1, -recess - 0.05F, -recess + 0.03F, PieceKind::Frame);
        AddAlong(wall, s0, s1, y0, y0 + p_.frameWidth, -recess - 0.05F, -recess + 0.05F, PieceKind::Frame);
    }

    // The roof over this floor where nothing stands on it: its slab and a
    // parapet along every edge open to the sky.
    void Roof(bool top) {
        const std::vector<PlateRect> above =
            top ? std::vector<PlateRect>{} : RectsOf(KitPlate(p_, floor_ + 1), core_);
        const auto covered = [&](float x, float z) {
            return std::ranges::any_of(above, [&](const PlateRect& rect) {
                return x > rect.x0 && x < rect.x1 && z > rect.z0 && z < rect.z1;
            });
        };
        const float projection = p_.slabProjection;
        for (const PlateRect& rect : RectsOf(plate_, core_)) {
            Add({rect.x0 - projection, ceiling_, rect.z0 - projection},
                {rect.x1 + projection, ceiling_ + p_.slabThickness, rect.z1 + projection}, PieceKind::Slab);
        }
        const float y0 = ceiling_ + p_.slabThickness;
        constexpr float kStep = 0.25F;
        for (const OutsideWall& wall : OutlineOf(plate_, core_)) {
            const float length = Length(wall);
            float start = -1.0F;
            const auto close = [&](float end) {
                if (start >= 0.0F && end - start > 0.2F) {
                    AddAlong(wall, start, end, y0, y0 + p_.parapetHeight, -0.25F, projection,
                             PieceKind::Parapet);
                    AddAlong(wall, start, end, y0 + p_.parapetHeight, y0 + p_.parapetHeight + 0.08F, -0.3F,
                             projection + 0.05F, PieceKind::Frame);
                }
                start = -1.0F;
            };
            for (float at = 0.0F; at < length; at += kStep) {
                const float s = std::min(at + (kStep * 0.5F), length);
                const bool alongX = wall.z0 == wall.z1;
                const float x = alongX ? wall.x0 + s : wall.x0 - (wall.outX * 0.5F);
                const float z = alongX ? wall.z0 - (wall.outZ * 0.5F) : wall.z0 + s;
                if (covered(x, z)) {
                    close(at);
                } else if (start < 0.0F) {
                    start = at;
                }
            }
            close(length);
        }
    }

    const KitParams& p_;
    std::vector<KitPiece>& pieces_;
    sim::CorePlace core_;
    sim::FloorPlate plate_;
    std::uint32_t floor_{};
    std::uint32_t glassIndex_{};
    float base_{};
    float slabTop_{};
    float ceiling_{};
};

}  // namespace

const char* FacadeKitName(FacadeKit kit) {
    switch (kit) {
        case FacadeKit::Punched: return "punched windows";
        case FacadeKit::Ribbon: return "ribbon windows";
        case FacadeKit::Curtain: return "curtain wall";
        case FacadeKit::Grid: return "structural grid";
        case FacadeKit::Fins: return "glass with fins";
    }
    return "?";
}

FacadeKit KitOfStyle(sim::BuildingStyle style) {
    switch (style) {
        case sim::BuildingStyle::Skyscraper: return FacadeKit::Fins;
        case sim::BuildingStyle::PointTower:
        case sim::BuildingStyle::TwinTowers: return FacadeKit::Curtain;
        case sim::BuildingStyle::Terraced:
        case sim::BuildingStyle::Stacked:
        case sim::BuildingStyle::Shed: return FacadeKit::Ribbon;
        case sim::BuildingStyle::Setback:
        case sim::BuildingStyle::Staggered: return FacadeKit::Grid;
        default: return FacadeKit::Punched;
    }
}

sim::CorePlace KitCore(const KitParams& params) {
    return params.customPlate ? params.core : sim::CoreOf(params.style);
}

sim::FloorPlate KitPlate(const KitParams& params, std::uint32_t floor) {
    if (params.customPlate) {
        const std::uint8_t most = params.core == sim::CorePlace::West ? 6 : 3;
        sim::FloorPlate plate;
        for (std::size_t side = 0; side < sim::kPlateSides; ++side) {
            const bool west = side >= 2;
            plate.bays.at(side) = (west && params.core == sim::CorePlace::West)
                                      ? std::uint8_t{0}
                                      : std::min(params.bays[side], most);
        }
        if (floor == 0) {
            // The ground floor is whole, as in the game.
            plate.bays = params.core == sim::CorePlace::West
                             ? std::array<std::uint8_t, sim::kPlateSides>{6, 6, 0, 0}
                             : std::array<std::uint8_t, sim::kPlateSides>{3, 3, 3, 3};
            return plate;
        }
        plate.slimCore = params.slimCore;
        return plate;
    }
    return sim::PlateOf(params.kind, params.style, sim::EntityId{params.id}, params.floors, floor);
}

std::vector<KitPiece> GenerateBuilding(const KitParams& params) {
    std::vector<KitPiece> pieces;
    if (params.floors == 0) {
        return pieces;
    }
    Builder builder(params, pieces);
    for (std::uint32_t floor = 0; floor < params.floors; ++floor) {
        builder.Floor(floor);
    }
    builder.RoofGear();
    return pieces;
}

}  // namespace mechapunk
