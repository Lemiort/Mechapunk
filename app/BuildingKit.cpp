// The building lab's generator: the masses of a style, cut into floors on the
// lot's 1 m grid, and each floor built from elemental pieces along the
// outline of its tiles. See BuildingKit.hpp.

#include "BuildingKit.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

#include <glm/common.hpp>

namespace mechapunk {
namespace {

using glm::vec3;

std::uint32_t Hash(std::uint64_t seed, std::uint32_t salt) {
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
        : p_(params), rules_(RulesOf(params.style)), masses_(MassingOf(params)), pieces_(pieces) {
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
        for (const Rect& rect : RectsWhere(w, d, [&](int x, int z) {
                 return plate.At(x, z) >= 0 && !HallInside(plate.At(x, z), floor);
             })) {
            Add({static_cast<float>(rect.x0), base_, static_cast<float>(rect.z0)},
                {static_cast<float>(rect.x1), slabTop_, static_cast<float>(rect.z1)}, PieceKind::Slab);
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
            case MassKind::Hall: return p_.style == LabStyle::Shed ? FacadeKit::Ribbon : FacadeKit::Blank;
            default: return p_.kitFromStyle ? rules_.kit : p_.kit;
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
                for (const auto& [a, b] : Bays(length)) {
                    const float width = std::min(p_.windowWidth, (b - a) - 0.4F);
                    const float middle = (a + b) * 0.5F;
                    openings.push_back({middle - (width * 0.5F), middle + (width * 0.5F), p_.sill, p_.head, false});
                }
                break;
            case FacadeKit::Blank:
                break;
        }
        return openings;
    }

    void Wall(const Edge& edge) {
        const Mass& mass = MassOf(edge.mass);
        const auto length = static_cast<float>(edge.a1 - edge.a0);
        const float thick = p_.wallThickness;
        const bool inside = HallInside(edge.mass, floor_);
        const float bottom = inside ? base_ : slabTop_;
        const FacadeKit kit = KitOf(mass);
        const bool curtain = kit == FacadeKit::Curtain || kit == FacadeKit::Fins;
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
        if (!inside && !curtain) {
            AddAlong(edge, 0.0F, length, base_, slabTop_, 0.0F, p_.slabProjection, PieceKind::Slab);
        }
        std::vector<Opening> openings = Openings(edge, mass, length);
        std::ranges::sort(openings, {}, &Opening::s0);
        const float top = ceiling_;
        const auto solid = [&](float s0, float s1, float y0, float y1) {
            if (s1 - s0 > 1e-3F && y1 - y0 > 1e-3F) {
                AddAlong(edge, s0, s1, y0, y1, -thick, 0.0F, PieceKind::Wall);
            }
        };
        float cursor = 0.0F;
        for (const Opening& opening : openings) {
            const float s0 = std::clamp(opening.s0, 0.0F, length);
            const float s1 = std::clamp(opening.s1, 0.0F, length);
            solid(cursor, s0, bottom, top);
            solid(s0, s1, bottom, slabTop_ + opening.y0);
            solid(s0, s1, slabTop_ + opening.y1, top);
            Fill(edge, opening, s0, s1);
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

    void Fill(const Edge& edge, const Opening& opening, float s0, float s1) {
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
    void Crown(const Mass& mass);
    float RoofOf(const Mass& mass) const { return Base(mass.endFloor) + p_.slabThickness; }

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
};

void Builder::RoofGear(const Mass& mass, std::uint32_t salt) {
    const float top = RoofOf(mass);
    const auto x0 = static_cast<float>(mass.x0);
    const auto x1 = static_cast<float>(mass.x1);
    const auto z0 = static_cast<float>(mass.z0);
    const auto z1 = static_cast<float>(mass.z1);
    const float cx = (x0 + x1) * 0.5F;
    const float cz = (z0 + z1) * 0.5F;
    // The machine room over the lifts, with its own roof slab.
    const float hw = std::min(4.0F, (x1 - x0) * 0.25F);
    const float hd = std::min(3.0F, (z1 - z0) * 0.25F);
    Add({cx - hw, top, cz - hd}, {cx + hw, top + 3.0F, cz + hd}, PieceKind::Roof);
    Add({cx - hw - 0.2F, top + 3.0F, cz - hd - 0.2F}, {cx + hw + 0.2F, top + 3.2F, cz + hd + 0.2F}, PieceKind::Slab);
    if (!p_.roofGear) {
        return;
    }
    const auto spot = [&](std::uint32_t key) {
        const float u = static_cast<float>(Hash(p_.seed, salt + key) % 100) / 100.0F;
        const float v = static_cast<float>(Hash(p_.seed, salt + key + 40) % 100) / 100.0F;
        return std::pair{x0 + 1.5F + (u * std::max(0.0F, x1 - x0 - 3.0F)), z0 + 1.5F + (v * std::max(0.0F, z1 - z0 - 3.0F))};
    };
    const auto [tx, tz] = spot(1);
    for (const float dx : {-0.8F, 0.8F}) {
        for (const float dz : {-0.8F, 0.8F}) {
            Add({tx + dx - 0.08F, top, tz + dz - 0.08F}, {tx + dx + 0.08F, top + 1.2F, tz + dz + 0.08F}, PieceKind::Frame);
        }
    }
    Add({tx - 1.1F, top + 1.2F, tz - 1.1F}, {tx + 1.1F, top + 3.2F, tz + 1.1F}, PieceKind::Roof);
    const std::uint32_t vents = 2 + (Hash(p_.seed, salt + 2) % 3);
    for (std::uint32_t vent = 0; vent < vents; ++vent) {
        const auto [vx, vz] = spot(10 + vent);
        const float h = 0.8F + (0.4F * static_cast<float>(Hash(p_.seed, salt + 20 + vent) % 3));
        Add({vx - 0.4F, top, vz - 0.4F}, {vx + 0.4F, top + h, vz + 0.4F}, PieceKind::Roof);
        Add({vx - 0.5F, top + h, vz - 0.5F}, {vx + 0.5F, top + h + 0.1F, vz + 0.5F}, PieceKind::Frame);
    }
    Add({cx - 0.06F, top + 3.2F, cz - 0.06F}, {cx + 0.06F, top + 8.0F, cz + 0.06F}, PieceKind::Frame);
    Add({cx - 0.15F, top + 8.0F, cz - 0.15F}, {cx + 0.15F, top + 8.3F, cz + 0.15F}, PieceKind::Beacon);
}

void Builder::Crown(const Mass& mass) {
    const float top = RoofOf(mass);
    const float h = p_.crownHeight;
    if (h <= 0.1F) {
        return;
    }
    const auto x0 = static_cast<float>(mass.x0);
    const auto x1 = static_cast<float>(mass.x1);
    const auto z0 = static_cast<float>(mass.z0);
    const auto z1 = static_cast<float>(mass.z1);
    for (float x = x0; x <= x1 + 0.01F; x += 1.2F) {
        for (const float z : {z0, z1}) {
            Add({x - 0.08F, top, z - 0.35F}, {x + 0.08F, top + h, z + 0.35F}, PieceKind::Fin);
        }
    }
    for (float z = z0; z <= z1 + 0.01F; z += 1.2F) {
        for (const float x : {x0, x1}) {
            Add({x - 0.35F, top, z - 0.08F}, {x + 0.35F, top + h, z + 0.08F}, PieceKind::Fin);
        }
    }
    Add({x0 - 0.35F, top + h - 0.3F, z0 - 0.35F}, {x1 + 0.35F, top + h, z0 + 0.35F}, PieceKind::Fin);
    Add({x0 - 0.35F, top + h - 0.3F, z1 - 0.35F}, {x1 + 0.35F, top + h, z1 + 0.35F}, PieceKind::Fin);
    Add({x0 - 0.35F, top + h - 0.3F, z0 - 0.35F}, {x0 + 0.35F, top + h, z1 + 0.35F}, PieceKind::Fin);
    Add({x1 - 0.35F, top + h - 0.3F, z0 - 0.35F}, {x1 + 0.35F, top + h, z1 + 0.35F}, PieceKind::Fin);
}

void Builder::Features() {
    if (masses_.empty()) {
        return;
    }
    floor_ = top_ - 1;
    const auto w = static_cast<float>(p_.lotWidth);
    const auto d = static_cast<float>(p_.lotDepth);
    const float fh = p_.floorHeight;
    // The tops of the masses nothing stands on.
    std::vector<const Mass*> tops;
    for (const Mass& mass : masses_) {
        const Floorplate above = PlateAt(mass.endFloor);
        const int cx = (mass.x0 + mass.x1) / 2;
        const int cz = (mass.z0 + mass.z1) / 2;
        if (above.At(cx, cz) < 0 && mass.kind != MassKind::Open) {
            tops.push_back(&mass);
        }
    }
    const Mass* highest = nullptr;
    for (const Mass* mass : tops) {
        if (highest == nullptr || mass->endFloor > highest->endFloor) {
            highest = mass;
        }
    }
    using enum LabStyle;
    switch (p_.style) {
        case Shed: {
            // Monitor roof lights along the hall.
            const float top = RoofOf(masses_.front());
            for (float x = 4.0F; x + 5.0F < w - 2.0F; x += 7.5F) {
                Add({x, top, 3.0F}, {x + 0.2F, top + 1.6F, d - 3.0F}, PieceKind::Wall);
                Add({x + 4.8F, top, 3.0F}, {x + 5.0F, top + 1.6F, d - 3.0F}, PieceKind::Wall);
                Add({x + 0.2F, top + 0.2F, 3.0F}, {x + 4.8F, top + 1.4F, 3.05F}, PieceKind::Glass);
                Add({x + 0.2F, top + 0.2F, d - 3.05F}, {x + 4.8F, top + 1.4F, d - 3.0F}, PieceKind::Glass);
                Add({x - 0.2F, top + 1.6F, 2.7F}, {x + 5.2F, top + 1.85F, d - 2.7F}, PieceKind::Roof);
            }
            return;
        }
        case ParkingGarage:
            for (float x = 4.0F; x < w - 2.0F; x += 10.0F) {
                for (float z = 4.0F; z < d - 2.0F; z += 10.0F) {
                    const float top = Base(top_) - p_.floorHeight + p_.slabThickness;
                    Add({x - 0.08F, top, z - 0.08F}, {x + 0.08F, top + 5.0F, z + 0.08F}, PieceKind::Frame);
                    Add({x - 0.4F, top + 5.0F, z - 0.15F}, {x + 0.4F, top + 5.15F, z + 0.15F}, PieceKind::Sign);
                }
            }
            return;
        case MiniMarket: {
            // A canopy over the shopfront and a lit sign band above it.
            Add({0.0F, 3.0F, d}, {w, 3.25F, d + 2.5F}, PieceKind::Roof);
            Add({w * 0.1F, 3.3F, d + 0.05F}, {w * 0.9F, 4.0F, d + 0.25F}, PieceKind::Sign);
            for (std::uint32_t unit = 0; unit < 2; ++unit) {
                const float x = 2.0F + (static_cast<float>(unit) * 3.0F);
                const float top = Base(top_) + p_.slabThickness;
                Add({x, top, 2.0F}, {x + 1.6F, top + 1.0F, 3.2F}, PieceKind::Roof);
            }
            return;
        }
        default:
            break;
    }
    for (const Mass* mass : tops) {
        if (mass->kind == MassKind::Hall || mass->kind == MassKind::Glass) {
            continue;
        }
        const bool tower = mass->firstFloor > 0 && (p_.style == Skyscraper || p_.style == PointTower ||
                                                    p_.style == TwinTowers || p_.style == OfficeTower);
        if (mass == highest || tower) {
            RoofGear(*mass, static_cast<std::uint32_t>(mass - masses_.data()) * 100U);
        }
        if (tower) {
            Crown(*mass);
        }
    }
    switch (p_.style) {
        case Skyscraper: {
            const float top = RoofOf(*highest) + 3.2F;
            const float cx = (static_cast<float>(highest->x0 + highest->x1)) * 0.5F;
            const float cz = (static_cast<float>(highest->z0 + highest->z1)) * 0.5F;
            for (float level = 0.0F; level < p_.spireHeight; level += 4.0F) {
                const float half = 0.6F * (1.0F - (level / (p_.spireHeight * 1.2F)));
                Add({cx - half, top + level, cz - half}, {cx + half, top + level + 4.0F, cz + half}, PieceKind::Fin);
            }
            Add({cx - 0.3F, top + p_.spireHeight, cz - 0.3F}, {cx + 0.3F, top + p_.spireHeight + 0.6F, cz + 0.3F},
                PieceKind::Beacon);
            break;
        }
        case Hospital: {
            // A helipad on the central bar, and a lit cross on the street wing.
            const Mass& bar = masses_.back();
            const float top = RoofOf(bar);
            const float cx = static_cast<float>(bar.x0 + bar.x1) * 0.5F;
            const float cz = static_cast<float>(bar.z0 + bar.z1) * 0.5F;
            Add({cx - 6.0F, top + 1.2F, cz - 6.0F}, {cx + 6.0F, top + 1.5F, cz + 6.0F}, PieceKind::Slab);
            for (const float dx : {-5.0F, 5.0F}) {
                for (const float dz : {-5.0F, 5.0F}) {
                    Add({cx + dx - 0.2F, top, cz + dz - 0.2F}, {cx + dx + 0.2F, top + 1.2F, cz + dz + 0.2F},
                        PieceKind::Frame);
                    Add({cx + dx - 0.15F, top + 1.5F, cz + dz - 0.15F}, {cx + dx + 0.15F, top + 1.7F, cz + dz + 0.15F},
                        PieceKind::Beacon);
                }
            }
            Add({cx - 2.5F, top + 1.5F, cz - 0.4F}, {cx + 2.5F, top + 1.55F, cz + 0.4F}, PieceKind::Frame);
            Add({cx - 2.5F, top + 1.5F, cz - 3.0F}, {cx - 1.7F, top + 1.55F, cz + 3.0F}, PieceKind::Frame);
            Add({cx + 1.7F, top + 1.5F, cz - 3.0F}, {cx + 2.5F, top + 1.55F, cz + 3.0F}, PieceKind::Frame);
            const float sy = Base(2) + 1.0F;
            const float sx = static_cast<float>(p_.wingWidth) * 0.5F;
            Add({sx - 2.0F, sy - 0.5F, d + 0.05F}, {sx + 2.0F, sy + 0.5F, d + 0.3F}, PieceKind::Sign);
            Add({sx - 0.5F, sy - 2.0F, d + 0.05F}, {sx + 0.5F, sy + 2.0F, d + 0.3F}, PieceKind::Sign);
            break;
        }
        case Mall: {
            // The name over the atrium.
            const Mass& atrium = masses_.front();
            const float y = Base(atrium.endFloor) - 2.5F;
            Add({static_cast<float>(atrium.x0) + 1.0F, y, d + 0.05F},
                {static_cast<float>(atrium.x1) - 1.0F, y + 1.8F, d + 0.35F}, PieceKind::Sign);
            break;
        }
        case Cinema: {
            // A marquee over the lobby doors and a tall sign on the hall's front.
            Add({w * 0.2F, fh, d}, {w * 0.8F, fh + 0.5F, d + 4.0F}, PieceKind::Roof);
            Add({w * 0.2F, fh + 0.5F, d + 3.8F}, {w * 0.8F, fh + 1.4F, d + 4.05F}, PieceKind::Sign);
            const float hallFront = d - 8.0F;
            Add({w * 0.3F, Base(2) + 1.5F, hallFront + 0.05F}, {w * 0.7F, Base(2) + 6.0F, hallFront + 0.3F},
                PieceKind::Sign);
            break;
        }
        case Theater: {
            // A portico of columns before the lobby, under a deep entablature.
            const float top = Base(2);
            const float front = d - 0.8F;
            const float count = std::max(4.0F, std::floor((w - 4.0F) / 3.5F));
            for (float index = 0.0F; index <= count; index += 1.0F) {
                const float x = 2.0F + (index * (w - 4.0F) / count);
                Add({x - 0.4F, 0.0F, front - 0.4F}, {x + 0.4F, top, front + 0.4F}, PieceKind::Wall);
            }
            Add({0.0F, top, d - 3.0F}, {w, top + 1.2F, d}, PieceKind::Wall);
            Add({0.0F, top + 1.2F, d - 3.0F}, {w, top + 1.5F, d + 0.2F}, PieceKind::Frame);
            Add({w * 0.25F, top - 1.6F, d - 3.0F}, {w * 0.75F, top - 0.6F, d - 2.95F}, PieceKind::Sign);
            break;
        }
        case PoliceStation: {
            Add({w * 0.35F, fh - 0.6F, d + 0.05F}, {w * 0.65F, fh - 0.1F, d + 0.3F}, PieceKind::Sign);
            const float top = RoofOf(masses_.front());
            Add({2.0F, top, 2.0F}, {2.4F, top + 14.0F, 2.4F}, PieceKind::Frame);
            Add({1.9F, top + 14.0F, 1.9F}, {2.5F, top + 14.4F, 2.5F}, PieceKind::Beacon);
            break;
        }
        default:
            break;
    }
}

}  // namespace

std::vector<KitPiece> GenerateBuilding(const KitParams& params) {
    std::vector<KitPiece> pieces;
    const KitParams clamped = Clamped(params);
    if (clamped.floors == 0) {
        return pieces;
    }
    Builder(clamped, pieces).Build();
    return pieces;
}

}  // namespace mechapunk
