// The walls of a lab home's interior (LabInterior.hpp): floor finishes,
// the corridor's walls with a door into every unit, party walls on the bay
// lines, the walls between a home's rooms, and the core: a dog-leg stair,
// lift shafts with their doors.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

#include <glm/geometric.hpp>

#include "LabInterior.hpp"

namespace mechapunk {
namespace {

using glm::vec3;

constexpr float kDoorWidth = 0.9F;
constexpr float kDoorTop = 2.2F;
constexpr float kPartition = 0.12F;
constexpr float kPartyWall = 0.2F;
constexpr float kRiser = 0.18F;
constexpr float kTread = 0.28F;
constexpr float kLanding = 1.2F;
constexpr float kShaft = 2.2F;

class Walls {
public:
    Walls(const KitParams& p, std::vector<KitPiece>& pieces) : p_(p), pieces_(pieces) {}

    void Floor(const LabInterior& interior, const LabFloorPlan& plan) {
        floor_ = plan.floor;
        doors_.clear();
        well_ = StairWell(p_, interior, plan.floor);
        y0_ = (static_cast<float>(plan.floor) * p_.floorHeight) + p_.slabThickness;
        y1_ = static_cast<float>(plan.floor + 1U) * p_.floorHeight;
        for (const LabUnit& unit : plan.units) {
            Finish(unit.rect);
            if (unit.enclosure == LabEnclosure::Open) {
                // A hall's walls between its rooms (screens) go up to its roof.
                const LabFrame frame = FrameOf(unit);
                for (const LabWall& wall : unit.walls) {
                    const LabRect box = frame.World(wall.local);
                    Add({box.x0, y0_, box.z0}, {box.x1, wall.height > 0.0F ? y0_ + wall.height : y1_, box.z1}, PieceKind::Partition);
                }
                continue;
            }
            if (unit.enclosure == LabEnclosure::Boxed) {
                Boxed(plan, unit);
                continue;
            }
            if (unit.turned) {
                Turned(plan, unit);
            } else {
            // A party wall on the unit's east bay line (the core has its own),
            // and on its west one where a link runs past it.
            // Skipped only where the core's wall covers the whole side.
            const bool coreBeside = std::abs(unit.rect.x1 - plan.core.x0) < 0.01F && plan.core.z0 <= unit.rect.z0 + 0.01F &&
                                    plan.core.z1 >= unit.rect.z1 - 0.01F;
            if (unit.rect.x1 < plan.inside.x1 - 0.01F && !coreBeside) {
                AlongZ(unit.rect.x1, unit.rect.z0, unit.rect.z1, kPartyWall);
            }
            if (std::ranges::any_of(plan.halls, [&](const LabRect& hall) {
                    return hall.Width() <= hall.Depth() && std::abs(hall.x1 - unit.rect.x0) < 0.01F && hall.z0 < unit.rect.z1 &&
                           hall.z1 > unit.rect.z0;
                })) {
                AlongZ(unit.rect.x0, unit.rect.z0, unit.rect.z1, kPartyWall);
            }
            }
            const LabFrame frame = FrameOf(unit);
            for (const LabWall& wall : unit.walls) {
                const LabRect box = frame.World(wall.local);
                const float top = wall.height > 0.0F ? y0_ + wall.height : y1_;
                Add({box.x0, wall.lintel ? y0_ + kDoorTop : y0_, box.z0}, {box.x1, top, box.z1}, PieceKind::Partition);
                if (wall.lintel) {
                    const bool alongX = box.Width() > box.Depth();
                    Doorway(alongX ? box.x0 : box.z0, alongX ? box.x1 : box.z1, alongX ? (box.z0 + box.z1) * 0.5F : (box.x0 + box.x1) * 0.5F,
                            alongX, alongX ? box.Depth() : box.Width());
                }
            }
        }
        const LabRect& core = plan.core;
        if (core.Width() < 1.0F) {
            return;  // A floor without stairs: a hall, a one-storey shop.
        }
        Finish(core);
        AlongZ(core.x0, core.z0, core.z1, kPartyWall);
        AlongZ(core.x1, core.z0, core.z1, kPartyWall);
        const float coreMiddle = (core.x0 + core.x1) * 0.5F;
        if (plan.corridor) {
            // A tower's corridor runs only as far as its floor lets it.
            const bool run = plan.corridorX1 > plan.corridorX0;
            const float x0 = run ? plan.corridorX0 : plan.inside.x0;
            const float x1 = run ? plan.corridorX1 : plan.inside.x1;
            Finish({x0, x1, plan.corridorZ0, plan.corridorZ1});
            std::vector<std::pair<float, float>> back;
            std::vector<std::pair<float, float>> front;
            // Open to the core's hall, on whichever side the core stands.
            if (std::abs(core.z0 - plan.corridorZ1) < 0.01F) {
                front.emplace_back(coreMiddle - 1.2F, coreMiddle + 1.2F);
            } else if (std::abs(core.z1 - plan.corridorZ0) < 0.01F) {
                back.emplace_back(coreMiddle - 1.2F, coreMiddle + 1.2F);
            }
            Links(plan, plan.corridorZ0, plan.corridorZ1, back, front);
            for (const LabUnit& unit : plan.units) {
                const std::pair door{unit.doorX - (kDoorWidth * 0.5F), unit.doorX + (kDoorWidth * 0.5F)};
                if (unit.kind == LabSpace::Lobby) {
                    front.emplace_back(unit.rect.x0, unit.rect.x1);  // Open to the corridor.
                } else if (IsShop(unit.kind)) {
                    continue;  // Shops open on the street.
                } else if (unit.doorOnPlusZ && std::abs(unit.rect.z1 - plan.corridorZ0) < 0.01F) {
                    back.push_back(door);
                } else if (!unit.doorOnPlusZ && std::abs(unit.rect.z0 - plan.corridorZ1) < 0.01F) {
                    front.push_back(door);
                }
            }
            AlongX(plan.corridorZ0, x0, x1, kPartition, back);
            AlongX(plan.corridorZ1, x0, x1, kPartition, front);
        }
        for (const LabRect& hall : plan.halls) {
            Finish(hall);
            if (hall.Width() <= hall.Depth()) {
                continue;  // A link: its neighbours' walls stand either side.
            }
            std::vector<std::pair<float, float>> back;
            std::vector<std::pair<float, float>> front;
            for (const LabUnit& unit : plan.units) {
                if (unit.doorX < hall.x0 || unit.doorX > hall.x1) {
                    continue;
                }
                const std::pair door{unit.doorX - (kDoorWidth * 0.5F), unit.doorX + (kDoorWidth * 0.5F)};
                if (unit.doorOnPlusZ && std::abs(unit.rect.z1 - hall.z0) < 0.01F) {
                    back.push_back(door);
                } else if (!unit.doorOnPlusZ && std::abs(unit.rect.z0 - hall.z1) < 0.01F) {
                    front.push_back(door);
                }
            }
            Links(plan, hall.z0, hall.z1, back, front);
            AlongX(hall.z0, hall.x0, hall.x1, kPartition, back);
            AlongX(hall.z1, hall.x0, hall.x1, kPartition, front);
        }
        // A core in front of its corridor turns its stair and lifts round.
        // (The same on every floor, with the stair, so the shafts stack.)
        mirror_ = StairOf(p_, interior).flipped;
        Core(interior, core);
        mirror_ = false;
    }

private:
    // A turned home's walls: its door's wall on the corridor along z, party
    // walls across its ends (the one at -z where no turned home stands).
    void Turned(const LabFloorPlan& plan, const LabUnit& unit) {
        const LabRect& r = unit.rect;
        const float x = unit.doorOnPlusZ ? r.x1 : r.x0;
        const float d0 = unit.doorX - (kDoorWidth * 0.5F);
        const float d1 = unit.doorX + (kDoorWidth * 0.5F);
        const float half = kPartition * 0.5F;
        Add({x - half, y0_, r.z0}, {x + half, y1_, d0}, PieceKind::Partition);
        Add({x - half, y0_ + kDoorTop, d0}, {x + half, y1_, d1}, PieceKind::Partition);
        Doorway(d0, d1, x, false, kPartition);
        Add({x - half, y0_, d1}, {x + half, y1_, r.z1}, PieceKind::Partition);
        AlongX(r.z1, r.x0, r.x1, kPartyWall, {});
        const bool shared = std::ranges::any_of(plan.units, [&](const LabUnit& other) {
            return other.turned && std::abs(other.rect.z1 - r.z0) < 0.01F && other.rect.x0 < r.x1 && other.rect.x1 > r.x0;
        });
        if (!shared) {
            AlongX(r.z0, r.x0, r.x1, kPartyWall, {});
        }
    }

