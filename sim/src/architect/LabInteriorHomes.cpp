// The rooms of a home (LabPlan.hpp): each type is a set of rooms, each
// with a least width and area, laid out in the unit's frame (u from the end
// with the door, v from the door's wall to the windows).
//
// From the door: a service row along the corridor wall (entry, bathroom,
// kitchen of at most 3.6 m, in a wide flat a second bathroom and a
// storeroom), a hall across the flat, then the living room and bedrooms side
// by side along the windows, no deeper than 4.8 m. In a deep flat a row
// between the hall and those rooms holds a dining space open to the living
// room and, before each bedroom, a dressing room (a study when deep), which
// one walks through to the bedroom. A studio is one room by the windows
// with, when deep, a sleeping alcove behind it.
//
// A dorm's shower room: toilets in cubicles along one side wall, shower
// cubicles along the far wall, basins on the other side wall.

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

#include "mechapunk/sim/architect/LabPlan.hpp"

namespace mechapunk {
namespace {

constexpr float kHalf = 0.06F;  // Half an inner wall.
constexpr float kEntry = 1.4F;
constexpr float kBathroom = 2.2F;
constexpr float kKitchen = 2.4F;
constexpr float kKitchenMost = 3.6F;
constexpr float kSecondBath = 1.9F;
constexpr float kStoreLeast = 1.2F;
constexpr float kStoreMost = 2.6F;
constexpr float kHall = 1.2F;
constexpr float kLiving = 3.4F;
constexpr float kBedroom = 2.8F;
constexpr float kBedroomMost = 4.2F;
constexpr float kBedroomArea = 8.5F;
constexpr float kLivingArea = 12.0F;
constexpr float kStudioArea = 16.0F;
constexpr float kRoomDepth = 4.8F;   // Rooms along the windows, at most.
constexpr float kInnerLeast = 2.0F;  // The row behind them, at least.
constexpr float kDoor = 0.8F;

using Doors = std::vector<std::pair<float, float>>;

// A wall along u at v from u0 to u1, with door gaps (a lintel over each).
void WallU(LabUnit& unit, float v, float u0, float u1, Doors doors = {}) {
    std::ranges::sort(doors);
    float cursor = u0;
    for (const auto& [a, b] : doors) {
        if (a > cursor) {
            unit.walls.push_back({{cursor, a, v - kHalf, v + kHalf}});
        }
        unit.walls.push_back({{a, b, v - kHalf, v + kHalf}, true});
        cursor = b;
    }
    if (u1 > cursor) {
        unit.walls.push_back({{cursor, u1, v - kHalf, v + kHalf}});
    }
}
void WallV(LabUnit& unit, float u, float v0, float v1) { unit.walls.push_back({{u - kHalf, u + kHalf, v0, v1}}); }

// The service row from u = 0 to w, `depth` deep: entry, bathroom, kitchen,
// then (with `second`) a second bathroom, then storerooms; what is left
// widens the kitchen. Its doors open onto the room in front of it.
void ServiceRow(LabUnit& unit, float w, float depth, bool second) {
    float u = kEntry;
    unit.rooms.push_back({LabRoomKind::Entry, {0.0F, u, 0.0F, depth}});
    Doors doors;
    const auto room = [&](LabRoomKind kind, float width, bool wide) {
        unit.rooms.push_back({kind, {u, u + width, 0.0F, depth}});
        WallV(unit, u, 0.0F, depth);
        doors.emplace_back(u + 0.3F, u + (wide ? std::min(width - 0.3F, 1.6F) : 0.3F + kDoor));
        u += width;
    };
    room(LabRoomKind::Bathroom, kBathroom, false);
    float left = w - u;
    float kitchen = std::min(left, kKitchenMost);
    left -= kitchen;
    const bool bath = second && left >= kSecondBath;
    if (bath) {
        left -= kSecondBath;
    }
    std::vector<float> stores;
    if (left >= kStoreLeast) {
        const auto count = static_cast<int>(std::ceil(left / kStoreMost));
        stores.assign(static_cast<std::size_t>(count), left / static_cast<float>(count));
        left = 0.0F;
    }
    kitchen += left;
    room(LabRoomKind::Kitchen, kitchen, true);
    if (bath) {
        room(LabRoomKind::Bathroom, kSecondBath, false);
    }
    for (const float store : stores) {
        room(LabRoomKind::Storage, store, false);
    }
    WallU(unit, depth, kEntry, w, doors);
}

// A run of rooms side by side across `width`: the given ones at their
// least, the width past that spread by weight up to each one's most, and
// past that more rooms of `more` (none narrower than its least; a sliver
// left goes to the first room).
struct Column {
    LabRoomKind kind;
    float least;
    float most;
    float weight;
};
std::vector<std::pair<LabRoomKind, float>> Columns(const std::vector<Column>& columns, const Column& more, float width) {
    std::vector<std::pair<LabRoomKind, float>> out;
    float extra = width;
    float weights = 0.0F;
    for (const Column& column : columns) {
        out.emplace_back(column.kind, column.least);
        extra -= column.least;
        weights += column.weight;
    }
    if (extra < 0.0F) {
        return {};
    }
    for (int pass = 0; pass < 2 && extra > 1e-3F; ++pass) {
        float given = 0.0F;
        for (std::size_t index = 0; index < columns.size(); ++index) {
            const float share = pass == 0 ? extra * columns[index].weight / weights : extra - given;
            const float add = std::clamp(std::min(share, columns[index].most - out[index].second), 0.0F, extra - given);
            out[index].second += add;
            given += add;
        }
        extra -= given;
    }
    if (extra > 1e-3F) {
        auto count = static_cast<int>(std::ceil(extra / more.most));
        if (extra / static_cast<float>(count) < more.least) {
            count = static_cast<int>(extra / more.least);
        }
        if (count == 0) {
            out.front().second += extra;
        } else {
            for (int index = 0; index < count; ++index) {
                out.emplace_back(more.kind, extra / static_cast<float>(count));
            }
        }
    }
    return out;
}

bool Studio(float w, float d, LabUnit& unit) {
    const float wet = std::clamp(d - 9.0F, 2.2F, 3.0F);
    const float rest = d - wet;
    // A deep studio sleeps in an alcove behind its room.
    const float alcove = rest > 6.0F ? std::min(rest - 4.0F, 3.2F) : 0.0F;
    const float room = rest - alcove;
    if (room < 2.8F || w < kEntry + kBathroom + 1.8F || w * room < kStudioArea) {
        return false;
    }
    ServiceRow(unit, w, wet, false);
    // A row of rooms open to each other: a wall stub at each end of a
    // line between two.
    const auto row = [&](const std::vector<std::pair<LabRoomKind, float>>& rooms, float v0, float v1) {
        float u = 0.0F;
        for (const auto& [kind, width] : rooms) {
            unit.rooms.push_back({kind, {u, u + width, v0, v1}});
            if (u > 0.0F) {
                unit.walls.push_back({{u - kHalf, u + kHalf, v0, v0 + 0.5F}});
                unit.walls.push_back({{u - kHalf, u + kHalf, v1 - 0.5F, v1}});
            }
            u += width;
        }
    };
    if (alcove > 0.0F) {
        const float v = wet + alcove;
        row(Columns({{LabRoomKind::Bedroom, 2.4F, std::min(kBedroomMost, 1.8F * alcove), 1.0F}},
                    {LabRoomKind::Storage, kStoreLeast, kStoreMost, 1.0F}, w),
            wet, v);
        unit.walls.push_back({{0.0F, 0.6F, v - kHalf, v + kHalf}});
        unit.walls.push_back({{w - 0.6F, w, v - kHalf, v + kHalf}});
    }
    // A wide studio sleeps in a niche beside its room.
    row(Columns({{LabRoomKind::Living, 3.0F, std::max(3.0F, std::min(6.0F, 1.8F * room)), 1.0F}},
                {LabRoomKind::Bedroom, 2.2F, std::min(kBedroomMost, 1.8F * room), 1.0F}, w),
        wet + alcove, d);
    return true;
}

bool Flat(int bedrooms, float w, float d, LabUnit& unit) {
    const float rest = d - kHall;
    const float wet = std::clamp(rest - kRoomDepth, 2.2F, kKitchenMost);
    float band = rest - wet;
    // A deep flat: rows of dining space and dressing rooms or studies
    // before the rooms, each at most as deep as a kitchen.
    float inner = 0.0F;
    if (band > kRoomDepth + 0.4F) {
        inner = std::max(kInnerLeast, band - kRoomDepth);
        band -= inner;
    }
    const int rows = inner > 0.0F ? static_cast<int>(std::ceil(inner / kKitchenMost)) : 0;
    if (w < kEntry + kBathroom + kKitchen || band < 2.9F) {
        return false;
    }
    // Width past the least: 40 % to the living room, the rest to the
    // bedrooms, each up to its most; past that studies by the windows.
    const float cap = 1.8F * band;
    std::vector<Column> wanted{{LabRoomKind::Living, kLiving, std::max(kLiving, std::min(6.0F, cap)), 0.4F}};
    for (int index = 0; index < bedrooms; ++index) {
        wanted.push_back({LabRoomKind::Bedroom, kBedroom, std::min(kBedroomMost, cap), 0.6F / static_cast<float>(bedrooms)});
    }
    const auto columns = Columns(wanted, {LabRoomKind::Study, 2.2F, std::min(kBedroomMost, cap), 1.0F}, w);
    if (columns.empty() || columns.front().second * band < kLivingArea || columns.back().second * band < 6.5F ||
        columns[1].second * band < kBedroomArea) {
        return false;
    }
    ServiceRow(unit, w, wet, bedrooms >= 2);
    const float front = wet + kHall;
    const float rooms = front + inner;
    const float rowDepth = rows > 0 ? inner / static_cast<float>(rows) : 0.0F;
    unit.rooms.push_back({LabRoomKind::Hall, {0.0F, w, wet, front}});
    // Each line across: the hall's wall, the walls between rows, the wall
    // before the rooms; a door in each column, in the same place, so one
    // walks through.
    std::vector<Doors> lines(static_cast<std::size_t>(rows + 1));
    std::vector<float> starts(static_cast<std::size_t>(rows + 1), 0.0F);
    float u = 0.0F;
    for (std::size_t column = 0; column < columns.size(); ++column) {
        const auto [kind, width] = columns[column];
        const bool living = column == 0;
        for (int row = 0; row < rows; ++row) {
            const float v0 = front + (static_cast<float>(row) * rowDepth);
            // Over the living room the row by it is dining space, open to it.
            LabRoomKind inside = rowDepth >= 2.6F ? LabRoomKind::Study : LabRoomKind::Storage;
            if (living) {
                inside = row + 1 == rows ? LabRoomKind::Dining : LabRoomKind::Storage;
            }
            unit.rooms.push_back({inside, {u, u + width, v0, v0 + rowDepth}});
        }
        unit.rooms.push_back({kind, {u, u + width, rooms, d}});
        if (!living) {
            WallV(unit, u, front, d);
        }
        for (int line = 0; line <= rows; ++line) {
            // The living room is open to the hall, and to its dining space.
            const bool open = living && (rows == 0 || line == rows);
            if (open) {
                starts[static_cast<std::size_t>(line)] = u + width;
            } else {
                lines[static_cast<std::size_t>(line)].emplace_back(u + 0.25F, u + 0.25F + kDoor);
            }
        }
        u += width;
    }
    for (int line = 0; line <= rows; ++line) {
        WallU(unit, front + (static_cast<float>(line) * rowDepth), starts[static_cast<std::size_t>(line)], w,
              lines[static_cast<std::size_t>(line)]);
    }
    return true;
}

// Toilet cubicles 1.35 m deep along u = 0 from past the door, shower
// cubicles 1.05 m deep along the far wall (a restroom has none); the
// washroom between.
bool ShowerRoom(float w, float d, LabUnit& unit, bool withShowers) {
    constexpr float kToiletDeep = 1.35F;
    constexpr float kToiletWide = 0.95F;
    constexpr float kShowerDeep = 1.05F;
    constexpr float kShowerWide = 1.1F;
    constexpr float kLow = 2.0F;
    constexpr float kThin = 0.03F;
    const float showerV = withShowers ? d - kShowerDeep : d;
    const float first = 1.3F;
    const int toilets = std::max(0, static_cast<int>((showerV - 0.9F - first) / kToiletWide));
    const int showers = withShowers ? static_cast<int>(w / kShowerWide) : 0;
    if (w < kToiletDeep + 1.4F || toilets == 0 || (withShowers && showers == 0)) {
        return false;
    }
    const float last = first + (static_cast<float>(toilets) * kToiletWide);
    unit.rooms.push_back({LabRoomKind::Washroom, {kToiletDeep, w, 0.0F, showerV}});
    unit.rooms.push_back({LabRoomKind::Washroom, {0.0F, kToiletDeep, 0.0F, first}});
    unit.rooms.push_back({LabRoomKind::Washroom, {0.0F, kToiletDeep, last, showerV}});
    for (int index = 0; index < toilets; ++index) {
        const float v0 = first + (static_cast<float>(index) * kToiletWide);
        const float v1 = v0 + kToiletWide;
        unit.rooms.push_back({LabRoomKind::ToiletCubicle, {0.0F, kToiletDeep, v0, v1}});
        unit.walls.push_back({{0.0F, kToiletDeep, v0 - kThin, v0 + kThin}, false, kLow});
        // Its front, a door's gap in the middle.
        unit.walls.push_back({{kToiletDeep - kThin, kToiletDeep + kThin, v0, v0 + 0.15F}, false, kLow});
        unit.walls.push_back({{kToiletDeep - kThin, kToiletDeep + kThin, v1 - 0.15F, v1}, false, kLow});
    }
    unit.walls.push_back({{0.0F, kToiletDeep, last - kThin, last + kThin}, false, kLow});
    const float wide = w / static_cast<float>(std::max(1, showers));
    for (int index = 0; index < showers; ++index) {
        const float u0 = static_cast<float>(index) * wide;
        unit.rooms.push_back({LabRoomKind::ShowerCubicle, {u0, u0 + wide, showerV, d}});
        if (index > 0) {
            unit.walls.push_back({{u0 - kThin, u0 + kThin, showerV, d}, false, kLow});
        }
    }
    return true;
}

}  // namespace

bool LayOutHome(LabSpace kind, float width, float depth, LabUnit& unit) {
    unit.rooms.clear();
    unit.walls.clear();
    bool fits = false;
    switch (kind) {
        case LabSpace::Studio: fits = Studio(width, depth, unit); break;
        case LabSpace::OneBed: fits = Flat(1, width, depth, unit); break;
        case LabSpace::TwoBed: fits = Flat(2, width, depth, unit); break;
        case LabSpace::ThreeBed: fits = Flat(3, width, depth, unit); break;
        case LabSpace::ShowerRoom: fits = ShowerRoom(width, depth, unit, true); break;
        case LabSpace::Restroom: fits = ShowerRoom(width, depth, unit, false); break;
        default: break;
    }
    if (!fits) {
        unit.rooms.clear();
        unit.walls.clear();
    }
    return fits;
}

}  // namespace mechapunk
