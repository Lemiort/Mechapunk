// The rooms of a home (LabInterior.hpp): each type is a set of rooms, each
// with a least width and area, laid out in the unit's frame (u from the end
// with the door, v from the door's wall to the windows).
//
// A studio: an entry and a bathroom by the door, a kitchenette beside them
// along the corridor wall, and one room by the windows for living and
// sleeping. A flat: entry, bathroom and kitchen along the corridor wall, a
// hall across the flat, then the living room and the bedrooms side by side
// along the windows; width beyond the least goes 40 % to the living room,
// the rest to the bedrooms.

#include <algorithm>
#include <vector>

#include "LabInterior.hpp"

namespace mechapunk {
namespace {

constexpr float kHalf = 0.06F;  // Half an inner wall.
constexpr float kEntry = 1.4F;
constexpr float kBathroom = 2.2F;
constexpr float kKitchen = 2.4F;
constexpr float kHall = 1.2F;
constexpr float kLiving = 3.4F;
constexpr float kBedroom = 2.8F;
constexpr float kBedroomArea = 8.5F;
constexpr float kLivingArea = 14.0F;
constexpr float kStudioArea = 16.0F;

// A wall along u at v from u0 to u1, with door gaps [a, b] (a lintel over each).
void WallU(LabUnit& unit, float v, float u0, float u1, std::vector<std::pair<float, float>> doors = {}) {
    std::ranges::sort(doors);
    float cursor = u0;
    for (const auto& [a, b] : doors) {
        if (a > cursor) {
            unit.walls.push_back({{cursor, a, v - kHalf, v + kHalf}, false});
        }
        unit.walls.push_back({{a, b, v - kHalf, v + kHalf}, true});
        cursor = b;
    }
    if (u1 > cursor) {
        unit.walls.push_back({{cursor, u1, v - kHalf, v + kHalf}, false});
    }
}
void WallV(LabUnit& unit, float u, float v0, float v1) { unit.walls.push_back({{u - kHalf, u + kHalf, v0, v1}, false}); }

}  // namespace

bool LayOutHome(LabSpace kind, float width, float depth, LabUnit& unit) {
    unit.rooms.clear();
    unit.walls.clear();
    const float w = width;
    const float d = depth;
    if (kind == LabSpace::Studio) {
        const float wet = std::clamp(d - 5.4F, 2.2F, 3.0F);
        const float bath = kEntry + kBathroom;
        if (d < wet + 2.6F || w < bath + 1.8F || w * (d - wet) < kStudioArea) {
            return false;
        }
        unit.rooms = {{LabRoomKind::Entry, {0.0F, kEntry, 0.0F, wet}},
                      {LabRoomKind::Bathroom, {kEntry, bath, 0.0F, wet}},
                      {LabRoomKind::Kitchen, {bath, w, 0.0F, wet}},
                      {LabRoomKind::Living, {0.0F, w, wet, d}}};
        WallV(unit, kEntry, 0.0F, wet);
        WallV(unit, bath, 0.0F, wet);
        WallU(unit, wet, kEntry, bath, {{kEntry + 0.3F, kEntry + 1.05F}});
        return true;
    }
    int bedrooms = 0;
    switch (kind) {
        case LabSpace::OneBed: bedrooms = 1; break;
        case LabSpace::TwoBed: bedrooms = 2; break;
        case LabSpace::ThreeBed: bedrooms = 3; break;
        default: return false;
    }
    const float wet = std::clamp(d - 6.6F, 2.2F, 3.2F);
    const float band = d - wet - kHall;  // The rooms along the windows.
    const float least = kLiving + (static_cast<float>(bedrooms) * kBedroom);
    const float bath = kEntry + kBathroom;
    if (w < std::max(least, bath + kKitchen) || band < 2.9F) {
        return false;
    }
    const float extra = w - least;
    const float living = kLiving + (extra * 0.4F);
    const float bedroom = kBedroom + (extra * 0.6F / static_cast<float>(bedrooms));
    if (living * band < kLivingArea || bedroom * band < kBedroomArea) {
        return false;
    }
    const float front = wet + kHall;
    unit.rooms = {{LabRoomKind::Entry, {0.0F, kEntry, 0.0F, wet}},
                  {LabRoomKind::Bathroom, {kEntry, bath, 0.0F, wet}},
                  {LabRoomKind::Kitchen, {bath, w, 0.0F, wet}},
                  {LabRoomKind::Hall, {0.0F, w, wet, front}},
                  {LabRoomKind::Living, {0.0F, living, front, d}}};
    WallV(unit, kEntry, 0.0F, wet);
    WallV(unit, bath, 0.0F, wet);
    // The bathroom's door and the kitchen's wide opening onto the hall.
    WallU(unit, wet, kEntry, w, {{kEntry + 0.3F, kEntry + 1.05F}, {bath + 0.4F, bath + 1.6F}});
    std::vector<std::pair<float, float>> doors;
    for (int index = 0; index < bedrooms; ++index) {
        const float u0 = living + (static_cast<float>(index) * bedroom);
        const float u1 = index + 1 == bedrooms ? w : u0 + bedroom;
        unit.rooms.push_back({LabRoomKind::Bedroom, {u0, u1, front, d}});
        WallV(unit, u0, front, d);
        doors.emplace_back(u0 + 0.25F, u0 + 1.05F);
    }
    WallU(unit, front, living, w, doors);
    return true;
}

}  // namespace mechapunk
