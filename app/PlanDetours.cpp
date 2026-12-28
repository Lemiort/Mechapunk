// The detours a way takes round the walls of a floor (task S6, steps S6d
// and S6f): through a unit's own rooms, across an open zone round the rooms
// cut out of it, across an open floor to the core. See PlanDetours.hpp.

#include "PlanDetours.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace mechapunk {

// Whether the segment from a to b crosses the footprint of the box between
// (x0, z0) and (x1, z1), shrunk by a centimeter the way the layout tests'
// Crosses does (LayoutTests.cpp): grazing a door frame is fine, so a way may
// run close to a wall but never through one.
bool CrossesBox(glm::vec3 a, glm::vec3 b, float x0, float x1, float z0, float z1) {
    constexpr float kSlack = 0.01F;
    float enter = 0.0F;
    float exit = 1.0F;
    for (const int axis : {0, 2}) {
        const float low = (axis == 0 ? x0 : z0) + kSlack;
        const float high = (axis == 0 ? x1 : z1) - kSlack;
        const float at = axis == 0 ? a.x : a.z;
        const float delta = (axis == 0 ? b.x : b.z) - at;
        if (std::abs(delta) < 1e-6F) {
            if (at <= low || at >= high) {
                return false;
            }
            continue;
        }
        float near = (low - at) / delta;
        float far = (high - at) / delta;
        if (near > far) {
            std::swap(near, far);
        }
        enter = std::max(enter, near);
        exit = std::min(exit, far);
        if (enter >= exit) {
            return false;
        }
    }
    return true;
}

// What a way across the floor must round, of the floor's units but
// `except`, standing in `r`: a closed room whole - its rectangle and the
// walls on its edges, which it may carry as no wall of its own - and an open
// zone's chest-height walls. An open zone's floor holds the rooms cut out of
// it (a meeting room, a venue's bar), which a way across the zone or the
// open floor walks round.
std::vector<LabRect> WallsIn(const LabFloorPlan& plan, const LabRect& r, const LabUnit* except) {
    constexpr float kChest = 1.2F;     // The tests' chest height.
    constexpr float kPartition = 0.1F;  // Half a partition, standing on a room's edge.
    std::vector<LabRect> walls;
    const auto keep = [&](const LabRect& box) {
        if (box.x1 > r.x0 && box.x0 < r.x1 && box.z1 > r.z0 && box.z0 < r.z1) {
            walls.push_back(box);
        }
    };
    for (const LabUnit& other : plan.units) {
        if (other.block.Width() > 0.0F) {
            // An office zone's rooms: round all of them, its own too.
            // REQ-317
            constexpr float kHalf = 0.05F;
            keep({other.block.x0 - kHalf, other.block.x1 + kHalf, other.block.z0 - kHalf, other.block.z1 + kHalf});
            continue;
        }
        if (&other == except) {
            continue;
        }
        if (other.enclosure != LabEnclosure::Open) {
            keep({other.rect.x0 - kPartition, other.rect.x1 + kPartition, other.rect.z0 - kPartition,
                  other.rect.z1 + kPartition});
            continue;
        }
        const LabFrame frame = FrameOf(other);
        for (const LabWall& wall : other.walls) {
            if ((wall.height > 0.0F && wall.height < kChest) || wall.lintel) {
                continue;
            }
            keep(frame.World(wall.local));
        }
    }
    return walls;
}