    // Gaps where the links of a ring meet a corridor's walls.
    static void Links(const LabFloorPlan& plan, float z0, float z1, std::vector<std::pair<float, float>>& back,
                      std::vector<std::pair<float, float>>& front) {
        for (const LabRect& link : plan.halls) {
            if (link.Width() > link.Depth()) {
                continue;
            }
            if (std::abs(link.z1 - z0) < 0.01F) {
                back.emplace_back(link.x0, link.x1);
            } else if (std::abs(link.z0 - z1) < 0.01F) {
                front.emplace_back(link.x0, link.x1);
            }
        }
    }

    // A closed room of a workplace's bar: walls on its long faces (a door
    // in the one it opens on; a cell's is bars) and on its ends, where no
    // neighbour or the core already stands.
    void Boxed(const LabFloorPlan& plan, const LabUnit& unit) {
        const LabRect& r = unit.rect;
        const std::pair door{unit.doorX - (kDoorWidth * 0.5F), unit.doorX + (kDoorWidth * 0.5F)};
        const float doorZ = unit.doorOnPlusZ ? r.z1 : r.z0;
        const float otherZ = unit.doorOnPlusZ ? r.z0 : r.z1;
        // No wall of its own against an outside wall.
        const auto outside = [&](std::uint8_t side) { return (unit.facade & side) != 0; };
        if (!outside(unit.doorOnPlusZ ? 4U : 8U)) {
            AlongX(otherZ, r.x0, r.x1, kPartition, {});
        }
        // A shop, a kiosk, a mall's anchor: open right across its front.
        const bool front = IsShop(unit.kind) || unit.kind == LabSpace::Kiosk || unit.kind == LabSpace::Market;
        if (unit.kind == LabSpace::Cell) {
            // Bars from wall to wall, a rail along the top.
            for (float x = r.x0 + 0.12F; x < r.x1 - 0.06F; x += 0.15F) {
                Add({x - 0.02F, y0_, doorZ - 0.02F}, {x + 0.02F, y0_ + kDoorTop, doorZ + 0.02F}, PieceKind::Frame);
            }
            Add({r.x0, y0_ + kDoorTop, doorZ - (kPartition * 0.5F)}, {r.x1, y1_, doorZ + (kPartition * 0.5F)}, PieceKind::Partition);
        } else if (front) {
            AlongX(doorZ, r.x0, r.x1, kPartition, {{r.x0 + 0.4F, r.x1 - 0.4F}});
        } else {
            AlongX(doorZ, r.x0, r.x1, kPartition, {door});
        }
        const bool coreSpan = plan.core.z0 <= r.z0 + 0.01F && plan.core.z1 >= r.z1 - 0.01F;
        const auto standing = [&](float x) {
            return (coreSpan && (std::abs(x - plan.core.x0) < 0.01F || std::abs(x - plan.core.x1) < 0.01F)) ||
                   std::ranges::any_of(plan.units, [&](const LabUnit& other) {
                       return &other != &unit && other.enclosure == LabEnclosure::Boxed && std::abs(other.rect.x1 - x) < 0.01F;
                   });
        };
        if (!standing(r.x0) && !outside(1U)) {
            AlongZ(r.x0, r.z0, r.z1, kPartition);
        }
        if ((!coreSpan || std::abs(r.x1 - plan.core.x0) > 0.01F) && !outside(2U)) {
            AlongZ(r.x1, r.z0, r.z1, kPartition);
        }
        const LabFrame frame = FrameOf(unit);
        for (const LabWall& wall : unit.walls) {
            const LabRect box = frame.World(wall.local);
            Add({box.x0, y0_, box.z0}, {box.x1, wall.height > 0.0F ? y0_ + wall.height : y1_, box.z1}, PieceKind::Partition);
        }
    }

