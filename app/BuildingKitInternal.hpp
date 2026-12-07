#pragma once

// The building lab's builder, shared by BuildingKit.cpp (the storeys: slabs,
// walls, windows, roofs and parapets on the lot's tiles) and
// BuildingFeatures.cpp (roof gear, crowns, spires, signs, canopies,
// porticos, helipads, docks, chimneys and tanks).

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

#include <glm/common.hpp>

#include "BuildingKit.hpp"
#include "LabInterior.hpp"

namespace mechapunk::kit {

using glm::vec3;

inline std::uint32_t Hash(std::uint64_t seed, std::uint32_t salt) {
    std::uint64_t hash = ((seed + 1) * 0x9E3779B97F4A7C15ULL) + (salt * 0xC2B2AE3D27D4EB4FULL);
    hash ^= hash >> 31U;
    hash *= 0xD6E8FEB86659FD93ULL;
    hash ^= hash >> 29U;
    return static_cast<std::uint32_t>(hash >> 16U);
}

struct Rect {
    int x0{};
    int x1{};
    int z0{};
    int z1{};
};

// A run of outside wall: along x (`alongX`) or z, on the grid line `line`,
// from `a0` to `a1`, facing `out` (+1 or -1) on the other axis.
struct Edge {
    bool alongX{};
    int line{};
    int a0{};
    int a1{};
    float out{};
    int mass{};
};

// A gap in a wall: `s0`..`s1` along it, `y0`..`y1` above the slab top.
struct Opening {
    float s0{};
    float s1{};
    float y0{};
    float y1{};
    bool mullions{false};
};

// Which mass holds each tile of the lot on one floor (-1: none). The first
// mass in the list wins where two overlap.
class Floorplate {
public:
    Floorplate(int width, int depth) : width_(width), depth_(depth), cells_(static_cast<std::size_t>(width * depth), -1) {}
    Floorplate(const std::vector<Mass>& masses, int width, int depth, std::uint32_t floor) : Floorplate(width, depth) {
        for (int index = static_cast<int>(masses.size()) - 1; index >= 0; --index) {
            const Mass& mass = masses[static_cast<std::size_t>(index)];
            if (floor < mass.firstFloor || floor >= mass.endFloor) {
                continue;
            }
            for (int z = mass.z0; z < mass.z1; ++z) {
                for (int x = mass.x0; x < mass.x1; ++x) {
                    cells_[static_cast<std::size_t>((z * width_) + x)] = index;
                }
            }
        }
    }
    [[nodiscard]] int At(int x, int z) const {
        return x < 0 || z < 0 || x >= width_ || z >= depth_ ? -1 : cells_[static_cast<std::size_t>((z * width_) + x)];
    }
    [[nodiscard]] int Width() const { return width_; }
    [[nodiscard]] int Depth() const { return depth_; }
    [[nodiscard]] bool Empty() const {
        return std::ranges::all_of(cells_, [](int cell) { return cell < 0; });
    }

private:
    int width_;
    int depth_;
    std::vector<int> cells_;
};

// The tiles where `keep` holds, as few rectangles as a greedy merge gives.
template <typename Keep>
std::vector<Rect> RectsWhere(int width, int depth, Keep keep) {
    std::vector<char> used(static_cast<std::size_t>(width * depth), 0);
    std::vector<Rect> rects;
    const auto free = [&](int x, int z) { return keep(x, z) && used[static_cast<std::size_t>((z * width) + x)] == 0; };
    for (int z = 0; z < depth; ++z) {
        for (int x = 0; x < width; ++x) {
            if (!free(x, z)) {
                continue;
            }
            int x1 = x + 1;
            while (x1 < width && free(x1, z)) {
                ++x1;
            }
            int z1 = z + 1;
            while (z1 < depth) {
                bool row = true;
                for (int cx = x; cx < x1 && row; ++cx) {
                    row = free(cx, z1);
                }
                if (!row) {
                    break;
                }
                ++z1;
            }
            for (int cz = z; cz < z1; ++cz) {
                for (int cx = x; cx < x1; ++cx) {
                    used[static_cast<std::size_t>((cz * width) + cx)] = 1;
                }
            }
            rects.push_back({x, x1, z, z1});
        }
    }
    return rects;
}

// The edges of the tiles where `inside` holds that face a tile where
// `outside` holds, joined into runs of one mass.
template <typename Inside, typename Outside>
std::vector<Edge> EdgesWhere(int width, int depth, Inside inside, Outside outside, const Floorplate& plate) {
    std::vector<Edge> edges;
    const auto run = [&](bool alongX, int line, int a, int mass, float out) {
        if (!edges.empty()) {
            Edge& last = edges.back();
            if (last.alongX == alongX && last.line == line && last.out == out && last.a1 == a && last.mass == mass) {
                last.a1 = a + 1;
                return;
            }
        }
        edges.push_back({alongX, line, a, a + 1, out, mass});
    };
    for (const int dir : {-1, 1}) {
        for (int z = 0; z < depth; ++z) {
            for (int x = 0; x < width; ++x) {
                if (inside(x, z) && outside(x, z + dir)) {
                    run(true, dir > 0 ? z + 1 : z, x, plate.At(x, z), static_cast<float>(dir));
                }
            }
        }
        for (int x = 0; x < width; ++x) {
            for (int z = 0; z < depth; ++z) {
                if (inside(x, z) && outside(x + dir, z)) {
                    run(false, dir > 0 ? x + 1 : x, z, plate.At(x, z), static_cast<float>(dir));
                }
            }
        }
    }
    return edges;
}

class Builder {
public:
    Builder(const KitParams& params, std::vector<KitPiece>& pieces)
        : p_(params), rules_(RulesOf(params.style)), masses_(MassingOf(params)), pieces_(pieces),
          interior_(PlanInterior(params)) {
        for (const Mass& mass : masses_) {
            top_ = std::max(top_, mass.endFloor);
        }
    }