// The stops a way from `spot` to `door` takes through its unit's own walls:
// the unit's chest-height walls (LabInteriorWalls.cpp emits them from the
// floor up - a home's lintels stand over their door gaps from the door's
// head up, a wall below the chest a leg may step over), routed round their
// ends and through the gaps they leave. The nodes are the two ends, a
// corner stood clear of every wall, the middle of every gap two walls in
// line leave and of every lintel; the chain is the fewest legs they allow,
// the shorter winning ties, each leg clear of every wall. Nothing where the
// direct line is clear already or no chain of legs clears them - the way
// then walks the direct line, as it always did. `StopsRound` routes between
// any `walls` inside `r`, `passes` (a home's lintels) its extra nodes;
// `StopsInsideUnit` round the unit's own walls and `others`, the walls of
// other units standing in it (`WallsIn`).
std::vector<glm::vec3> StopsRound(glm::vec3 spot, glm::vec3 door, const LabRect& r,
                                  const std::vector<LabRect>& walls,
                                  std::span<const glm::vec3> passes) {
    constexpr float kOff = 0.15F;   // How far a node stands clear of a wall.
    constexpr float kEdge = 0.15F;  // How far a node stays off the area's edges.
    const auto clear = [&](glm::vec3 a, glm::vec3 b) {
        return std::ranges::none_of(walls, [&](const LabRect& wall) {
            return CrossesBox(a, b, wall.x0, wall.x1, wall.z0, wall.z1);
        });
    };
    if (clear(spot, door)) {
        return {};
    }
    std::vector<glm::vec3> nodes;
    // A node stands clear of every wall: a corner of one wall may stand in
    // another (a room's corner in the core's).
    const auto add = [&](float x, float z) {
        const glm::vec3 node{std::clamp(x, r.x0 + kEdge, r.x1 - kEdge), 0.0F,
                             std::clamp(z, r.z0 + kEdge, r.z1 - kEdge)};
        if (std::ranges::none_of(walls, [&](const LabRect& wall) {
                return node.x > wall.x0 && node.x < wall.x1 && node.z > wall.z0 && node.z < wall.z1;
            })) {
            nodes.push_back(node);
        }
    };
    nodes.push_back(spot);
    for (const LabRect& wall : walls) {
        add(wall.x0 - kOff, wall.z0 - kOff);
        add(wall.x1 + kOff, wall.z0 - kOff);
        add(wall.x0 - kOff, wall.z1 + kOff);
        add(wall.x1 + kOff, wall.z1 + kOff);
    }
    // The gaps between walls in line: walls sharing their thin span, the
    // nearer one's far end against the next one's near end - a door's width
    // across, the way through the unit's rooms.
    for (std::size_t i = 0; i < walls.size(); ++i) {
        const bool alongX = walls[i].Width() > walls[i].Depth();
        const float end = alongX ? walls[i].x1 : walls[i].z1;
        float nextStart = 0.0F;
        float thin0 = 0.0F;
        float thin1 = 0.0F;
        bool found = false;
        for (std::size_t j = 0; j < walls.size(); ++j) {
            if (i == j || (walls[j].Width() > walls[j].Depth()) != alongX) {
                continue;
            }
            const float thinA0 = alongX ? walls[i].z0 : walls[i].x0;
            const float thinA1 = alongX ? walls[i].z1 : walls[i].x1;
            const float thinB0 = alongX ? walls[j].z0 : walls[j].x0;
            const float thinB1 = alongX ? walls[j].z1 : walls[j].x1;
            const float start = alongX ? walls[j].x0 : walls[j].z0;
            const float overlap = std::min(thinA1, thinB1) - std::max(thinA0, thinB0);
            if (overlap >= 0.01F && start > end && (!found || start < nextStart)) {
                found = true;
                nextStart = start;
                thin0 = std::max(thinA0, thinB0);
                thin1 = std::min(thinA1, thinB1);
            }
        }
        if (found && nextStart - end > 0.05F) {
            add(alongX ? (end + nextStart) * 0.5F : (thin0 + thin1) * 0.5F,
                alongX ? (thin0 + thin1) * 0.5F : (end + nextStart) * 0.5F);
        }
    }
    for (const glm::vec3& pass : passes) {
        add(pass.x, pass.z);
    }
    nodes.push_back(door);
    const std::size_t goal = nodes.size() - 1;
    // The chain from the spot to the door: Dijkstra by legs, ties by length
    // (each leg adds one, so the fewer-legs-first order never worsens).
    std::vector<int> legs(nodes.size(), -1);
    std::vector<float> lengths(nodes.size(), 0.0F);
    std::vector<int> cameFrom(nodes.size(), -1);
    std::vector<char> settled(nodes.size(), 0);
    legs[0] = 0;
    for (;;) {
        std::size_t now = nodes.size();
        for (std::size_t i = 0; i < nodes.size(); ++i) {
            if (settled[i] || legs[i] < 0) {
                continue;
            }
            if (now == nodes.size() || legs[i] < legs[now] ||
                (legs[i] == legs[now] && lengths[i] < lengths[now])) {
                now = i;
            }
        }
        if (now == nodes.size() || now == goal) {
            break;
        }
        settled[now] = 1;
        for (std::size_t to = 0; to < nodes.size(); ++to) {
            if (to == now || settled[to] || !clear(nodes[now], nodes[to])) {
                continue;
            }
            const glm::vec3 delta = nodes[to] - nodes[now];
            const float length = lengths[now] + std::sqrt((delta.x * delta.x) + (delta.z * delta.z));
            const int legCount = static_cast<int>(legs[now]) + 1;
            if (legs[to] < 0 || legCount < legs[to] || (legCount == legs[to] && length < lengths[to])) {
                legs[to] = legCount;
                lengths[to] = length;
                cameFrom[to] = static_cast<int>(now);
            }
        }
    }
    if (legs[goal] < 0) {
        return {};
    }
    std::vector<glm::vec3> points;
    for (std::size_t at = goal;;) {
        points.push_back(nodes[at]);
        if (cameFrom[at] < 0) {
            break;
        }
        at = static_cast<std::size_t>(cameFrom[at]);
    }
    std::ranges::reverse(points);
    points.erase(points.begin());  // The spot: the way's first stop.
    points.pop_back();             // The door: the caller adds it.
    return points;
}