    // A door in a gap from a to b of a wall this thick on the line c: a
    // frame round it and the leaf shut in it (with the ornaments).
    void Doorway(float a, float b, float c, bool alongX, float thick) {
        if (!p_.ornaments || b - a < 0.6F) {
            return;  // No room for a door where the gap was clipped.
        }
        // Two walls on one line (a corridor's and a room's) share the door.
        const vec3 middle = alongX ? vec3{(a + b) * 0.5F, y0_, c} : vec3{c, y0_, (a + b) * 0.5F};
        if (std::ranges::any_of(doors_, [&](const vec3& other) { return glm::distance(other, middle) < 0.3F; })) {
            return;
        }
        doors_.push_back(middle);
        const auto put = [&](float u0, float u1, float depth, float height, Ornament ornament, PieceKind kind) {
            const float h = depth * 0.5F;
            const vec3 lo = alongX ? vec3{u0, y0_, c - h} : vec3{c - h, y0_, u0};
            const vec3 hi = alongX ? vec3{u1, y0_ + height, c + h} : vec3{c + h, y0_ + height, u1};
            pieces_.push_back({.minimum = lo, .maximum = hi, .kind = kind, .floor = floor_, .ornament = ornament,
                               .facing = static_cast<std::uint8_t>(alongX ? 0U : 1U)});
        };
        const float jamb = 0.08F * (b - a) / kDoorWidth;
        put(a - jamb, b + jamb, thick + 0.04F, kDoorTop + 0.08F, Ornament::DoorFrame, PieceKind::Frame);
        put(a + jamb, b - jamb, std::min(thick, 0.1F), kDoorTop - 0.04F, Ornament::Door, PieceKind::Furniture);
    }