    void Build() {
        for (std::uint32_t floor = 0; floor < top_; ++floor) {
            Floor(floor);
        }
        Features();
        // Centre the lot on the origin.
        const vec3 shift{static_cast<float>(p_.lotWidth) * 0.5F, 0.0F, static_cast<float>(p_.lotDepth) * 0.5F};
        for (KitPiece& piece : pieces_) {
            piece.minimum -= shift;
            piece.maximum -= shift;
        }
    }

private:
    [[nodiscard]] Floorplate PlateAt(std::uint32_t floor) const {
        return {masses_, p_.lotWidth, p_.lotDepth, floor};
    }
    [[nodiscard]] float Base(std::uint32_t floor) const { return static_cast<float>(floor) * p_.floorHeight; }
    [[nodiscard]] const Mass& MassOf(int index) const { return masses_.at(static_cast<std::size_t>(index)); }
    // Inside a hall above its first floor: no slab, the wall runs on.
    [[nodiscard]] bool HallInside(int index, std::uint32_t floor) const {
        return index >= 0 && MassOf(index).kind == MassKind::Hall && floor > MassOf(index).firstFloor;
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

    // A block on an edge: `s0`..`s1` along it, `y0`..`y1` high, `d0`..`d1`
    // out from its line (negative inward).
    void AddAlong(const Edge& edge, float s0, float s1, float y0, float y1, float d0, float d1, PieceKind kind) {
        const auto line = static_cast<float>(edge.line);
        const auto a = static_cast<float>(edge.a0);
        if (edge.alongX) {
            Add({a + s0, y0, line + (edge.out * d0)}, {a + s1, y1, line + (edge.out * d1)}, kind);
        } else {
            Add({line + (edge.out * d0), y0, a + s0}, {line + (edge.out * d1), y1, a + s1}, kind);
        }
    }

    void Floor(std::uint32_t floor) {
        floor_ = floor;
        const Floorplate plate = PlateAt(floor);
        const Floorplate above = PlateAt(floor + 1);
        base_ = Base(floor);
        slabTop_ = base_ + p_.slabThickness;
        ceiling_ = base_ + p_.floorHeight;
        const int w = p_.lotWidth;
        const int d = p_.lotDepth;
        // The slab, round the well the stair comes up through.
        const LabRect well = StairWell(p_, interior_, floor);
        for (const Rect& rect : RectsWhere(w, d, [&](int x, int z) {
                 return plate.At(x, z) >= 0 && !HallInside(plate.At(x, z), floor);
             })) {
            const LabRect r{static_cast<float>(rect.x0), static_cast<float>(rect.x1), static_cast<float>(rect.z0), static_cast<float>(rect.z1)};
            const bool cut = well.Width() > 0.0F && well.x0 < r.x1 && well.x1 > r.x0 && well.z0 < r.z1 && well.z1 > r.z0;
            if (!cut) {
                Add({r.x0, base_, r.z0}, {r.x1, slabTop_, r.z1}, PieceKind::Slab);
                continue;
            }
            const float z0 = std::max(r.z0, well.z0);
            const float z1 = std::min(r.z1, well.z1);
            Add({r.x0, base_, r.z0}, {r.x1, slabTop_, z0}, PieceKind::Slab);
            Add({r.x0, base_, z1}, {r.x1, slabTop_, r.z1}, PieceKind::Slab);
            Add({r.x0, base_, z0}, {std::max(r.x0, well.x0), slabTop_, z1}, PieceKind::Slab);
            Add({std::min(r.x1, well.x1), base_, z0}, {r.x1, slabTop_, z1}, PieceKind::Slab);
        }
        const auto occupied = [&](int x, int z) { return plate.At(x, z) >= 0; };
        const auto empty = [&](int x, int z) { return plate.At(x, z) < 0; };
        for (const Edge& edge : EdgesWhere(w, d, occupied, empty, plate)) {
            Wall(edge);
        }
        // The roof over tiles nothing stands on, with a parapet where it meets
        // the open air.
        const auto roof = [&](int x, int z) {
            const int here = plate.At(x, z);
            const int up = above.At(x, z);
            (void)here;
            return here >= 0 && up < 0;
        };
        for (const Rect& rect : RectsWhere(w, d, roof)) {
            Add({static_cast<float>(rect.x0), ceiling_, static_cast<float>(rect.z0)},
                {static_cast<float>(rect.x1), ceiling_ + p_.slabThickness, static_cast<float>(rect.z1)},
                PieceKind::Slab);
        }
        const float y0 = ceiling_ + p_.slabThickness;
        for (const Edge& edge : EdgesWhere(w, d, roof, empty, plate)) {
            const auto length = static_cast<float>(edge.a1 - edge.a0);
            AddAlong(edge, 0.0F, length, y0, y0 + p_.parapetHeight, -0.25F, p_.slabProjection, PieceKind::Parapet);
            AddAlong(edge, 0.0F, length, y0 + p_.parapetHeight, y0 + p_.parapetHeight + 0.08F, -0.3F,
                     p_.slabProjection + 0.05F, PieceKind::Frame);
        }
    }

    [[nodiscard]] FacadeKit KitOf(const Mass& mass) const {
        switch (mass.kind) {
            case MassKind::Glass: return FacadeKit::Curtain;
            case MassKind::Hall:
                // Workshops and factories light their halls from high bands of
                // glass; cinemas, theaters, warehouses and turbine halls are blind.
                return p_.style == LabStyle::Shed || p_.style == LabStyle::Factory ? FacadeKit::Ribbon
                                                                                     : FacadeKit::Blank;
            default:
                if (mass.ownFacade && p_.kitFromStyle) {
                    return mass.facade;
                }
                return p_.kitFromStyle ? rules_.kit : p_.kit;
        }
    }

    [[nodiscard]] std::vector<std::pair<float, float>> Bays(float length) const {
        std::vector<std::pair<float, float>> bays;
        const int count = std::max(1, static_cast<int>(std::lround(length / std::max(p_.bayWidth, 1.0F))));
        for (int index = 0; index < count; ++index) {
            bays.emplace_back(length * static_cast<float>(index) / static_cast<float>(count),
                              length * static_cast<float>(index + 1) / static_cast<float>(count));
        }
        return bays;
    }

    [[nodiscard]] std::vector<Opening> Openings(const Edge& edge, const Mass& mass, float length) const {
        std::vector<Opening> openings;
        const float clear = p_.floorHeight - p_.slabThickness;
        const bool street = edge.alongX && edge.out > 0.0F && edge.line == p_.lotDepth;
        const float pier = p_.pierWidth * 0.5F;
        const FacadeKit kit = KitOf(mass);
        if (floor_ == 0 && street && rules_.shopfront && mass.kind == MassKind::Block) {
            for (const auto& [a, b] : Bays(length)) {
                openings.push_back({a + pier, b - pier, 0.0F, std::min(p_.shopfrontHead, clear - 0.1F), true});
            }
            return openings;
        }
        if (length < 1.5F) {
            return openings;
        }
        switch (kit) {
            case FacadeKit::Curtain:
            case FacadeKit::Fins:
            case FacadeKit::Panoramic:
                openings.push_back({0.0F, length, 0.0F, clear, true});
                break;
            case FacadeKit::Ribbon:
                if (mass.kind == MassKind::Hall) {
                    openings.push_back({p_.pierWidth, length - p_.pierWidth, clear - 1.8F, clear - 0.4F, true});
                } else if (length > (2.0F * p_.pierWidth) + 0.5F) {
                    openings.push_back({p_.pierWidth, length - p_.pierWidth, p_.sill, p_.head, true});
                }
                break;
            case FacadeKit::Grid:
                for (const auto& [a, b] : Bays(length)) {
                    if (b - a > p_.pierWidth + 0.4F) {
                        openings.push_back({a + pier, b - pier, p_.sill, p_.head, true});
                    }
                }
                break;
            case FacadeKit::Punched:
                if (Modern()) {
                    ModernOpenings(WindowOf(edge), length, openings);
                    break;
                }
                for (const auto& [a, b] : Bays(length)) {
                    const float width = std::min(p_.windowWidth, (b - a) - 0.4F);
                    const float middle = (a + b) * 0.5F;
                    openings.push_back({middle - (width * 0.5F), middle + (width * 0.5F), p_.sill, p_.head, false});
                }
                break;
            case FacadeKit::Deco:
                for (const auto& [a, b] : Bays(length)) {
                    if (b - a > p_.pierWidth + 0.6F) {
                        openings.push_back({a + pier, b - pier, p_.sill, p_.head, true});
                    }
                }
                break;
            case FacadeKit::Blank:
            case FacadeKit::Louvres:
                break;
        }
        DeckDoors(edge, openings);
        return openings;
    }

    // On deck access, each home's door and the core's hall open onto the
    // walkway: glass doors, the windows beside them moved out of the way.
    void DeckDoors(const Edge& edge, std::vector<Opening>& openings) const {
        if (p_.style != LabStyle::Gallery || !edge.alongX || edge.out < 0.0F || floor_ >= interior_.floors.size()) {
            return;
        }
        const LabFloorPlan& plan = interior_.floors[floor_];
        if (std::abs(static_cast<float>(edge.line) - (plan.inside.z1 + p_.wallThickness)) > 0.01F) {
            return;
        }
        const float clear = p_.floorHeight - p_.slabThickness;
        std::vector<Opening> doors;
        const auto door = [&](float x, float width) {
            const float s = x - static_cast<float>(edge.a0);
            doors.push_back({s - (width * 0.5F), s + (width * 0.5F), 0.0F, std::min(2.2F, clear - 0.1F), true});
        };
        for (const LabUnit& unit : plan.units) {
            door(unit.doorX, 1.0F);
        }
        door((plan.core.x0 + plan.core.x1) * 0.5F, 2.4F);
        std::erase_if(openings, [&](const Opening& window) {
            return std::ranges::any_of(doors, [&](const Opening& d) { return window.s0 < d.s1 + 0.15F && window.s1 > d.s0 - 0.15F; });
        });
        openings.insert(openings.end(), doors.begin(), doors.end());
    }

    void Wall(const Edge& edge) {
        const Mass& mass = MassOf(edge.mass);
        const auto length = static_cast<float>(edge.a1 - edge.a0);
        const float thick = p_.wallThickness;
        const bool inside = HallInside(edge.mass, floor_);
        const float bottom = inside ? base_ : slabTop_;
        const FacadeKit kit = KitOf(mass);
        const bool curtain = kit == FacadeKit::Curtain || kit == FacadeKit::Fins || kit == FacadeKit::Panoramic;
        if (mass.kind == MassKind::Open) {
            // A parking deck: the slab edge and a parapet with a rail, open above.
            AddAlong(edge, 0.0F, length, base_, slabTop_, 0.0F, p_.slabProjection, PieceKind::Slab);
            AddAlong(edge, 0.0F, length, slabTop_, slabTop_ + 0.9F, -0.25F, 0.0F, PieceKind::Wall);
            AddAlong(edge, 0.0F, length, slabTop_ + 0.9F, slabTop_ + 1.05F, -0.2F, -0.05F, PieceKind::Rail);
            for (float s = 0.0F; s < length; s += 7.5F) {
                AddAlong(edge, s, s + 0.4F, slabTop_, ceiling_, -0.6F, -0.2F, PieceKind::Wall);
            }
            return;
        }
        const bool deco = kit == FacadeKit::Deco && !inside;
        if (!inside && !curtain && !deco) {
            AddAlong(edge, 0.0F, length, base_, slabTop_, 0.0F, p_.slabProjection, PieceKind::Slab);
        }
        std::vector<Opening> openings = Openings(edge, mass, length);
        std::ranges::sort(openings, {}, &Opening::s0);
        const float top = ceiling_;
        // Art deco: dark panels between the piers, running over the slab edge,
        // so nothing breaks the vertical lines.
        const float from = deco ? base_ : bottom;
        // Megatowers are grey concrete, not the tenements' brick.
        const PieceKind concrete = mass.ownFacade || Modern() ? PieceKind::Slab : PieceKind::Wall;
        const auto solid = [&](float s0, float s1, float y0, float y1) {
            y0 = std::max(y0, from);
            if (s1 - s0 > 1e-3F && y1 - y0 > 1e-3F) {
                AddAlong(edge, s0, s1, y0, y1, -thick, deco ? -0.06F : 0.0F, deco ? PieceKind::Spandrel : concrete);
            }
        };
        if (deco) {
            const float half = p_.pierWidth * 0.5F;
            for (const auto& [a, b] : Bays(length)) {
                const float at = std::max(a, half);
                AddAlong(edge, at - half, at + half, base_, ceiling_, -thick, p_.pierDepth, PieceKind::Wall);
                if (b >= length - 0.01F) {
                    AddAlong(edge, length - (2.0F * half), length, base_, ceiling_, -thick, p_.pierDepth, PieceKind::Wall);
                }
            }
        }
        if (kit == FacadeKit::Louvres && !inside) {
            // Machine floors: horizontal blades over a blind wall, steel
            // posts every 3 m.
            for (float y = slabTop_ + 0.15F; y + 0.06F < ceiling_ - 0.05F; y += std::max(0.25F, p_.louvreSpacing)) {
                AddAlong(edge, 0.0F, length, y, y + 0.06F, 0.0F, 0.22F, PieceKind::Louvre);
            }
            for (float s = 0.0F; s < length; s += 3.0F) {
                AddAlong(edge, s, s + 0.15F, base_, ceiling_, 0.0F, 0.28F, PieceKind::Frame);
            }
        }
        Clutter(edge, mass, length, openings);
        if (deco && p_.ornaments && floor_ > 0) {
            // A relief panel under every window.
            // (under the sill when the window is framed).
            for (const Opening& opening : openings) {
                const float sill = Framed(kit, opening) ? 0.12F * (opening.y1 - opening.y0) / 1.6F : 0.0F;
                if (opening.y0 - sill > 0.6F) {
                    OrnamentAlong(edge, opening.s0 + 0.05F, opening.s1 - 0.05F, slabTop_ + 0.08F,
                                  slabTop_ + opening.y0 - sill - 0.06F, -0.06F, 0.06F, Ornament::Relief,
                                  PieceKind::Frame);
                }
            }
        }
        float cursor = 0.0F;
        for (const Opening& opening : openings) {
            const float s0 = std::clamp(opening.s0, 0.0F, length);
            const float s1 = std::clamp(opening.s1, 0.0F, length);
            solid(cursor, s0, bottom, top);
            solid(s0, s1, bottom, slabTop_ + opening.y0);
            solid(s0, s1, slabTop_ + opening.y1, top);
            Fill(edge, opening, s0, s1, kit);
            cursor = std::max(cursor, s1);
        }
        solid(cursor, length, bottom, top);
        if (curtain) {
            AddAlong(edge, 0.0F, length, base_, slabTop_ + 0.05F, -0.02F, 0.04F, PieceKind::Spandrel);
        }
        if (kit == FacadeKit::Fins) {
            for (float s = 0.0F; s <= length + 0.01F; s += p_.finSpacing) {
                const float at = std::clamp(s, p_.finWidth * 0.5F, length - (p_.finWidth * 0.5F));
                AddAlong(edge, at - (p_.finWidth * 0.5F), at + (p_.finWidth * 0.5F), base_, ceiling_, 0.0F,
                         p_.finDepth, PieceKind::Fin);
            }
        }
        const bool deck = rules_.deck && floor_ > 0 && edge.alongX && edge.out > 0.0F;
        if (deck) {
            constexpr float kDeck = 1.6F;
            AddAlong(edge, 0.0F, length, base_, slabTop_, 0.0F, kDeck, PieceKind::Slab);
            AddAlong(edge, 0.0F, length, slabTop_ + 1.0F, slabTop_ + 1.08F, kDeck - 0.08F, kDeck, PieceKind::Rail);
            for (float s = 0.05F; s < length; s += 1.75F) {
                AddAlong(edge, s, s + 0.06F, slabTop_, slabTop_ + 1.0F, kDeck - 0.07F, kDeck - 0.01F, PieceKind::Rail);
            }
        }
    }

    // What the years bolt onto a wall: an AC unit under some windows, and a
    // pipe running up some walls (the same place on every floor).
    void Clutter(const Edge& edge, const Mass& mass, float length, const std::vector<Opening>& openings) {
        // The dorm keeps its walls clean: no AC units, no pipes.
        if (p_.clutter <= 0.0F || mass.kind == MassKind::Glass || floor_ == 0 || p_.style == LabStyle::Dorm) {
            return;
        }
        const auto key = static_cast<std::uint32_t>((edge.line * 131) + (edge.a0 * 7) + (edge.alongX ? 3 : 5) +
                                                    (edge.out > 0.0F ? 11 : 0));
        const auto chance = static_cast<std::uint32_t>(p_.clutter * 1000.0F);
        const float out = KitOf(mass) == FacadeKit::Deco ? p_.pierDepth : 0.0F;
        if (KitOf(mass) == FacadeKit::Panoramic) {
            return;  // Offices keep their glass clear.
        }
        if (p_.ornaments && Residential()) {
            AirCons(edge, mass, openings);
            if (Hash(p_.seed, key) % 1000U < chance / 2 && length > 4.0F) {
                // The cyberpunk homes' pipes run up a corner, clear of the windows.
                const float s = Modern() ? (Hash(p_.seed, key + 1) % 2U == 0U ? 0.35F : length - 0.35F)
                                         : 1.0F + (static_cast<float>(Hash(p_.seed, key + 1) % 100U) / 100.0F * (length - 2.0F));
                AddAlong(edge, s - 0.1F, s + 0.1F, base_, ceiling_, out + 0.05F, out + 0.25F, PieceKind::Clutter);
            }
            return;
        }
        if (Hash(p_.seed, key) % 1000U < chance / 2 && length > 4.0F) {
            const float s = 1.0F + (static_cast<float>(Hash(p_.seed, key + 1) % 100U) / 100.0F * (length - 2.0F));
            AddAlong(edge, s - 0.1F, s + 0.1F, base_, ceiling_, out + 0.05F, out + 0.25F, PieceKind::Clutter);
        }
        std::uint32_t index = 0;
        for (const Opening& opening : openings) {
            ++index;
            if (opening.y0 < 0.5F || Hash(p_.seed, key + (floor_ * 977U) + (index * 31U)) % 1000U >= chance / 3) {
                continue;
            }
            const float middle = (opening.s0 + opening.s1) * 0.5F;
            const float y = slabTop_ + opening.y0;
            AddAlong(edge, middle - 0.45F, middle + 0.45F, y - 0.75F, y - 0.1F, out, out + 0.55F, PieceKind::Clutter);
        }
    }

    // A home's window gets a frame, a sill and a hood modelled in Forma.
    [[nodiscard]] bool Framed(FacadeKit kit, const Opening& opening) const {
        return p_.ornaments && p_.windowFrames && Residential() && !Modern() && floor_ > 0 && opening.y0 > 0.3F &&
               (kit == FacadeKit::Punched || kit == FacadeKit::Deco);
    }
    // Sash windows for the homes of most buildings, in openings narrow enough.
    [[nodiscard]] bool Sashed(float width) const { return width <= 2.3F && Hash(p_.seed, 901U) % 8U != 7U; }
    [[nodiscard]] bool Residential() const {
        using enum LabStyle;
        return p_.style == Dorm || p_.style == Slab || p_.style == Setback || p_.style == Terraced ||
               p_.style == Gallery || p_.style == PointTower || p_.style == TwinTowers;
    }
    // The cyberpunk homes: concrete, and windows of their own (BuildingWindows.cpp).
    [[nodiscard]] bool Modern() const {
        using enum LabStyle;
        return p_.style == Slab || p_.style == Setback || p_.style == Terraced || p_.style == Gallery;
    }

    void Fill(const Edge& edge, const Opening& opening, float s0, float s1, FacadeKit kit) {
        if (kit == FacadeKit::Panoramic) {
            Panorama(edge, opening, s0, s1);
            return;
        }
        if (kit == FacadeKit::Punched && Modern() && opening.y0 > 0.2F) {
            ModernWindow(edge, opening, s0, s1, WindowOf(edge));
            return;
        }
        const float recess = std::min(p_.glassRecess, p_.wallThickness - 0.03F);
        const float y0 = slabTop_ + opening.y0;
        const float y1 = slabTop_ + opening.y1;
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
            AddAlong(edge, cuts[index - 1], cuts[index], y0, y1, -recess - 0.03F, -recess, PieceKind::Glass);
        }
        if (Framed(kit, opening)) {
            WindowFrame(edge, opening, s0, s1);
            return;
        }
        for (std::size_t index = 1; index + 1 < cuts.size(); ++index) {
            AddAlong(edge, cuts[index] - frame, cuts[index] + frame, y0, y1, -recess - 0.05F, -recess + 0.05F,
                     PieceKind::Frame);
        }
        AddAlong(edge, s0, s1, y1 - p_.frameWidth, y1, -recess - 0.05F, -recess + 0.03F, PieceKind::Frame);
        AddAlong(edge, s0, s1, y0, y0 + p_.frameWidth, -recess - 0.05F, -recess + 0.05F, PieceKind::Frame);
    }

