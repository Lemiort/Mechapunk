// REQ-362
// See LiftQueue.hpp.

#include "LiftQueue.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

#include <glm/common.hpp>
#include <glm/geometric.hpp>

#include "LiftShafts.hpp"

namespace mechapunk {
namespace {

// Whether (x, z), in lot-centred metres, is within `margin` of a wall or a
// piece of furniture of `floor`.
bool Blocked(const InteriorRead& read, std::uint32_t floor, float x, float z, float margin) {
    return std::ranges::any_of(read.pieces, [&](const KitPiece& piece) {
        return piece.floor == floor &&
               (piece.kind == PieceKind::Wall || piece.kind == PieceKind::Partition || piece.kind == PieceKind::Furniture) &&
               x > piece.minimum.x - margin && x < piece.maximum.x + margin && z > piece.minimum.z - margin &&
               z < piece.maximum.z + margin;
    });
}

bool Within(const LabRect& rect, float x, float z, float margin) {
    return x > rect.x0 - margin && x < rect.x1 + margin && z > rect.z0 - margin && z < rect.z1 + margin;
}

}  // namespace

std::vector<glm::vec3> LiftWaitPlaces(const InteriorRead& read, std::uint32_t floor, std::uint32_t car) {
    const auto plan = std::ranges::find(read.interior.floors, floor, &LabFloorPlan::floor);
    const std::vector<LiftShaft> shafts = LiftShaftsOf(read.params, read.interior, floor);
    if (plan == read.interior.floors.end() || shafts.empty()) {
        return {};
    }
    // The shafts, the floor's inside and the stair are in the plan's raw lot
    // metres; the pieces are centred on the lot.
    const float halfWidth = static_cast<float>(read.params.lotWidth) * 0.5F;
    const float halfDepth = static_cast<float>(read.params.lotDepth) * 0.5F;
    const LiftShaft& own = shafts.at(std::min<std::size_t>(car, shafts.size() - 1U));
    const glm::vec3 door = own.Door();
    const std::vector<LabRect> wells{StairWell(read.params, read.interior, floor),
                                     StairWell(read.params, read.interior, floor + 1U)};
    const auto clear = [&](float x, float z, float margin) {
        return !Blocked(read, floor, x - halfWidth, z - halfDepth, margin);
    };
    std::vector<glm::vec3> places;
    constexpr int kRows = 5;
    constexpr int kAside = 7;
    constexpr float kFarthest = 4.5F;
    for (int row = 0; row < kRows; ++row) {
        const float z = own.DoorWall() + (own.toward * (0.45F + (0.55F * static_cast<float>(row))));
        for (int step = -kAside; step <= kAside; ++step) {
            if (step == 0) {
                continue;
            }
            // Both sides of the doors, the way out of them left free.
            const float side = step > 0 ? 1.0F : -1.0F;
            const float x = own.Middle() + (side * (own.gap + 0.25F + (0.5F * static_cast<float>(std::abs(step) - 1))));
            const float away = std::hypot(x - door.x, z - door.z);
            if (away > kFarthest || !Within(plan->inside, x, z, -0.25F) || !clear(x, z, 0.2F)) {
                continue;
            }
            const bool inTheWay = std::ranges::any_of(shafts, [&](const LiftShaft& shaft) {
                const float before = (z - shaft.DoorWall()) * shaft.toward;
                return Within(shaft.rect, x, z, 0.25F) ||
                       (std::abs(x - shaft.Middle()) < shaft.gap + 0.15F && before > -0.1F && before < 1.6F);
            });
            if (inTheWay || std::ranges::any_of(wells, [&](const LabRect& well) {
                    return well.Width() > 0.0F && Within(well, x, z, 0.25F);
                })) {
                continue;
            }
            bool reached = true;
            for (float along = 0.1F; reached && along < away; along += 0.1F) {
                const float part = along / away;
                reached = clear(door.x + ((x - door.x) * part), door.z + ((z - door.z) * part), 0.05F);
            }
            if (reached) {
                places.emplace_back(x - halfWidth, 0.0F, z - halfDepth);
            }
        }
    }
    const glm::vec3 centred{door.x - halfWidth, 0.0F, door.z - halfDepth};
    std::ranges::stable_sort(places, {}, [&](const glm::vec3& at) { return glm::distance(at, centred); });
    return places;
}

void LiftQueue::NewFrame() {
    ++frame_;
    for (auto entry = held_.begin(); entry != held_.end();) {
        std::erase_if(entry->second, [&](const Held& held) { return held.seen + 1U < frame_; });
        entry = entry->second.empty() ? held_.erase(entry) : std::next(entry);
    }
}

glm::vec3 LiftQueue::Take(sim::EntityId building, std::uint32_t floor, std::uint32_t car, std::uint64_t robot,
                          const glm::vec3& door, float apart, const std::function<std::vector<glm::vec3>()>& places) {
    const auto [doors, added] = doors_.try_emplace({building.value, floor, car});
    if (added) {
        doors->second = places();
    }
    std::vector<Held>& here = held_[{building.value, floor}];
    if (const auto had = std::ranges::find(here, robot, &Held::robot); had != here.end()) {
        if (had->car == car) {
            had->seen = frame_;
            return had->at;
        }
        here.erase(had);  // It went over to the other car's doors.
    }
    glm::vec3 best = door;
    float room = -1.0F;
    for (const glm::vec3& at : doors->second) {
        float nearest = std::numeric_limits<float>::max();
        for (const Held& held : here) {
            nearest = std::min(nearest, glm::distance(held.at, at));
        }
        if (nearest >= apart) {
            best = at;
            break;
        }
        if (nearest > room) {
            room = nearest;
            best = at;
        }
    }
    here.push_back({.robot = robot, .car = car, .at = best, .seen = frame_});
    return best;
}

LiftStand WaitingAt(const glm::vec3& door, const glm::vec3& place, double settled, double now, float speed) {
    const float length = glm::distance(door, place);
    const float walked = std::clamp(static_cast<float>(now - settled) * speed, 0.0F, length);
    const bool there = walked >= length;
    const glm::vec3 position = length > 0.0F ? glm::mix(door, place, walked / length) : door;
    // It walks to its place, and there turns to the doors.
    const glm::vec3 facing = there ? door - place : place - door;
    return {.position = position,
            .direction = length > 0.0F ? facing / length : glm::vec3{0.0F},
            .speed = there ? 0.0F : speed};
}

LiftStand SteppingIn(const glm::vec3& door, const glm::vec3& place, const glm::vec3& inside, double settled, double opens,
                     double boards, double now, float speed) {
    const glm::vec3 from = WaitingAt(door, place, settled, opens, speed).position;
    const float back = glm::distance(from, door);
    const float in = glm::distance(door, inside);
    const float all = back + in;
    // A short step takes its usual twentieth of a minute, a long one as long as
    // the walk does, but never past the car's leaving.
    const double takes = std::clamp(boards - opens, 1e-6, std::max(0.05, static_cast<double>(all / speed)));
    const float walked = static_cast<float>(std::clamp((now - opens) / takes, 0.0, 1.0)) * all;
    LiftStand stand{.speed = walked > 0.0F && walked < all ? static_cast<float>(all / takes) : 0.0F};
    glm::vec3 facing{0.0F};
    if (walked < back) {
        stand.position = glm::mix(from, door, walked / back);
        facing = door - from;
    } else {
        stand.position = in > 0.0F ? glm::mix(door, inside, std::min(1.0F, (walked - back) / in)) : inside;
        // It walks in facing the back and turns to the doors.
        facing = walked < all ? inside - door : door - inside;
    }
    const float length = glm::length(facing);
    stand.direction = length > 1e-4F ? facing / length : glm::vec3{0.0F, 0.0F, 1.0F};
    return stand;
}

}  // namespace mechapunk