    void Add(vec3 a, vec3 b, PieceKind kind) {
        if (b.x - a.x > 1e-3F && b.y - a.y > 1e-3F && b.z - a.z > 1e-3F) {
            pieces_.push_back({.minimum = a, .maximum = b, .kind = kind, .floor = floor_});
        }
    }
    // A floor finish, round the stair's well.
    void Finish(const LabRect& rect) {
        const LabRect& w = well_;
        if (w.Width() <= 0.0F || w.x0 >= rect.x1 || w.x1 <= rect.x0 || w.z0 >= rect.z1 || w.z1 <= rect.z0) {
            Add({rect.x0, y0_, rect.z0}, {rect.x1, y0_ + 0.02F, rect.z1}, PieceKind::Finish);
            return;
        }
        const float z0 = std::max(rect.z0, w.z0);
        const float z1 = std::min(rect.z1, w.z1);
        Add({rect.x0, y0_, rect.z0}, {rect.x1, y0_ + 0.02F, z0}, PieceKind::Finish);
        Add({rect.x0, y0_, z1}, {rect.x1, y0_ + 0.02F, rect.z1}, PieceKind::Finish);
        Add({rect.x0, y0_, z0}, {std::max(rect.x0, w.x0), y0_ + 0.02F, z1}, PieceKind::Finish);
        Add({std::min(rect.x1, w.x1), y0_, z0}, {rect.x1, y0_ + 0.02F, z1}, PieceKind::Finish);
    }
    // A wall on the line z from xa to xb, with gaps (doors up to the door
    // head; a gap as tall as the storey where it is wider than 2 m).
    void AlongX(float z, float xa, float xb, float thick, std::vector<std::pair<float, float>> gaps) {
        std::ranges::sort(gaps);
        float cursor = xa;
        for (const auto& [g0, g1] : gaps) {
            const float a = std::clamp(g0, xa, xb);
            const float b = std::clamp(g1, xa, xb);
            Add({cursor, y0_, z - (thick * 0.5F)}, {a, y1_, z + (thick * 0.5F)}, PieceKind::Partition);
            if (g1 - g0 < 2.0F) {
                Add({a, y0_ + kDoorTop, z - (thick * 0.5F)}, {b, y1_, z + (thick * 0.5F)}, PieceKind::Partition);
                Doorway(a, b, z, true, thick);
            }
            cursor = std::max(cursor, b);
        }
        Add({cursor, y0_, z - (thick * 0.5F)}, {xb, y1_, z + (thick * 0.5F)}, PieceKind::Partition);
    }
    // A railing on the line z from xa to xb standing on y: a handrail
    // 0.9 m up on posts about 0.5 m apart.
    void Balustrade(float xa, float xb, float z, float y) {
        Add({xa, y + 0.88F, z - 0.03F}, {xb, y + 0.93F, z + 0.03F}, PieceKind::Rail);
        for (float x = xa + 0.02F; x < xb - 0.01F; x += 0.5F) {
            Add({x, y, z - 0.015F}, {x + 0.03F, y + 0.88F, z + 0.015F}, PieceKind::Rail);
        }
    }
    void BalustradeZ(float x, float za, float zb, float y) {
        Add({x - 0.03F, y + 0.88F, za}, {x + 0.03F, y + 0.93F, zb}, PieceKind::Rail);
        for (float z = za + 0.02F; z < zb - 0.01F; z += 0.5F) {
            Add({x - 0.015F, y, z}, {x + 0.015F, y + 0.88F, z + 0.03F}, PieceKind::Rail);
        }
    }
    void AlongZ(float x, float za, float zb, float thick) {
        Add({x - (thick * 0.5F), y0_, za}, {x + (thick * 0.5F), y1_, zb}, PieceKind::Partition);
    }

