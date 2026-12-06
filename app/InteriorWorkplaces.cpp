// Workplace floors: workspaces fitted out for their trade, and stores opened
// in them.

#include "Interior.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <utility>
#include <vector>
#include <glm/common.hpp>
#include <glm/ext/vector_float2.hpp>
#include <glm/trigonometric.hpp>
#include "mechapunk/sim/Venues.hpp"

#include "InteriorKit.hpp"

namespace mechapunk {
namespace {

constexpr vec3 kIndustrialFloor{0.36F, 0.36F, 0.34F};

// How many of a thing `pitch` meters apart fit in `length` after a margin,
// at least one and at most `most`.
int Fit(float length, float margin, float pitch, int most) {
    return std::clamp(static_cast<int>((length - margin) / pitch), 1, most);
}

// Workspaces of a workplace floor, fitted out for their trade: `width` along
// the corridor, `depth` away from it (22 m across a whole arm, 9.8 m on one
// side of a corridor).
void Workspace(FloorPlan& plan, const sim::Room& room, const Frame& f, float width,
               float depth, std::vector<vec3> entry) {
    RoomPlan area = AreaOf(room, f, width, depth);
    area.entry = std::move(entry);
    auto& spots = area.spots;
    const std::string_view name = room.name;
    const auto starts = [&](std::string_view prefix) {
        return name.starts_with(prefix);
    };
    // Two of a thing across a wide room, one in the middle of a narrow one.
    const std::vector<float> pair =
        width >= 7.0F ? std::vector<float>{width * 0.3F, width * 0.7F}
                      : std::vector<float>{width * 0.5F};
    if (starts("Smelting")) {
        for (int furnace = 0; furnace < Fit(width, 0.2F, 3.4F, 3); ++furnace) {
            const float x = 1.8F + (3.4F * static_cast<float>(furnace));
            Place(plan, PropKind::Furnace, f.At(x, 1.5F), f.Dir(0, 1));
            spots.push_back(MakeSpot(f, x, 3.4F, {0, -1}, Pose::Standing));
        }
        for (const float x : pair) {
            Place(plan, PropKind::Conveyor, f.At(x, 8.0F), f.Dir(0, 1));
            spots.push_back(MakeSpot(f, x - 1.0F, 7.1F, {0, 1}, Pose::Standing));
            spots.push_back(MakeSpot(f, x + 1.0F, 8.9F, {0, -1}, Pose::Standing));
        }
    } else if (starts("Assembly")) {
        for (int line = 0; line < Fit(depth, 1.5F, 5.5F, 3); ++line) {
            const float u = 4.0F + (5.5F * static_cast<float>(line));
            Place(plan, PropKind::Conveyor, f.At(width * 0.5F, u), f.Dir(0, 1));
            if (width >= 7.0F) {
                Place(plan, PropKind::RobotArm, f.At((width * 0.5F) + 2.6F, u), f.Dir(-1, 0));
            }
            spots.push_back(MakeSpot(f, (width * 0.5F) - 1.0F, u - 0.9F, {0, 1}, Pose::Standing));
            spots.push_back(MakeSpot(f, (width * 0.5F) + 0.5F, u + 0.9F, {0, -1}, Pose::Standing));
        }
    } else if (starts("Service")) {
        for (const float x : pair) {
            Place(plan, PropKind::CarLift, f.At(x, 7.0F), f.Dir(0, 1));
            spots.push_back(MakeSpot(f, std::min(x + 1.5F, width - 0.4F), 7.0F, {-1, 0},
                                     Pose::Standing));
        }
        for (int bench = 0; bench < Fit(width, 0.0F, 2.4F, 4); ++bench) {
            const float x = 1.2F + (2.4F * static_cast<float>(bench));
            Place(plan, PropKind::Workbench, f.At(x, 0.6F), f.Dir(0, 1));
            spots.push_back(MakeSpot(f, x, 1.4F, {0, -1}, Pose::Standing));
        }
    } else if (starts("Kitchen")) {
        for (int counter = 0; counter < Fit(width, 0.4F, 3.0F, 3); ++counter) {
            const float x = 1.6F + (3.0F * static_cast<float>(counter));
            Place(plan, PropKind::KitchenCounter, f.At(x, 0.4F), f.Dir(0, 1));
            spots.push_back(MakeSpot(f, x, 1.2F, {0, -1}, Pose::Standing));
            Place(plan, PropKind::PrepTable, f.At(x, 5.0F), f.Dir(0, 1));
            spots.push_back(MakeSpot(f, x, 5.8F, {0, -1}, Pose::Standing));
        }
        Place(plan, PropKind::Fridge, f.At(width - 0.4F, 3.0F), f.Dir(-1, 0));
        Place(plan, PropKind::Fridge, f.At(width - 0.4F, 4.0F), f.Dir(-1, 0));
    } else if (starts("Server")) {
        const int racks = Fit(width, 1.6F, 0.65F, 12);
        for (int row = 0; row < Fit(depth, 1.5F, 4.5F, 4); ++row) {
            const float u = 2.0F + (4.5F * static_cast<float>(row));
            for (int rack = 0; rack < racks; ++rack) {
                Place(plan, PropKind::ServerRack,
                      f.At(1.2F + (0.65F * static_cast<float>(rack)), u), f.Dir(0, 1));
            }
            for (const float x : pair) {
                spots.push_back(MakeSpot(f, x, u + 1.4F, {0, -1}, Pose::Standing));
            }
        }
    } else {
        // Office floors and workspaces from early saves: rows of desks.
        for (int row = 0; row < Fit(depth, 2.6F, 3.2F, 4); ++row) {
            for (int column = 0; column < Fit(width, 0.6F, 2.3F, 4); ++column) {
                const float x = 1.4F + (2.3F * static_cast<float>(column));
                const float u = 2.0F + (3.2F * static_cast<float>(row));
                Place(plan, PropKind::Desk, f.At(x, u), f.Dir(0, 1));
                Place(plan, PropKind::Chair, f.At(x, u + 0.7F), f.Dir(0, -1),
                      Fabric(room.id.value));
                spots.push_back(WithItem(MakeSpot(f, x, u + 0.7F, {0, -1}, Pose::Sitting), f,
                                         PropKind::Mug, x + 0.5F, u + 0.15F, 0.78F));
            }
        }
        Place(plan, PropKind::Plant, f.At(0.5F, depth - 0.6F), f.Dir(0, -1));
    }
    FillStanding(area, f, 1.0F, width - 1.0F, depth - 6.0F, depth - 1.0F, room.capacity);
    LampGrid(plan, f, width, depth, room.id, 6.0F);
    plan.rooms.push_back(std::move(area));
}

}  // namespace

namespace interior_detail {

void WorkplaceFloor(FloorPlan& plan, const Layout& layout,
                    const std::vector<const sim::Room*>& rooms, bool ground) {
    Core(plan, layout);
    // Two workspaces in an arm of five bays or more, one in a shorter one,
    // each a whole number of bays wide.
    const auto slots = [&](std::uint32_t arm) {
        const std::uint32_t bays = layout.ArmLength(arm);
        return bays >= 5 ? 2U : (bays > 0 ? 1U : 0U);
    };
    auto [first, second] = ArmShare(rooms.size(), slots(0), slots(1));
    first = std::min(first, layout.ArmLength(0));
    second = static_cast<std::uint32_t>(rooms.size()) - first;
    std::vector<Opening> doors;
    if (ground) {
        doors.push_back(DoorAt(CoreMiddle(layout.core), 2.0F));
    }
    std::size_t index = 0;
    for (std::uint32_t arm = 0; arm < 2; ++arm) {
        const std::uint32_t bays = layout.ArmLength(arm);
        if (bays == 0) {
            continue;
        }
        const float direction = ArmDirection(arm);
        const vec3 mouth = layout.Mouth(arm);
        // Both sides as long: rooms reach across the arm. One side only: a
        // corridor along the other, open to the outside wall.
        const bool across = layout.Bays(arm, 1.0F) > 0 && layout.Bays(arm, -1.0F) > 0;
        const float side = layout.Bays(arm, 1.0F) > 0 ? 1.0F : -1.0F;
        if (!across) {
            Corridor(plan, layout, arm, kCorridorFloor);
        }
        const std::uint32_t count = std::min(arm == 0 ? first : second, bays);
        if (count == 0) {
            FloorFinish(plan, {layout.BayX(arm, 0), across ? -kHalfDepth : side * kCorridorHalf},
                        {layout.BayX(arm, bays), side * kHalfDepth}, kIndustrialFloor);
        }
        std::vector<Opening> corridorDoors;
        std::uint32_t from = 0;
        for (const std::uint32_t width : SplitBays(bays, count)) {
            const float near = layout.BayX(arm, from);
            const float far = layout.BayX(arm, from + width);
            const float meters = std::abs(far - near);
            const sim::Room& room = *rooms[index++];
            if (across) {
                const Frame frame{.x0 = near, .mx = direction, .z0 = -kHalfDepth, .sz = 1.0F};
                FloorFinish(plan, {near, -kHalfDepth}, {far, kHalfDepth}, kIndustrialFloor);
                if (from > 0) {
                    Wall(plan, {near, -kHalfDepth}, {near, kHalfDepth}, kInteriorThickness,
                         {DoorAt(0.0F, 1.6F)}, kPlaster);
                }
                if (ground && room.kind != sim::RoomKind::Workspace) {
                    // A venue opened in a workplace, or a unit standing
                    // empty: a store with its own door to the street.
                    const float left = std::min(near, far);
                    Store(plan, room, Frame{.x0 = left, .mx = 1.0F, .z0 = -kHalfDepth, .sz = 1.0F},
                          meters);
                    doors.push_back(DoorAt(left + (meters * 0.5F), 1.8F));
                } else {
                    Workspace(plan, room, frame, meters, kFootprintDepthMeters,
                              {mouth, frame.At(0.8F, kHalfDepth)});
                }
            } else {
                const Frame frame{.x0 = near, .mx = direction, .z0 = side * kCorridorHalf,
                                  .sz = side};
                FloorFinish(plan, {near, side * kCorridorHalf}, {far, side * kHalfDepth},
                            kIndustrialFloor);
                if (from > 0) {
                    Wall(plan, {near, side * kCorridorHalf}, {near, side * kHalfDepth},
                         kInteriorThickness, {}, kPlaster);
                }
                corridorDoors.push_back(frame.SpanX(0.6F, 1.6F, {.top = kDoorTop}));
                Workspace(plan, room, frame, meters, kUnitDepth,
                          {mouth, vec3{frame.At(1.1F, 0.0F).x, 0.0F, 0.0F},
                           frame.At(1.1F, 0.7F)});
            }
            from += width;
        }
        if (!across) {
            Wall(plan, {ArmStart(layout.core, arm), side * kCorridorHalf},
                 {layout.BayX(arm, bays), side * kCorridorHalf}, kInteriorThickness,
                 corridorDoors, kPlaster);
        }
    }
    Exterior(plan, layout, doors);
}

}  // namespace interior_detail

}  // namespace mechapunk