std::vector<glm::vec3> StopsInsideUnit(glm::vec3 spot, glm::vec3 door, const LabUnit& unit,
                                       std::span<const LabRect> others) {
    constexpr float kChest = 1.2F;  // The tests' chest height.
    const LabFrame frame = FrameOf(unit);
    const bool home = unit.enclosure == LabEnclosure::Home;
    std::vector<LabRect> walls;
    std::vector<glm::vec3> lintels;
    for (const LabWall& wall : unit.walls) {
        if (home && wall.lintel) {
            const LabRect box = frame.World(wall.local);
            lintels.push_back({(box.x0 + box.x1) * 0.5F, 0.0F, (box.z0 + box.z1) * 0.5F});
            continue;
        }
        if (wall.height > 0.0F && wall.height < kChest) {
            continue;
        }
        walls.push_back(frame.World(wall.local));
    }
    walls.insert(walls.end(), others.begin(), others.end());
    return StopsRound(spot, door, unit.rect, walls, lintels);
}

// REQ-317
std::vector<LabRect> VoidsIn(const LabFloorPlan& plan) {
    constexpr float kGap = 0.65F;  // Two outside walls' insets: no void.
    std::vector<LabRect> floor{plan.core};
    floor.insert(floor.end(), plan.halls.begin(), plan.halls.end());
    for (const LabUnit& unit : plan.units) {
        floor.push_back(unit.rect);
    }
    std::vector<float> xs{plan.inside.x0, plan.inside.x1};
    std::vector<float> zs{plan.inside.z0, plan.inside.z1};
    for (const LabRect& rect : floor) {
        xs.insert(xs.end(), {rect.x0, rect.x1});
        zs.insert(zs.end(), {rect.z0, rect.z1});
    }
    for (std::vector<float>* lines : {&xs, &zs}) {
        std::ranges::sort(*lines);
        lines->erase(std::unique(lines->begin(), lines->end(), [](float a, float b) { return b - a < 0.01F; }), lines->end());
    }
    const std::size_t columns = xs.size() - 1;
    const std::size_t rows = zs.size() - 1;
    std::vector<char> open(columns * rows, 0);
    for (std::size_t row = 0; row < rows; ++row) {
        for (std::size_t column = 0; column < columns; ++column) {
            const float x = (xs[column] + xs[column + 1]) * 0.5F;
            const float z = (zs[row] + zs[row + 1]) * 0.5F;
            open[(row * columns) + column] = static_cast<char>(
                std::ranges::any_of(floor, [&](const LabRect& rect) { return x > rect.x0 && x < rect.x1 && z > rect.z0 && z < rect.z1; }));
        }
    }
    // Slits between two pieces of floor are walls' insets, not voids.
    const std::vector<char> floors = open;
    const auto close = [&](std::size_t lines, std::size_t count, const std::vector<float>& at, auto cell) {
        for (std::size_t line = 0; line < lines; ++line) {
            for (std::size_t from = 1; from < count; ++from) {
                std::size_t to = from;
                while (to < count && floors[cell(line, to)] == 0) {
                    ++to;
                }
                if (to > from && to < count && floors[cell(line, from - 1)] != 0 && at[to] - at[from] < kGap) {
                    for (std::size_t index = from; index < to; ++index) {
                        open[cell(line, index)] = 1;
                    }
                }
                from = std::max(from, to);
            }
        }
    };
    close(rows, columns, xs, [&](std::size_t row, std::size_t column) { return (row * columns) + column; });
    close(columns, rows, zs, [&](std::size_t column, std::size_t row) { return (row * columns) + column; });
    std::vector<LabRect> voids;
    for (std::size_t row = 0; row < rows; ++row) {
        for (std::size_t column = 0; column < columns; ++column) {
            const std::size_t from = column;
            while (column < columns && open[(row * columns) + column] == 0) {
                ++column;
            }
            if (column == from) {
                continue;
            }
            const LabRect strip{xs[from], xs[column], zs[row], zs[row + 1]};
            const auto above = std::ranges::find_if(voids, [&](const LabRect& rect) { return rect.x0 == strip.x0 && rect.x1 == strip.x1 && rect.z1 == strip.z0; });
            if (above != voids.end()) {
                above->z1 = strip.z1;
            } else {
                voids.push_back(strip);
            }
        }
    }
    return voids;
}