    // A dog-leg stair in the core's west end: up along +x by the back
    // wall, a landing, back along -x in front of it, the same on every floor
    // (in the core all floors share) so it climbs the tower through the
    // wells in the slabs; the lifts in the east end, their doors toward the
    // hall.
    // A piece of the core, turned round its middle across z when it faces -z.
    void CoreAdd(const LabRect& core, vec3 a, vec3 b, PieceKind kind) {
        if (mirror_) {
            const float sum = core.z0 + core.z1;
            const float za = sum - b.z;
            const float zb = sum - a.z;
            a.z = za;
            b.z = zb;
        }
        Add(a, b, kind);
    }

    void Core(const LabInterior& interior, const LabRect& core) {
        const Stair stair = StairOf(p_, interior);
        if (stair.flight > 0) {
            const float end = stair.x0 + stair.run;
            const float hall = stair.flipped ? stair.z2 : stair.z2 + stair.band;          // Flight 2's open side.
            const float inner1 = stair.flipped ? stair.z1 : stair.z1 + stair.band;        // Between the flights.
            const float inner2 = stair.flipped ? stair.z2 + stair.band : stair.z2;
            const float zLow = std::min(stair.z1, stair.z2);
            const float zHigh = std::max(stair.z1, stair.z2) + stair.band;
            for (int step = 0; step < stair.flight; ++step) {
                const float x = stair.x0 + (static_cast<float>(step) * kTread);
                const float top = y0_ + (static_cast<float>(step + 1) * stair.rise);
                Add({x, std::max(y0_, top - 0.3F), stair.z1}, {x + kTread, top, stair.z1 + stair.band}, PieceKind::Slab);
                Balustrade(x, x + kTread, inner1, top);
                const float back = end - (static_cast<float>(step + 1) * kTread);
                const float upper = y0_ + (static_cast<float>(stair.flight + step + 1) * stair.rise);
                Add({back, upper - 0.3F, stair.z2}, {back + kTread, upper, stair.z2 + stair.band}, PieceKind::Slab);
                Balustrade(back, back + kTread, inner2, upper);
                Balustrade(back, back + kTread, hall, upper);
            }
            // The half landing, railed on its open sides.
            const float landing = y0_ + (static_cast<float>(stair.flight) * stair.rise);
            Add({end, landing - 0.3F, zLow}, {end + kLanding, landing, zHigh}, PieceKind::Slab);
            Balustrade(end, end + kLanding, hall, landing);
            BalustradeZ(end + kLanding, zLow, zHigh, landing);
            // Round the well the stair comes up through: along its open side
            // and across its far end.
            if (well_.Width() > 0.0F) {
                Balustrade(stair.x0 + 0.3F, end, hall, y0_);
                BalustradeZ(end, std::min(stair.z2, stair.z2 + stair.band), std::max(stair.z2, stair.z2 + stair.band), y0_);
            }
        }
        const float xs = core.x0 + 0.2F;
        const float run = stair.x0 + stair.run - xs;
        for (std::uint32_t lift = 0; lift < interior.lifts; ++lift) {
            const float x1 = core.x1 - 0.2F - (static_cast<float>(lift) * (kShaft + 0.2F));
            const float x0 = x1 - kShaft;
            if (x0 < xs + run + kLanding + 0.2F) {
                break;
            }
            const float z0 = core.z0 + 0.1F;
            const float z1 = std::min(core.z1 - 0.6F, z0 + kShaft);
            CoreAdd(core, {x0, y0_, z0}, {x0 + 0.15F, y1_, z1}, PieceKind::Partition);
            CoreAdd(core, {x1 - 0.15F, y0_, z0}, {x1, y1_, z1}, PieceKind::Partition);
            const float middle = (x0 + x1) * 0.5F;
            CoreAdd(core, {x0, y0_, z1 - 0.15F}, {middle - 0.55F, y1_, z1}, PieceKind::Partition);
            CoreAdd(core, {middle + 0.55F, y0_, z1 - 0.15F}, {x1, y1_, z1}, PieceKind::Partition);
            CoreAdd(core, {middle - 0.55F, y0_ + 2.1F, z1 - 0.15F}, {middle + 0.55F, y1_, z1}, PieceKind::Partition);
            CoreAdd(core, {middle - 0.55F, y0_, z1 - 0.1F}, {middle + 0.55F, y0_ + 2.1F, z1 - 0.05F}, PieceKind::Frame);
        }
    }

