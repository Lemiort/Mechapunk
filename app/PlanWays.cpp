// The plan's stair points, lift doors and way out (task S6, step S6d).
// See PlanWays.hpp.

#include "PlanWays.hpp"
#include "StreetFront.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>
#include <queue>
#include <span>
#include <vector>

#include "PlanDetours.hpp"
#include "mechapunk/sim/architect/CityHallPlan.hpp"

namespace mechapunk {
namespace {

// The core's own measures, as the cutaway draws them (LabInteriorWalls.cpp).
constexpr float kLanding = 1.2F;
constexpr float kShaft = 2.2F;
// A unit's door: its width as `LayOut` cuts it (LabInteriorWalls.cpp), and
// how far into the unit its point stands (FloorRooms.cpp's kDoorInside).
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

// Straight out through the door at `spot`: from just inside its wall to the
// pavement before the plan's street face.
void StepOut(std::vector<NavPoint>& stops, const KitParams& params, const LabFloorPlan& plan, const StreetSpot& spot) {
    stops.push_back({.position = {spot.x, 0.0F, spot.line - params.wallThickness - kDoorInside}, .floor = 0});
    stops.push_back({.position = {spot.x, 0.0F, plan.inside.z1 + params.wallThickness + 0.8F}, .floor = 0, .outside = true});
}

// The hall point of a floor's core, in the plan's raw metres: just inside
// the core on its corridor's side (a corridor floor), or by its open +z side
// (an open floor) - where a way reaches the core before the stair.
glm::vec3 CoreHallOf(const LabFloorPlan& plan) {
    const LabRect& core = plan.core;
    const float coreMiddle = (core.x0 + core.x1) * 0.5F;
    if (!plan.corridor) {
        return {coreMiddle, 0.0F, core.z1 - 0.6F};
    }
    const bool corridorFront = core.z1 <= plan.corridorZ0 + 0.01F;
    return {coreMiddle, 0.0F, corridorFront ? core.z1 - 0.6F : core.z0 + 0.6F};
}

// Each lift shaft of a floor and the point before its door, in the plan's
// raw metres: the shafts at the core's east end, from its east wall in, a
// stair's landing and run keeping the first shaft's west wall off them
// (LabInteriorWalls.cpp `Core`).
struct Shaft {
    LabRect rect;
    glm::vec3 door{0.0F};
};

std::vector<Shaft> ShaftsOf(const KitParams& params, const LabInterior& interior, std::uint32_t floor) {
    std::vector<Shaft> shafts;
    const auto found = std::ranges::find(interior.floors, floor, &LabFloorPlan::floor);
    if (found == interior.floors.end() || found->core.Width() < 1.0F) {
        return shafts;
    }
    const LabRect& core = found->core;
    const Stair stair = StairOf(params, interior);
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
        // point before it 0.7 m out. A core in front of its corridor turns
        // its stair and lifts round (CoreAdd in LabInteriorWalls.cpp), door
        // and all.
        const float middle = (x0 + x1) * 0.5F;
        Shaft shaft{.rect = {x0, x1, z0, z1}, .door = {middle, 0.0F, z1 + 0.7F}};
        if (stair.flipped) {
            const float sum = core.z0 + core.z1;
            shaft.rect = {x0, x1, sum - z1, sum - z0};
            shaft.door.z = sum - z1 - 0.7F;
        }
        shafts.push_back(shaft);
    }
    return shafts;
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
    // landing east and back to the floor below: its landing, each flight
    // and the half landing in sequence, the half landing's points kept at the bottom floor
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
    for (const Shaft& shaft : ShaftsOf(params, interior, floor)) {
        doors.push_back({.position = shaft.door, .floor = floor, .outside = false});
    }
    return doors;
}

std::vector<NavPoint> LiftCars(const KitParams& params, const LabInterior& interior,
                               std::uint32_t floor) {
    std::vector<NavPoint> cars;
    for (const Shaft& shaft : ShaftsOf(params, interior, floor)) {
        cars.push_back({.position = {(shaft.rect.x0 + shaft.rect.x1) * 0.5F, 0.0F,
                                     (shaft.rect.z0 + shaft.rect.z1) * 0.5F},
                        .floor = floor,
                        .outside = false});
    }
    return cars;
}

std::vector<NavPoint> PastTheStair(const KitParams& params) {
    if (params.style != LabStyle::CityHall) {
        return {};
    }
    return {{.position = {kGrandStair.pastX, 0.0F, kGrandStair.landing.z0 - 0.5F}, .floor = 0},
            {.position = {kGrandStair.pastX, 0.0F, kGrandStair.flight.z1 + 1.5F}, .floor = 0}};
}

std::optional<NavPoint> CorePoint(const KitParams& /*params*/, const LabInterior& interior,
                                  std::uint32_t floor) {
    const auto found = std::ranges::find(interior.floors, floor, &LabFloorPlan::floor);
    if (found == interior.floors.end() || found->core.Width() < 1.0F) {
        return std::nullopt;
    }
    return NavPoint{.position = CoreHallOf(*found), .floor = floor, .outside = false};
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

// The point a walk steps to from a unit's door into the space beyond: the
// space's middle across the door's wall, the door's own place along it - a
// point clamped onto the space's edge line would walk the wall's own line.
// A turned unit's door stands in an x wall (LabUnit), so its step runs along
// x into a spine hall that runs along z.
glm::vec3 StepInto(const LabRect& space, glm::vec3 door, const LabUnit& unit) {
    if (unit.turned) {
        return {(space.x0 + space.x1) * 0.5F, 0.0F, std::clamp(door.z, space.z0, space.z1)};
    }
    return {std::clamp(door.x, space.x0, space.x1), 0.0F, (space.z0 + space.z1) * 0.5F};
}

// A point of `rect` nearest `want`, clamped into it: where a walk steps from a
// door into the space beyond.
glm::vec3 ClampInto(const LabRect& rect, glm::vec3 want) {
    return {std::clamp(want.x, rect.x0, rect.x1), want.y, std::clamp(want.z, rect.z0, rect.z1)};
}


// The ground floor's lobby, or null.
const LabUnit* LobbyOf(const LabFloorPlan& ground) {
    const auto found = std::ranges::find(ground.units, LabSpace::Lobby, &LabUnit::kind);
    return found != ground.units.end() ? &*found : nullptr;
}

// Down City Hall's grand stair from the first floor's gallery to the entrance hall:
// the points of the flight belong to the ground floor and stand as high over it.
void GrandStairDown(std::vector<NavPoint>& stops, const KitParams& params) {
    const LabRect& flight = kGrandStair.flight;
    const float x = (flight.x0 + flight.x1) * 0.5F;
    stops.push_back({.position = {x, 0.0F, kGrandStair.landing.z0}, .floor = 1});
    stops.push_back({.position = {x, 0.0F, flight.z0}, .floor = 1});
    stops.push_back({.position = {x, params.floorHeight, flight.z0}, .floor = 0});
    stops.push_back({.position = {x, 0.0F, flight.z1}, .floor = 0});
}

// The rest of a way from the core's hall of `floor`: down the stair to the
// ground floor, then out - on an open floor past the core's open +z side to
// the pavement, on a corridor floor through the corridor to the lobby where
// the ground floor has one, else straight past the core. The ground floor's
// points use `plan`'s corridor and core, the floor the way set off from,
// as `WayOut` always did.
void LeaveCore(std::vector<NavPoint>& stops, const KitParams& params, const LabInterior& interior,
               const LabFloorPlan& plan, std::uint32_t floor) {
    const LabRect& inside = plan.inside;
    const LabRect& core = plan.core;
    const bool hasCore = core.Width() >= 1.0F;
    const float wall = params.wallThickness;
    const float coreMiddle = (core.x0 + core.x1) * 0.5F;
    const auto add = [&](glm::vec3 position, std::uint32_t level, bool outside = false) {
        stops.push_back({.position = position, .floor = level, .outside = outside});
    };
    const float door = StreetDoorOf(params, interior).value_or(coreMiddle);
    const auto pavement = [&] { StepOut(stops, params, plan, StreetSpotFor(params, door, kFrontDoorHalf)); };
    const Stair stair = StairOf(params, interior);
    const bool grand = params.style == LabStyle::CityHall && floor > 0;
    if (floor > 0 && hasCore && stair.flight > 0) {
        for (const NavPoint& point : StairPoints(stair, floor, grand ? 1 : 0)) {
            stops.push_back(point);
        }
    }
    const auto ground = std::ranges::find(interior.floors, 0U, &LabFloorPlan::floor);
    // Through an open ground floor: round the core, whose stairs and lifts may
    // stand between the way and the street.
    // REQ-113
    const auto roundCore = [&] {
        const LabRect& stairs = ground->core;
        const StreetSpot spot = StreetSpotFor(params, door, kFrontDoorHalf);
        const glm::vec3 from = stops.back().position;
        const glm::vec3 front{spot.x, 0.0F, spot.line - wall - kDoorInside};
        constexpr float kPartition = 0.1F;
        std::vector<LabRect> walls = WallsIn(*ground, ground->inside, nullptr);
        walls.push_back({stairs.x0 - kPartition, stairs.x1 + kPartition, stairs.z0 - kPartition, stairs.z1 + kPartition});
        for (const glm::vec3& point : StopsRound(from, front, ground->inside, walls, {})) {
            add(point, 0);
        }
    };
    if (!plan.corridor && stair.flipped && ground != interior.floors.end()) {
        // The stairs and lifts are turned round: the core opens at the back.
        add({coreMiddle, 0.0F, core.z0 - 0.8F}, 0);
        roundCore();
        pavement();
        return;
    }
    if (!plan.corridor) {
        add({coreMiddle, 0.0F, core.z1 + 0.8F}, grand ? 1 : 0);
        if (grand) {
            GrandStairDown(stops, params);
        } else {
            const std::vector<NavPoint> past = PastTheStair(params);
            stops.insert(stops.end(), past.begin(), past.end());
        }
        pavement();
        return;
    }
    const float corrX0 = plan.corridorX1 > plan.corridorX0 ? plan.corridorX0 : inside.x0;
    const float corrX1 = plan.corridorX1 > plan.corridorX0 ? plan.corridorX1 : inside.x1;
    const float corrZ = (plan.corridorZ0 + plan.corridorZ1) * 0.5F;
    const bool coreBehind = std::abs(core.z1 - plan.corridorZ0) < 0.01F;
    const float gapZ = coreBehind ? plan.corridorZ0 : plan.corridorZ1;
    const LabUnit* lobby = ground != interior.floors.end() ? LobbyOf(*ground) : nullptr;
    add({coreMiddle, 0.0F, gapZ}, 0);
    if (lobby != nullptr) {
        add({std::clamp(lobby->doorX, corrX0, corrX1), 0.0F, corrZ}, 0);
        add({lobby->doorX, 0.0F, (lobby->rect.z0 + lobby->rect.z1) * 0.5F}, 0);
        pavement();
    } else {
        add({coreMiddle, 0.0F, corrZ}, 0);
        if (ground != interior.floors.end() && !ground->corridor && ground->core.Width() >= 1.0F) {
            roundCore();
        }
        pavement();
    }
}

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
    } else if (unit.block.Width() > 0.0F) {
        // An office zone cut into rooms. REQ-317
        const std::optional<glm::vec3> spot = from.has_value() ? std::optional(from.value() + shift) : std::nullopt;
        for (const glm::vec3& point : StopsThroughOffices(spot, unit, {coreMiddle, 0.0F, core.z1})) {
            add(point, floor);
        }
    } else {
        // An open zone: from the spot round the rooms cut out of the zone to
        // its middle, where the zone's own way starts.
        const glm::vec3 middle{(unit.rect.x0 + unit.rect.x1) * 0.5F, 0.0F,
                               (unit.rect.z0 + unit.rect.z1) * 0.5F};
        if (from.has_value()) {
            const std::vector<LabRect> others = WallsIn(plan, unit.rect, &unit);
            for (const glm::vec3& point : StopsInsideUnit(from.value() + shift, middle, unit, others)) {
                add(point, floor);
            }
        }
        add(middle, floor);
    }

