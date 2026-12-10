// The plan's stair points, lift doors and way out (task S6, step S6d).
// See PlanWays.hpp.

#include "PlanWays.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <queue>
#include <vector>

namespace mechapunk {
namespace {

// The core's own measures, as the cutaway draws them (LabInteriorWalls.cpp).
constexpr float kLanding = 1.2F;
constexpr float kShaft = 2.2F;
// A unit's door: its width as `LayOut` cuts it (LabInteriorWalls.cpp), and
// how far into the unit its point stands (FurnitureSpots.cpp's kDoorInside).
constexpr float kDoorWidth = 0.9F;
constexpr float kDoorInside = 0.6F;
// A step of a way: no leg is left this long or longer unsplit.
constexpr float kMaxStep = 2.0F;

// The lot's half-extents the plan's raw metres are shifted by, the way
// `GenerateBuilding` centres its interior (InteriorCut.cpp's LotShift,
// re-implemented here so the module stays self-contained).
glm::vec3 LotShift(const KitParams& params) {
    return {static_cast<float>(params.lotWidth) * 0.5F, 0.0F,
            static_cast<float>(params.lotDepth) * 0.5F};
}

// A unit's door point: the middle of its door, `kDoorInside` into the unit
// from the middle of its `doorOnPlusZ` wall (LabInteriorWalls.cpp cuts it at
// `doorX` ± half kDoorWidth there). A turned unit's x and z swap (LabUnit).
glm::vec3 DoorPointOf(const LabUnit& unit) {
    const float sv = unit.doorOnPlusZ ? -1.0F : 1.0F;
    if (unit.turned) {
        const float doorX = unit.doorOnPlusZ ? unit.rect.x1 : unit.rect.x0;
        return {doorX + (sv * kDoorInside), 0.0F, unit.doorX};
    }
    const float doorZ = unit.doorOnPlusZ ? unit.rect.z1 : unit.rect.z0;
    return {unit.doorX, 0.0F, doorZ + (sv * kDoorInside)};
}

// The x of the glass bay nearest `want` along the floor's bays: a ground
// shop's door at a bay's middle stands on the facade's pier (Openings cuts
// the glass from a bay's edge in by half a pier), so the way out steps into
// the glass beside it. `want` unchanged where there are no bays.
float SnapToGlass(const LabFloorPlan& plan, const KitParams& params, float want) {
    const float pier = params.pierWidth * 0.5F;
    float best = want;
    float bestDistance = -1.0F;
    for (std::size_t bay = 1; bay < plan.bayLines.size(); ++bay) {
        const float a = plan.bayLines[bay - 1];
        const float b = plan.bayLines[bay];
        if (b - a <= 2.0F * pier) {
            continue;
        }
        const float middle = (a + b) * 0.5F;
        const float distance = std::abs(want - middle);
        if (bestDistance < 0.0F || distance < bestDistance) {
            bestDistance = distance;
            best = std::clamp(want, a + pier, b - pier);
        }
    }
    return best;
}

}  // namespace

std::vector<NavPoint> StairPoints(const Stair& stair, std::uint32_t from, std::uint32_t to) {
    std::vector<NavPoint> way;
    if (stair.flight <= 0 || from == to) {
        return way;
    }
    const auto add = [&](float x, float z, std::uint32_t level) {
        way.push_back({.position = {x, 0.0F, z}, .floor = level, .outside = false});
    };
    // The stair's two ends: its foot at x0, where a flight starts and ends
    // on a floor, and its head at the run's east end, where the half landing
    // stands; each flight's middle across its band.
    const float foot = stair.x0;
    const float head = stair.x0 + stair.run;
    const float zBand1 = stair.z1 + stair.band * 0.5F;
    const float zBand2 = stair.z2 + stair.band * 0.5F;
    const std::uint32_t top = std::max(from, to);
    const std::uint32_t bottom = std::min(from, to);
    // Down: onto the stair at each floor, down its flights to the half
    // landing east and back to the floor below - the old `Flights` order
    // (Interior.cpp), its landing, each flight and the half landing in the
    // same sequence, the half landing's points kept at the bottom floor
    // because the way down crosses it. Up is the same points the other way.
    add(foot, zBand2, top);
    for (std::uint32_t level = top; level-- > bottom;) {
        add(head, zBand2, level);
        add(head, zBand1, level);
        add(foot, zBand1, level);
        if (level > bottom) {
            add(foot, zBand2, level);
        }
    }
    if (from < to) {
        std::ranges::reverse(way);
    }
    return way;
}

std::vector<NavPoint> LiftDoors(const KitParams& params, const LabInterior& interior,
                                std::uint32_t floor) {
    std::vector<NavPoint> doors;
    const auto found = std::ranges::find(interior.floors, floor, &LabFloorPlan::floor);
    if (found == interior.floors.end() || found->core.Width() < 1.0F) {
        return doors;
    }
    const LabRect& core = found->core;
    const Stair stair = StairOf(params, interior);
    // The shafts stand at the core's east end, from its east wall in, and a
    // stair's landing and run keep the first shaft's west wall off them
    // (LabInteriorWalls.cpp `Core`).
    const float xs = core.x0 + 0.2F;
    const float run = stair.x0 + stair.run - xs;
    for (std::uint32_t lift = 0; lift < interior.lifts; ++lift) {
        const float x1 = core.x1 - 0.2F - static_cast<float>(lift) * (kShaft + 0.2F);
        const float x0 = x1 - kShaft;
        if (x0 < xs + run + kLanding + 0.2F) {
            break;
        }
        const float z0 = core.z0 + 0.1F;
        const float z1 = std::min(core.z1 - 0.6F, z0 + kShaft);
        // The door's gap stands in the shaft's wall toward the hall, and the
        // point before it 0.7 m out, as `ElevatorDoor` gave it
        // (Interior.cpp). A core in front of its corridor turns its stair
        // and lifts round (CoreAdd in LabInteriorWalls.cpp), door and all.
        const float middle = (x0 + x1) * 0.5F;
        float zDoor = z1 + 0.7F;
        if (stair.flipped) {
            zDoor = core.z0 + core.z1 - z1 - 0.7F;
        }
        doors.push_back({.position = {middle, 0.0F, zDoor}, .floor = floor, .outside = false});
    }
    return doors;
}

// The middle point where two touching walkable spaces meet, or nothing where
// they do not touch: one's edge against the other's, overlapping along it.
std::optional<glm::vec3> MeetPoint(const LabRect& a, const LabRect& b) {
    constexpr float kTouch = 0.05F;
    const float xa = std::max(a.x0, b.x0);
    const float xb = std::min(a.x1, b.x1);
    const float za = std::max(a.z0, b.z0);
    const float zb = std::min(a.z1, b.z1);
    if ((std::abs(a.z1 - b.z0) < kTouch || std::abs(a.z0 - b.z1) < kTouch) && xb - xa > 0.1F) {
        const float z = std::abs(a.z1 - b.z0) < kTouch ? (a.z1 + b.z0) * 0.5F : (a.z0 + b.z1) * 0.5F;
        return glm::vec3{(xa + xb) * 0.5F, 0.0F, z};
    }
    if ((std::abs(a.x1 - b.x0) < kTouch || std::abs(a.x0 - b.x1) < kTouch) && zb - za > 0.1F) {
        const float x = std::abs(a.x1 - b.x0) < kTouch ? (a.x1 + b.x0) * 0.5F : (a.x0 + b.x1) * 0.5F;
        return glm::vec3{x, 0.0F, (za + zb) * 0.5F};
    }
    return std::nullopt;
}

// The walkable spaces from the one nearest `start` to one touching `target` -
// a tower's corridor and its halls, where the core stands behind a link - as
// the spaces of a breadth-first path; empty where the target is not reachable.
std::vector<LabRect> PathBetween(const std::vector<LabRect>& spaces, glm::vec3 start, const LabRect& target) {
    std::vector<LabRect> path;
    if (spaces.empty()) {
        return path;
    }
    const auto distanceTo = [&](const LabRect& r) {
        const float x = std::clamp(start.x, r.x0, r.x1) - start.x;
        const float z = std::clamp(start.z, r.z0, r.z1) - start.z;
        return (x * x) + (z * z);
    };
    std::size_t first = 0;
    for (std::size_t i = 1; i < spaces.size(); ++i) {
        if (distanceTo(spaces[i]) < distanceTo(spaces[first])) {
            first = i;
        }
    }
    std::vector<int> cameFrom(spaces.size(), -1);
    std::vector<char> seen(spaces.size(), 0);
    std::queue<std::size_t> queue;
    seen[first] = 1;
    queue.push(first);
    int reachedIndex = -1;
    while (!queue.empty() && reachedIndex < 0) {
        const std::size_t now = queue.front();
        queue.pop();
        if (MeetPoint(spaces[now], target).has_value()) {
            reachedIndex = static_cast<int>(now);
            break;
        }
        for (std::size_t next = 0; next < spaces.size(); ++next) {
            if (seen[next] || next == now) {
                continue;
            }
            if (MeetPoint(spaces[now], spaces[next]).has_value()) {
                seen[next] = 1;
                cameFrom[next] = static_cast<int>(now);
                queue.push(next);
            }
        }
    }
    if (reachedIndex < 0) {
        return path;
    }
    // Walk back from the space that reached the target to the first one.
    for (int at = reachedIndex; at >= 0;) {
        path.push_back(spaces[at]);
        const int parent = cameFrom[at];
        at = parent;
    }
    std::ranges::reverse(path);
    return path;
}

// A point of `rect` nearest `want`, clamped into it: where a walk steps from a
// door into the space beyond.
glm::vec3 ClampInto(const LabRect& rect, glm::vec3 want) {
    return {std::clamp(want.x, rect.x0, rect.x1), want.y, std::clamp(want.z, rect.z0, rect.z1)};
}

namespace {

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

// The stops a way from `spot` to `door` takes through its unit's own walls:
// the unit's chest-height walls (LabInteriorWalls.cpp emits them from the
// floor up - a home's lintels stand over their door gaps from the door's
// head up, a wall below the chest a leg may step over), routed round their
// ends and through the gaps they leave. The nodes are the two ends, a
// corner stood clear of every wall, the middle of every gap two walls in
// line leave and of every lintel; the chain is the fewest legs they allow,
// the shorter winning ties, each leg clear of every wall. Nothing where the
// direct line is clear already or no chain of legs clears them - the way
// then walks the direct line, as it always did.
std::vector<glm::vec3> StopsInsideUnit(glm::vec3 spot, glm::vec3 door, const LabUnit& unit) {
    constexpr float kOff = 0.15F;   // How far a node stands clear of a wall.
    constexpr float kEdge = 0.15F;  // How far a node stays off the unit's edges.
    constexpr float kChest = 1.2F;  // The tests' chest height.
    const LabFrame frame = FrameOf(unit);
    const bool home = unit.enclosure == LabEnclosure::Home;
    std::vector<LabRect> walls;
    for (const LabWall& wall : unit.walls) {
        if (wall.height > 0.0F && wall.height < kChest) {
            continue;
        }
        if (home && wall.lintel) {
            continue;
        }
        walls.push_back(frame.World(wall.local));
    }
    const auto clear = [&](glm::vec3 a, glm::vec3 b) {
        return std::ranges::none_of(walls, [&](const LabRect& wall) {
            return CrossesBox(a, b, wall.x0, wall.x1, wall.z0, wall.z1);
        });
    };
    if (clear(spot, door)) {
        return {};
    }
    const LabRect& r = unit.rect;
    std::vector<glm::vec3> nodes;
    const auto add = [&](float x, float z) {
        nodes.push_back({std::clamp(x, r.x0 + kEdge, r.x1 - kEdge), 0.0F,
                         std::clamp(z, r.z0 + kEdge, r.z1 - kEdge)});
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
    if (home) {
        for (const LabWall& wall : unit.walls) {
            if (wall.lintel) {
                const LabRect box = frame.World(wall.local);
                add((box.x0 + box.x1) * 0.5F, (box.z0 + box.z1) * 0.5F);
            }
        }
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

}  // namespace

// The way's points from the stops: each leg split so no step is kMaxStep or
// longer, every point shifted from the plan's raw metres to lot-centred ones.
// A leg's floor and its `outside` land on the leg's last point; a leg that
// changes floor (a stair) keeps its start's floor until it arrives.
std::vector<NavPoint> SubdivideWay(const std::vector<NavPoint>& stops, const glm::vec3& shift) {
    std::vector<NavPoint> way;
    for (std::size_t index = 0; index < stops.size(); ++index) {
        if (index == 0) {
            way.push_back({.position = stops[0].position - shift, .floor = stops[0].floor, .outside = stops[0].outside});
            continue;
        }
        const NavPoint& from = stops[index - 1];
        const NavPoint& to = stops[index];
        const glm::vec3 delta = to.position - from.position;
        const float length = std::sqrt((delta.x * delta.x) + (delta.z * delta.z));
        const int pieces = length >= kMaxStep ? static_cast<int>(std::floor(length / (kMaxStep * 0.5F))) + 1 : 1;
        for (int piece = 1; piece <= pieces; ++piece) {
            const float t = static_cast<float>(piece) / static_cast<float>(pieces);
            way.push_back({.position = (from.position + (delta * t)) - shift,
                           .floor = piece == pieces ? to.floor : from.floor,
                           .outside = to.outside && piece == pieces});
        }
    }
    return way;
}

std::vector<NavPoint> WayOut(const KitParams& params, const LabInterior& interior, std::uint32_t floor,
                             const LabUnit& unit, std::optional<glm::vec3> from) {
    const auto found = std::ranges::find(interior.floors, floor, &LabFloorPlan::floor);
    if (found == interior.floors.end()) {
        return {};  // No plan for this floor: nowhere to walk.
    }
    const LabFloorPlan& plan = *found;
    const LabRect& inside = plan.inside;
    const LabRect& core = plan.core;
    const bool hasCore = core.Width() >= 1.0F;
    const float wall = params.wallThickness;
    const float coreMiddle = (core.x0 + core.x1) * 0.5F;
    const glm::vec3 shift = LotShift(params);
    // The way is built in the plan's raw metres and shifted to lot-centred metres
    // at the end (the spots and the output space; InteriorCut.cpp's LotShift).
    std::vector<NavPoint> stops;
    const auto add = [&](glm::vec3 position, std::uint32_t level, bool outside = false) {
        stops.push_back({.position = position, .floor = level, .outside = outside});
    };

    // The start: the spot (lot-centred, brought into raw metres) when given, else
    // the unit's door. An open zone has no door to walk to.
    const bool open = unit.enclosure == LabEnclosure::Open;
    if (from.has_value()) {
        add(from.value() + shift, floor);
    }
    if (!open) {
        const glm::vec3 door = DoorPointOf(unit);
        if (from.has_value()) {
            // The spot's way through the unit's own walls: round their ends
            // and through the gaps they leave, where the direct line runs
            // through one (the unit's partitions stand between its rooms).
            for (const glm::vec3& point : StopsInsideUnit(from.value() + shift, door, unit)) {
                add(point, floor);
            }
        }
        add(door, floor);
    } else if (stops.empty()) {
        add({(unit.rect.x0 + unit.rect.x1) * 0.5F, 0.0F, (unit.rect.z0 + unit.rect.z1) * 0.5F}, floor);
    }

    // A ground shop of a home-style floor leaves through its own street frontage:
    // no corridor, no core, straight to the pavement at its door.
    const bool streetShop = IsShop(unit.kind) && floor == 0 && plan.corridor;
    if (streetShop) {
        const float x = SnapToGlass(plan, params, unit.doorX);
        add({x, 0.0F, inside.z1 + wall + 0.8F}, 0, true);
        return SubdivideWay(stops, shift);
    }

    // The pavement: just outside the plan's `inside` at +z, the street face. A
    // ground shop's or a home's door snaps to the nearest glass bay; a gallery's
    // deck door and an open floor's core stand where the plan put them.
    const auto pavement = [&](float want, bool snap) {
        add({snap ? SnapToGlass(plan, params, want) : want, 0.0F, inside.z1 + wall + 0.8F}, 0, true);
    };
    // Down the stair to the ground floor, where there is one to take.
    const Stair stair = StairOf(params, interior);
    const auto descend = [&]() {
        if (floor > 0 && hasCore && stair.flight > 0) {
            for (const NavPoint& point : StairPoints(stair, floor, 0)) {
                stops.push_back(point);
            }
        }
    };

    if (!plan.corridor) {
        if (unit.enclosure == LabEnclosure::Home) {
            // A gallery on deck access: the unit opens on the deck outside its +z
            // face, and the deck is the way to the core's door.
            const float deckZ = inside.z1 + wall + 0.8F;
            if (floor == 0) {
                pavement(unit.doorX, false);
            } else {
                add({unit.doorX, 0.0F, deckZ}, floor);
                add({coreMiddle, 0.0F, deckZ}, floor);
                add({coreMiddle, 0.0F, inside.z1 + wall}, floor);
                add({coreMiddle, 0.0F, core.z1 - 0.6F}, floor);
                descend();
                add({coreMiddle, 0.0F, inside.z1 + wall}, 0);
                add({unit.doorX, 0.0F, deckZ}, 0);
                pavement(unit.doorX, false);
            }
        } else if (open) {
            // An open zone of a workplace: no door, across the open floor to the
            // core's open +z side.
            const float north = core.z1 + 0.8F;
            add({stops.back().position.x, 0.0F, north}, floor);
            add({coreMiddle, 0.0F, north}, floor);
            add({coreMiddle, 0.0F, core.z1 - 0.6F}, floor);
            descend();
            add({coreMiddle, 0.0F, north}, 0);
            pavement(coreMiddle, true);
        } else {
            // A closed venue of a workplace's bar: its door onto the open floor,
            // then the same walk to the core.
            const float north = core.z1 + 0.8F;
            add({unit.doorX, 0.0F, north}, floor);
            add({coreMiddle, 0.0F, north}, floor);
            add({coreMiddle, 0.0F, core.z1 - 0.6F}, floor);
            descend();
            add({coreMiddle, 0.0F, north}, 0);
            pavement(coreMiddle, true);
        }
        return SubdivideWay(stops, shift);
    }

    // A corridor floor: the unit's door onto the corridor, the corridor (and a
    // tower's halls, by the chain of spaces that reaches the core) to the core's
    // hall, the stair down, and out on the ground floor.
    const float corrX0 = plan.corridorX1 > plan.corridorX0 ? plan.corridorX0 : inside.x0;
    const float corrX1 = plan.corridorX1 > plan.corridorX0 ? plan.corridorX1 : inside.x1;
    const float corrZ = (plan.corridorZ0 + plan.corridorZ1) * 0.5F;
    const LabRect corridor{corrX0, corrX1, plan.corridorZ0, plan.corridorZ1};
    // The core stands on whichever side of the corridor its wall meets, and the
    // corridor opens to its hall there at coreMiddle (LayOut's back/front gap).
    const bool coreBehind = std::abs(core.z1 - plan.corridorZ0) < 0.01F;
    const bool coreFront = std::abs(core.z0 - plan.corridorZ1) < 0.01F;
    const float gapZ = coreBehind ? plan.corridorZ0 : plan.corridorZ1;
    const float hallZ = coreBehind ? core.z1 - 0.6F : core.z0 + 0.6F;
    std::vector<LabRect> spaces;
    spaces.push_back(corridor);
    for (const LabRect& hall : plan.halls) {
        spaces.push_back(hall);
    }
    const glm::vec3 door = stops.back().position;
    const auto chain = PathBetween(spaces, door, core);
    // A link standing between the core and the corridor: a hall touching both
    // (Width <= Depth, the way LabInteriorWalls.cpp's Links reads them). The
    // corridor opens to it over the link's own x-range, not at the core's
    // middle gap, which stands where no link opens.
    const LabRect* link = nullptr;
    for (const LabRect& hall : plan.halls) {
        if (hall.Width() <= hall.Depth() && MeetPoint(hall, core).has_value() &&
            MeetPoint(hall, corridor).has_value()) {
            link = &hall;
            break;
        }
    }
    if (!coreBehind && !coreFront && link != nullptr) {
        // The core stands clear of the corridor with a link between: the way
        // steps from the door into the space's middle (a point clamped onto an
        // edge line would walk the wall's own line to the link's gap), across
        // to the link's gap in the corridor wall over the link's x-range, and
        // through the link into the core's hall on the side the link touches -
        // never back along the corridor's wall line to the core's middle gap.
        const LabRect& space = chain.empty() ? corridor : chain.front();
        add({std::clamp(door.x, space.x0, space.x1), 0.0F, (space.z0 + space.z1) * 0.5F}, floor);
        const bool linkBelow = std::abs(link->z1 - plan.corridorZ0) < 0.01F;
        const float linkMiddle = (link->x0 + link->x1) * 0.5F;
        add({linkMiddle, 0.0F, linkBelow ? plan.corridorZ0 : plan.corridorZ1}, floor);
        add({linkMiddle, 0.0F, linkBelow ? core.z1 - 0.6F : core.z0 + 0.6F}, floor);
    } else {
        if (chain.size() <= 1) {
            // No chain of spaces to follow, or the door opens straight onto the
            // one space: the way steps into the space's middle - a point clamped
            // onto its edge line would walk the wall's own line to the core's gap.
            const LabRect& space = chain.empty() ? spaces.front() : chain.front();
            add({std::clamp(door.x, space.x0, space.x1), 0.0F, (space.z0 + space.z1) * 0.5F},
                floor);
        } else {
            add(ClampInto(chain[0], door), floor);
            for (std::size_t index = 0; index + 1 < chain.size(); ++index) {
                const auto meet = MeetPoint(chain[index], chain[index + 1]);
                add(meet.has_value() ? meet.value()
                                     : glm::vec3{(chain[index].x0 + chain[index].x1) * 0.5F, 0.0F,
                                                 (chain[index].z0 + chain[index].z1) * 0.5F},
                    floor);
            }
        }
        if (link == nullptr) {
            add({coreMiddle, 0.0F, gapZ}, floor);
            add({coreMiddle, 0.0F, hallZ}, floor);
        }
    }
    descend();
    // Out on the ground floor: through the corridor to the lobby where the floor
    // has one (a home-style shop floor), else straight to the pavement past the
    // core.
    const auto ground = std::ranges::find(interior.floors, 0U, &LabFloorPlan::floor);
    const LabUnit* lobby = nullptr;
    if (ground != interior.floors.end()) {
        const auto found = std::ranges::find_if(ground->units,
                                                [](const LabUnit& other) { return other.kind == LabSpace::Lobby; });
        if (found != ground->units.end()) {
            lobby = &*found;
        }
    }
    add({coreMiddle, 0.0F, gapZ}, 0);
    if (lobby != nullptr) {
        add({std::clamp(lobby->doorX, corrX0, corrX1), 0.0F, corrZ}, 0);
        add({lobby->doorX, 0.0F, (lobby->rect.z0 + lobby->rect.z1) * 0.5F}, 0);
        pavement(lobby->doorX, true);
    } else {
        add({coreMiddle, 0.0F, corrZ}, 0);
        pavement(coreMiddle, true);
    }
    return SubdivideWay(stops, shift);
}

}  // namespace mechapunk