    const KitParams& p_;
    std::vector<KitPiece>& pieces_;
    std::uint32_t floor_{};
    float y0_{};
    float y1_{};
    bool mirror_{false};
    std::vector<vec3> doors_;  // The middles of this floor's doors.
    LabRect well_{};           // The stair's well in this floor.
};

}  // namespace

Stair StairOf(const KitParams& p, const LabInterior& interior) {
    // The core every floor with stairs shares.
    Stair stair;
    LabRect shared{-1e9F, 1e9F, -1e9F, 1e9F};
    bool any = false;
    for (const LabFloorPlan& plan : interior.floors) {
        if (plan.core.Width() >= 1.0F) {
            shared = {std::max(shared.x0, plan.core.x0), std::min(shared.x1, plan.core.x1), std::max(shared.z0, plan.core.z0),
                      std::min(shared.z1, plan.core.z1)};
            any = true;
        }
    }
    if (!any || shared.Width() < 1.0F || shared.Depth() < 1.0F) {
        return stair;
    }
    // An even count of risers, so the second flight ends on the floor above.
    const int risers = 2 * std::max(1, static_cast<int>(std::lround(p.floorHeight / (2.0F * kRiser))));
    stair.flight = risers / 2;
    stair.rise = p.floorHeight / static_cast<float>(risers);
    stair.run = static_cast<float>(stair.flight) * kTread;
    stair.band = std::min(1.2F, (shared.Depth() - 0.3F) * 0.5F);
    // Its foot past a landing on the floor at the west end, its back to the
    // core's wall away from the corridors that reach it.
    stair.x0 = shared.x0 + 0.2F + kLanding;
    int behind = 0;
    int before = 0;
    for (const LabFloorPlan& plan : interior.floors) {
        if (plan.corridor && plan.core.Width() >= 1.0F) {
            (plan.core.z0 >= plan.corridorZ1 - 0.01F ? before : behind) += 1;
        }
    }
    stair.flipped = before > behind;
    stair.z1 = stair.flipped ? shared.z1 - 0.1F - stair.band : shared.z0 + 0.1F;
    stair.z2 = stair.flipped ? stair.z1 - 0.1F - stair.band : stair.z1 + stair.band + 0.1F;
    return stair;
}

LabRect StairWell(const KitParams& p, const LabInterior& interior, std::uint32_t floor) {
    const auto below = std::ranges::find(interior.floors, floor - 1U, &LabFloorPlan::floor);
    const Stair stair = StairOf(p, interior);
    if (floor == 0 || stair.flight == 0 || below == interior.floors.end() || below->core.Width() < 1.0F) {
        return {};
    }
    return {stair.x0, stair.x0 + stair.run, std::min(stair.z1, stair.z2), std::max(stair.z1, stair.z2) + stair.band};
}

void BuildInterior(const KitParams& params, const LabInterior& interior, std::vector<KitPiece>& pieces) {
    Walls walls(params, pieces);
    for (const LabFloorPlan& plan : interior.floors) {
        walls.Floor(interior, plan);
    }
    if (params.ornaments) {
        FurnishInterior(params, interior, pieces);
    }
}

}  // namespace mechapunk