    // A ground shop of a home-style floor leaves through its own street frontage:
    // no corridor, no core, straight to the pavement at its door.
    const bool streetShop = IsShop(unit.kind) && floor == 0 && plan.corridor;
    if (streetShop) {
        StepOut(stops, params, plan, StreetSpotFor(params, unit.doorX, kDoorHalf));
        return SubdivideWay(stops, shift);
    }

    // The pavement, out of a door of the unit's own.
    const auto pavement = [&](float want) { StepOut(stops, params, plan, StreetSpotFor(params, want, kDoorHalf)); };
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
                pavement(unit.doorX);
            } else {
                add({unit.doorX, 0.0F, deckZ}, floor);
                add({coreMiddle, 0.0F, deckZ}, floor);
                add({coreMiddle, 0.0F, inside.z1 + wall}, floor);
                add({coreMiddle, 0.0F, core.z1 - 0.6F}, floor);
                descend();
                StepOut(stops, params, plan,
                        StreetSpotFor(params, StreetDoorOf(params, interior).value_or(coreMiddle), kFrontDoorHalf));
            }
        } else {
            // An open zone of a workplace: no door, across the open floor to
            // the core's open +z side; a closed venue of a workplace's bar:
            // its door onto the open floor, then the same walk to the core.
            // Across the open floor to before the core's open +z side: north,
            // then along the core's front - or, where that runs through a room
            // cut out of the floor, round the rooms' walls (and the core).
            const glm::vec3 start = stops.back().position;
            if (open && !hasCore && floor == 0) {
                // An open hall of a venue on a ground floor with no core (a
                // cinema's screens, task S8d): across the open floor to the
                // street, round the walls between the halls where they stand in
                // the way. A closed unit there keeps the walk below, through
                // its door. A coreless floor above the ground has no way down
                // at all; venue rooms stand only on the ground floor.
                // REQ-154
                const StreetSpot spot = StreetSpotFor(params, start.x, kDoorHalf);
                const glm::vec3 front{spot.x, 0.0F, spot.line - wall - kDoorInside};
                const std::vector<LabRect> halls = WallsIn(plan, inside, &unit);
                const bool crossed = std::ranges::any_of(halls, [&](const LabRect& box) {
                    return CrossesBox(start, front, box.x0, box.x1, box.z0, box.z1);
                });
                if (crossed) {
                    for (const glm::vec3& point : StopsRound(start, front, inside, halls, {})) {
                        add(point, floor);
                    }
                }
                pavement(start.x);
                return SubdivideWay(stops, shift);
            }
            const glm::vec3 before{coreMiddle, 0.0F, core.z1 + 0.8F};
            const glm::vec3 turn{open ? start.x : unit.doorX, 0.0F, before.z};
            std::vector<LabRect> walls = WallsIn(plan, inside, &unit);
            if (hasCore) {
                // The core's own walls stand on its edges, half a partition out.
                constexpr float kPartition = 0.1F;
                walls.push_back({core.x0 - kPartition, core.x1 + kPartition, core.z0 - kPartition,
                                 core.z1 + kPartition});
            }
            const std::vector<LabRect> voids = VoidsIn(plan);
            walls.insert(walls.end(), voids.begin(), voids.end());
            const auto blocked = [&](glm::vec3 a, glm::vec3 b) {
                return std::ranges::any_of(walls, [&](const LabRect& box) {
                    return CrossesBox(a, b, box.x0, box.x1, box.z0, box.z1);
                });
            };
            if (blocked(start, turn) || blocked(turn, before)) {
                for (const glm::vec3& point : StopsRound(start, before, inside, walls, {})) {
                    add(point, floor);
                }
            } else {
                add(turn, floor);
            }
            add(before, floor);
            add(CoreHallOf(plan), floor);
            LeaveCore(stops, params, interior, plan, floor);
        }
        return SubdivideWay(stops, shift);
    }

    // A corridor floor: the unit's door onto the corridor, the corridor (and a
    // tower's halls, by the chain of spaces that reaches the core) to the core's
    // hall, the stair down, and out on the ground floor.
    const float corrX0 = plan.corridorX1 > plan.corridorX0 ? plan.corridorX0 : inside.x0;
    const float corrX1 = plan.corridorX1 > plan.corridorX0 ? plan.corridorX1 : inside.x1;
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
        // The chain is walked first: a door may open on a tower's spine
        // hall rather than the corridor the link stands on.
        const LabRect& space = chain.empty() ? corridor : chain.front();
        add(StepInto(space, door, unit), floor);
        for (std::size_t index = 0; index + 1 < chain.size(); ++index) {
            const auto meet = MeetPoint(chain[index], chain[index + 1]);
            if (meet.has_value()) {
                add(meet.value(), floor);
            }
        }
        const bool linkBelow = std::abs(link->z1 - plan.corridorZ0) < 0.01F;
        const float linkMiddle = (link->x0 + link->x1) * 0.5F;
        add({linkMiddle, 0.0F, linkBelow ? plan.corridorZ0 : plan.corridorZ1}, floor);
        add({linkMiddle, 0.0F, linkBelow ? core.z1 - 0.6F : core.z0 + 0.6F}, floor);
    } else if (link != nullptr && (coreBehind || coreFront)) {
        // The core stands at the corridor and a link runs past its end: the core
        // opens to the corridor alone, so a home on the hall behind it goes by
        // the link to the corridor first.
        const float corrZ = (plan.corridorZ0 + plan.corridorZ1) * 0.5F;
        const auto same = [&](const LabRect& space) { return space.x0 == corridor.x0 && space.z0 == corridor.z0; };
        std::vector<LabRect> toCorridor = PathBetween(spaces, door, corridor);
        if (toCorridor.empty() || same(toCorridor.front())) {
            toCorridor = {corridor};
        } else if (!same(toCorridor.back())) {
            toCorridor.push_back(corridor);
        }
        add(StepInto(toCorridor.front(), door, unit), floor);
        for (std::size_t index = 0; index + 1 < toCorridor.size(); ++index) {
            const auto meet = MeetPoint(toCorridor[index], toCorridor[index + 1]);
            if (meet.has_value()) {
                // Along a hall's middle, not aslant into the wall by its gap.
                if (toCorridor[index].Width() > toCorridor[index].Depth()) {
                    add({meet->x, 0.0F, stops.back().position.z}, floor);
                }
                add(meet.value(), floor);
            }
        }
        if (toCorridor.size() > 1) {
            add({stops.back().position.x, 0.0F, corrZ}, floor);
        }
        add({coreMiddle, 0.0F, corrZ}, floor);
        add({coreMiddle, 0.0F, gapZ}, floor);
        add({coreMiddle, 0.0F, hallZ}, floor);
    } else {
        if (chain.size() <= 1) {
            // No chain of spaces to follow, or the door opens straight onto the
            // one space: the way steps into the space's middle - a point clamped
            // onto its edge line would walk the wall's own line to the core's gap.
            const LabRect& space = chain.empty() ? spaces.front() : chain.front();
            add(StepInto(space, door, unit), floor);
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
            // Along the corridor's middle to the core's gap, then through it:
            // a long corridor's shallow diagonal to the gap would graze the
            // core's wall on the way.
            if (coreBehind || coreFront) {
                add({coreMiddle, 0.0F, (plan.corridorZ0 + plan.corridorZ1) * 0.5F}, floor);
            }
            add({coreMiddle, 0.0F, gapZ}, floor);
            add({coreMiddle, 0.0F, hallZ}, floor);
        }
    }
    LeaveCore(stops, params, interior, plan, floor);
    return SubdivideWay(stops, shift);
}