// REQ-317
std::vector<glm::vec3> StopsThroughOffices(const std::optional<glm::vec3>& spot, const LabUnit& unit, glm::vec3 toward) {
    constexpr float kStep = 0.45F;  // Before and past a door.
    const float u0 = unit.rect.x0;
    const float v0 = unit.rect.z0;
    const auto at = [&](float u, float v) { return glm::vec3{u0 + u, 0.0F, v0 + v}; };
    const auto far = [](glm::vec3 a, glm::vec3 b) { return ((a.x - b.x) * (a.x - b.x)) + ((a.z - b.z) * (a.z - b.z)); };
    std::vector<glm::vec3> stops;
    if (!spot.has_value()) {
        // The way out of the rooms nearest the core.
        const LabDoor* best = nullptr;
        for (const LabDoor& door : unit.doors) {
            if (door.to < 0 && (best == nullptr || far(at(door.u, door.v), toward) < far(at(best->u, best->v), toward))) {
                best = &door;
            }
        }
        if (best != nullptr) {
            stops.push_back(at(best->u + (best->du * kStep), best->v + (best->dv * kStep)));
        }
        return stops;
    }
    glm::vec3 now = spot.value();
    const auto holds = [&](const LabRoom& room) {
        const LabRect& r = room.local;
        return now.x >= u0 + r.x0 && now.x <= u0 + r.x1 && now.z >= v0 + r.z0 && now.z <= v0 + r.z1;
    };
    const auto found = std::ranges::find_if(unit.rooms, holds);
    int room = found == unit.rooms.end() ? -1 : static_cast<int>(found - unit.rooms.begin());
    // From room to corridor to link to the open floor: three doors at most.
    for (int doors = 0; doors < 4 && room >= 0; ++doors) {
        const LabDoor* best = nullptr;
        for (const LabDoor& door : unit.doors) {
            if (door.from == room && (best == nullptr || far(at(door.u, door.v), now) < far(at(best->u, best->v), now))) {
                best = &door;
            }
        }
        if (best == nullptr) {
            break;
        }
        const LabRoom& from = unit.rooms[static_cast<std::size_t>(room)];
        if (from.kind == LabRoomKind::Hall) {
            // Along the corridor's middle.
            const LabRect& r = from.local;
            now = r.Width() > r.Depth() ? at(now.x - u0, (r.z0 + r.z1) * 0.5F) : at((r.x0 + r.x1) * 0.5F, now.z - v0);
            stops.push_back(now);
        } else {
            stops.push_back(at(best->u - (best->du * kStep), best->v - (best->dv * kStep)));
        }
        now = at(best->u + (best->du * kStep), best->v + (best->dv * kStep));
        stops.push_back(now);
        room = best->to;
    }
    return stops;
}

}  // namespace mechapunk
