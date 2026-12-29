// REQ-285
// The outside walls of a building and their window cells. See FacadeKinds.hpp.

#include "FacadeKinds.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <tuple>
#include <utility>

#include "BuildingKitInternal.hpp"

namespace mechapunk {
namespace kit {

// Reads the builder's own rules for a wall.
class FacadeReader {
public:
    explicit FacadeReader(const Builder& builder) : builder_(builder) {}
    [[nodiscard]] const std::vector<Mass>& Masses() const { return builder_.masses_; }
    [[nodiscard]] FacadeKind KindOf(const Edge& edge, std::uint32_t floor) const {
        const KitParams& params = builder_.p_;
        const Mass& mass = builder_.MassOf(edge.mass);
        FacadeKind kind{.style = params.style, .kit = builder_.KitOf(mass), .block = mass.kind};
        const bool front = edge.alongX && edge.out > 0.0F;
        kind.shopfront = floor == 0 && front && edge.line == params.lotDepth && builder_.rules_.shopfront &&
                         mass.kind == MassKind::Block;
        kind.walkway = builder_.rules_.deck && floor > 0 && front;
        if (kind.kit == FacadeKit::Punched && builder_.Modern() && !kind.shopfront) {
            kind.window = builder_.WindowOf(edge);
        }
        return kind;
    }
    [[nodiscard]] std::size_t BaysOf(float length) const { return builder_.Bays(length).size(); }

private:
    const Builder& builder_;
};

}  // namespace kit

namespace {

using glm::vec3;

// How deep behind its wall's line a pane may stand, and how far before it.
constexpr float kDeepest = 0.75F;
constexpr float kProud = 0.05F;

// Facades with one run of glass from end to end, a pane to a cell.
bool IsStrip(const FacadeKind& kind) {
    if (kind.shopfront) {
        return false;
    }
    switch (kind.kit) {
        case FacadeKit::Ribbon:
        case FacadeKit::Curtain:
        case FacadeKit::Fins:
        case FacadeKit::Panoramic: return true;
        default: return kind.window == HomeWindow::Bands;
    }
}

// A pane on one floor of a wall: where its middle is along the wall.
struct Found {
    std::uint32_t piece{};
    float along{};
};

// Whether the panes stand evenly, one in each of as many cells.
bool Even(std::span<const Found> panes, float length) {
    const auto count = static_cast<float>(panes.size());
    for (std::size_t index = 0; index < panes.size(); ++index) {
        if (static_cast<std::size_t>(panes[index].along / length * count) != index) {
            return false;
        }
    }
    return true;
}

struct Layout {
    std::uint32_t cells{};
    std::vector<std::uint32_t> columns;  // Of each pane, along the edge.
};

Layout LayOut(const FacadeKind& kind, std::span<const Found> panes, float length, std::size_t bays) {
    Layout layout{.cells = static_cast<std::uint32_t>(bays)};
    const auto ownCells = [&] {
        layout.cells = static_cast<std::uint32_t>(panes.size());
        layout.columns.clear();
        for (std::uint32_t index = 0; index < panes.size(); ++index) {
            layout.columns.push_back(index);
        }
    };
    if (!panes.empty() && IsStrip(kind) && Even(panes, length)) {
        ownCells();
        return layout;
    }
    std::vector<std::uint32_t> held(bays, 0);
    for (const Found& pane : panes) {
        const auto column = std::min(static_cast<std::size_t>(std::max(pane.along, 0.0F) / length * static_cast<float>(bays)),
                                     bays - 1);
        ++held[column];
        layout.columns.push_back(static_cast<std::uint32_t>(column));
    }
    if (std::ranges::any_of(held, [](std::uint32_t count) { return count > kPanesPerCell; })) {
        ownCells();
    }
    return layout;
}

// A wall still growing floor by floor.
struct Growing {
    kit::Edge edge;
    std::size_t wall{};
};

bool SameEdge(const kit::Edge& a, const kit::Edge& b) {
    return std::tie(a.alongX, a.line, a.a0, a.a1, a.out, a.mass) == std::tie(b.alongX, b.line, b.a0, b.a1, b.out, b.mass);
}

}  // namespace

Facades FacadesOf(const KitParams& given, std::span<const KitPiece> pieces,
                  const std::function<WindowRoom(std::uint32_t)>& room) {
    const KitParams params = Clamped(given);
    std::vector<KitPiece> none;
    // Without its interior: planning that is slow, and walls do not need it.
    const kit::Builder builder(params, none, false);
    const kit::FacadeReader reader(builder);
    const vec3 middle{static_cast<float>(params.lotWidth) * 0.5F, 0.0F, static_cast<float>(params.lotDepth) * 0.5F};
    std::uint32_t floors = 0;
    for (const Mass& mass : reader.Masses()) {
        floors = std::max(floors, mass.endFloor);
    }
    // The panes by the floor they stand on, by height: a roof light counts to
    // the floor under it but stands over that floor's ceiling.
    Facades facades;
    std::vector<std::vector<std::uint32_t>> glass(floors);
    for (std::uint32_t index = 0; index < pieces.size(); ++index) {
        const KitPiece& piece = pieces[index];
        if (piece.kind != PieceKind::Glass && piece.kind != PieceKind::Panorama) {
            continue;
        }
        if (piece.hall.picture != HallPicture::None) {
            facades.loosePanes.push_back(index);
            continue;
        }
        const auto floor = static_cast<std::uint32_t>(std::max(piece.minimum.y, 0.0F) / params.floorHeight + 1e-3F);
        if (floor < floors) {
            glass[floor].push_back(index);
        } else {
            facades.loosePanes.push_back(index);
        }
    }

    std::vector<Growing> growing;
    for (std::uint32_t floor = 0; floor < floors; ++floor) {
        const kit::Floorplate plate(reader.Masses(), params.lotWidth, params.lotDepth, floor);
        std::vector<bool> placed(glass[floor].size(), false);
        std::vector<Growing> next;
        for (const kit::Edge& edge : kit::EdgesWhere(
                 params.lotWidth, params.lotDepth, [&](int x, int z) { return plate.At(x, z) >= 0; },
                 [&](int x, int z) { return plate.At(x, z) < 0; }, plate)) {
            const auto length = static_cast<float>(edge.a1 - edge.a0);
            std::vector<Found> panes;
            for (std::size_t at = 0; at < placed.size(); ++at) {
                const KitPiece& piece = pieces[glass[floor][at]];
                const vec3 size = piece.maximum - piece.minimum;
                if (placed[at] || (size.z <= size.x) != edge.alongX) {
                    continue;
                }
                const vec3 center = ((piece.minimum + piece.maximum) * 0.5F) + middle;
                const float along = (edge.alongX ? center.x : center.z) - static_cast<float>(edge.a0);
                const float out = edge.out * ((edge.alongX ? center.z : center.x) - static_cast<float>(edge.line));
                if (along > 0.0F && along < length && out > -kDeepest && out < kProud) {
                    placed[at] = true;
                    panes.push_back({.piece = glass[floor][at], .along = along});
                }
            }
            std::ranges::sort(panes, {}, &Found::along);
            FacadeKind kind = reader.KindOf(edge, floor);
            if (!panes.empty() && !kind.walkway) {
                kind.room = room(floor);
                kind.glazed = true;
            }
            if (kind.walkway) {
                for (const Found& pane : panes) {
                    facades.loosePanes.push_back(pane.piece);
                }
                panes.clear();
            }
            const Layout layout = LayOut(kind, panes, length, reader.BaysOf(length));

            // The wall goes on from the floor below when it looks the same.
            const auto below = std::ranges::find_if(growing, [&](const Growing& wall) {
                return SameEdge(wall.edge, edge) && facades.walls[wall.wall].kind == kind &&
                       facades.walls[wall.wall].cells == layout.cells;
            });
            const std::size_t index = below != growing.end() ? below->wall : facades.walls.size();
            // Left as seen from outside: a wall facing +z or -x runs along its
            // axis, the other two against it.
            const bool forward = edge.alongX == (edge.out > 0.0F);
            if (below == growing.end()) {
                const auto corner = [&](int a) {
                    const auto s = static_cast<float>(a);
                    const auto line = static_cast<float>(edge.line);
                    return (edge.alongX ? vec3{s, 0.0F, line} : vec3{line, 0.0F, s}) - middle;
                };
                facades.walls.push_back({.kind = kind,
                                         .left = corner(forward ? edge.a0 : edge.a1),
                                         .right = corner(forward ? edge.a1 : edge.a0),
                                         .outward = edge.alongX ? vec3{0.0F, 0.0F, edge.out} : vec3{edge.out, 0.0F, 0.0F},
                                         .firstFloor = floor,
                                         .floorHeight = params.floorHeight,
                                         .cells = layout.cells});
            }
            FacadeWall& wall = facades.walls[index];
            wall.endFloor = floor + 1;
            next.push_back({.edge = edge, .wall = index});

            // Numbered from the left within each cell.
            std::vector<std::uint32_t> held(layout.cells, 0);
            for (std::size_t step = 0; step < panes.size(); ++step) {
                const std::size_t at = forward ? step : panes.size() - 1 - step;
                const std::uint32_t column = forward ? layout.columns[at] : layout.cells - 1 - layout.columns[at];
                facades.panes.push_back({.piece = panes[at].piece,
                                         .wall = static_cast<std::uint32_t>(index),
                                         .column = column,
                                         .row = floor - wall.firstFloor,
                                         .number = held[column]++});
            }
        }
        for (std::size_t at = 0; at < placed.size(); ++at) {
            if (!placed[at]) {
                facades.loosePanes.push_back(glass[floor][at]);
            }
        }
        growing = std::move(next);
    }
    // In the order of the pieces, as the simple form draws them.
    std::ranges::sort(facades.loosePanes);
    return facades;
}

}  // namespace mechapunk