std::optional<float> StreetDoorOf(const KitParams& params, const LabInterior& interior) {
    const auto ground = std::ranges::find(interior.floors, 0U, &LabFloorPlan::floor);
    if (ground == interior.floors.end() || ground->core.Width() < 1.0F) {
        return std::nullopt;
    }
    // An open floor's lobby is a zone with no door of its own.
    const LabUnit* lobby = ground->corridor ? LobbyOf(*ground) : nullptr;
    return StreetSpotFor(params, lobby != nullptr ? lobby->doorX : (ground->core.x0 + ground->core.x1) * 0.5F,
                         kFrontDoorHalf).x;
}

std::vector<NavPoint> LiftWayOut(const KitParams& params, const LabInterior& interior, std::uint32_t floor) {
    auto found = std::ranges::find(interior.floors, floor, &LabFloorPlan::floor);
    if (found == interior.floors.end() || found->core.Width() < 1.0F) {
        // A tower's floor with a plan of its own, or City Hall's galleries.
        found = std::ranges::find(interior.floors, 0U, &LabFloorPlan::floor);
    }
    std::vector<NavPoint> stops;
    if (found != interior.floors.end() && found->core.Width() >= 1.0F) {
        // Through the hall: the core's opening is at its middle.
        if (found->corridor) {
            stops.push_back({.position = CoreHallOf(*found), .floor = 0});
        }
        LeaveCore(stops, params, interior, *found, 0);
        std::erase_if(stops, [](const NavPoint& point) { return point.outside; });
    }
    return stops;
}

std::vector<NavPoint> WayFromCore(const KitParams& params, const LabInterior& interior,
                                  std::uint32_t floor) {
    const auto found = std::ranges::find(interior.floors, floor, &LabFloorPlan::floor);
    if (found == interior.floors.end()) {
        return {};  // No plan for this floor: nowhere to walk.
    }
    const LabFloorPlan& plan = *found;
    std::vector<NavPoint> stops;
    if (plan.core.Width() < 1.0F) {
        // No core to reach: from the middle of the floor straight out.
        const LabRect& inside = plan.inside;
        const float middle = (inside.x0 + inside.x1) * 0.5F;
        stops.push_back({.position = {middle, 0.0F, (inside.z0 + inside.z1) * 0.5F}, .floor = floor});
        StepOut(stops, params, plan, StreetSpotFor(params, middle, kDoorHalf));
        return SubdivideWay(stops, LotShift(params));
    }
    stops.push_back({.position = CoreHallOf(plan), .floor = floor});
    LeaveCore(stops, params, interior, plan, floor);
    return SubdivideWay(stops, LotShift(params));
}

}  // namespace mechapunk