    // Everything that is not a storey: roof gear, crowns, spires, signs,
    // canopies, porticos, helipads.
    void Features();
    void RoofGear(const Mass& mass, std::uint32_t salt);
    void BuildWarehouse();
    void BuildFactory();
    void Chimney(float x, float z, float half, float height);
    void CityMarks(const Mass* highest);
    void Ornaments(const Mass* highest);
    void Entrance();
    void Parapets(const Mass& mass);
    void Braces(const Mass& mass);
    void Bevels(const Mass& mass);
    void Beams(const Mass& highest);
    void Panorama(const Edge& edge, const Opening& opening, float s0, float s1);
    void WindowFrame(const Edge& edge, const Opening& opening, float s0, float s1);
    void AirCons(const Edge& edge, const Mass& mass, const std::vector<Opening>& openings);
    [[nodiscard]] HomeWindow WindowOf(const Edge& edge) const;
    void ModernOpenings(HomeWindow window, float length, std::vector<Opening>& openings) const;
    void ModernWindow(const Edge& edge, const Opening& opening, float s0, float s1, HomeWindow window);
    void AddOrnament(vec3 a, vec3 b, Ornament ornament, PieceKind kind, std::uint8_t facing);
    void OrnamentAlong(const Edge& edge, float s0, float s1, float y0, float y1, float d0, float d1, Ornament ornament,
                       PieceKind kind);
    [[nodiscard]] std::vector<const Mass*> TopsOf() const;
    void Docks(const Mass& hall, float x0, float x1);
    float RoofOf(const Mass& mass) const { return Base(mass.endFloor) + p_.slabThickness; }
    float fhTop(const Mass& mass) const { return Base(mass.endFloor); }

    const KitParams& p_;
    const StyleRules& rules_;
    std::vector<Mass> masses_;
    std::vector<KitPiece>& pieces_;
    std::uint32_t top_{};
    std::uint32_t floor_{};
    std::uint32_t glassIndex_{};
    float base_{};
    float slabTop_{};
    float ceiling_{};
    LabInterior interior_;
};

}  // namespace mechapunk::kit
