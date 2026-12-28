// REQ-113
// The doors of the ground floor on the street, built into its wall: each cuts
// an opening of its own and stands in it, one leaf deep, in a frame through
// the wall. In a glass front the frame holds glass leaves under a transom,
// with the front's panes going on at both sides.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

#include "BuildingKitInternal.hpp"
#include "StreetFront.hpp"

namespace mechapunk::kit {

namespace {
constexpr float kHead = 2.2F;        // The leaf's height.
constexpr float kJamb = 0.1F;        // The frame's width: kDoorHalf less half a leaf.
constexpr float kLeafThick = 0.12F;  // With the handles.
constexpr float kStile = 0.07F;      // The steel round a glass leaf's pane.
constexpr float kNarrowest = 0.6F;   // A window left beside a door is no narrower.
constexpr float kSameDoor = 0.02F;
}  // namespace

// On deck access, each home's door and the core's hall open onto the
// walkway: glass doors, the windows beside them moved out of the way.
void Builder::DeckDoors(const Edge& edge, std::vector<Opening>& openings) const {
    if (p_.style != LabStyle::Gallery || (floor_ == 0 && !p_.streetDoors.empty()) || !edge.alongX || edge.out < 0.0F || floor_ >= interior_.floors.size()) {
        return;
    }
    const LabFloorPlan& plan = interior_.floors[floor_];
    if (std::abs(static_cast<float>(edge.line) - (plan.inside.z1 + p_.wallThickness)) > 0.01F) {
        return;
    }
    const float clear = p_.floorHeight - p_.slabThickness;
    std::vector<Opening> doors;
    const auto door = [&](float x, float width) {
        const float s = x - static_cast<float>(edge.a0);
        doors.push_back({s - (width * 0.5F), s + (width * 0.5F), 0.0F, std::min(2.2F, clear - 0.1F), true});
    };
    for (const LabUnit& unit : plan.units) {
        door(unit.doorX, 1.0F);
    }
    door((plan.core.x0 + plan.core.x1) * 0.5F, 2.4F);
    std::erase_if(openings, [&](const Opening& window) {
        return std::ranges::any_of(doors, [&](const Opening& d) { return window.s0 < d.s1 + 0.15F && window.s1 > d.s0 - 0.15F; });
    });
    openings.insert(openings.end(), doors.begin(), doors.end());
}

void Builder::CutStreetDoors(const Edge& edge, std::vector<Opening>& openings) const {
    if (floor_ != 0 || !edge.alongX || edge.out < 0.0F) {
        return;
    }
    const Floorplate plate = PlateAt(0);
    std::vector<Opening> doors;
    for (const float x : p_.streetDoors) {
        const int column = std::clamp(static_cast<int>(std::floor(x)), 0, p_.lotWidth - 1);
        bool nearest = edge.a0 <= column && column < edge.a1;
        for (int z = edge.line; z < p_.lotDepth; ++z) {
            nearest = nearest && plate.At(column, z) < 0;
        }
        if (!nearest) {
            continue;
        }
        const float half = p_.doorX && std::abs(*p_.doorX - x) < kSameDoor ? kFrontDoorHalf : kDoorHalf;
        const float s = x - static_cast<float>(edge.a0);
        doors.push_back({.s0 = s - half, .s1 = s + half, .y0 = 0.0F, .y1 = kHead + kJamb});
    }
    std::ranges::sort(doors, {}, &Opening::s0);
    // Doors that would run into each other are one wider entrance.
    std::vector<Opening> apart;
    for (const Opening& door : doors) {
        if (!apart.empty() && door.s0 < apart.back().s1) {
            apart.back().s1 = std::max(apart.back().s1, door.s1);
        } else {
            apart.push_back(door);
        }
    }
    for (Opening& door : apart) {
        door.leaves = std::max(1, static_cast<int>(std::lround(door.s1 - door.s0 - (2.0F * kJamb))));
        std::vector<Opening> kept;
        for (const Opening& window : openings) {
            if (window.s1 <= door.s0 || window.s0 >= door.s1) {
                kept.push_back(window);
                continue;
            }
            const bool glassFront = window.leaves == 0 && window.y0 < 0.05F;
            if (glassFront) {
                door.glassDoor = true;
                door.y1 = std::max(door.y1, window.y1);
            }
            // What is left of the glass at each side of the door.
            const float least = glassFront ? 0.0F : kNarrowest;
            Opening before = window;
            before.s1 = door.s0;
            Opening after = window;
            after.s0 = door.s1;
            for (const Opening& side : {before, after}) {
                if (side.s1 - side.s0 > least + 1e-3F && (glassFront || window.mullions)) {
                    kept.push_back(side);
                }
            }
        }
        openings = std::move(kept);
    }
    openings.insert(openings.end(), apart.begin(), apart.end());
}

void Builder::StreetDoor(const Edge& edge, const Opening& opening, FacadeKit kit) {
    const std::size_t first = pieces_.size();
    const PieceKind glass = kit == FacadeKit::Panoramic ? PieceKind::Panorama : PieceKind::Glass;
    const float s0 = opening.s0 + kJamb;
    const float s1 = opening.s1 - kJamb;
    const float y0 = slabTop_;
    const float head = y0 + kHead;
    const float top = y0 + opening.y1;
    const float back = -p_.wallThickness - 0.02F;
    constexpr float kFront = 0.03F;
    AddAlong(edge, opening.s0, s0, y0, top, back, kFront, PieceKind::Frame);
    AddAlong(edge, s1, opening.s1, y0, top, back, kFront, PieceKind::Frame);
    AddAlong(edge, s0, s1, head, std::min(head + kJamb, top), back, kFront, PieceKind::Frame);
    // The leaves hang in the plane of the glass beside them, or mid-wall.
    const float pane = kit == FacadeKit::Panoramic ? -0.045F
                                                   : -std::min(p_.glassRecess, p_.wallThickness - 0.03F) - 0.015F;
    const float middle = opening.glassDoor ? pane : -p_.wallThickness * 0.5F;
    if (top - head - kJamb > 0.1F) {
        AddAlong(edge, s0, s1, head + kJamb, top, pane - 0.015F, pane + 0.015F, glass);
    }
    const float width = (s1 - s0) / static_cast<float>(opening.leaves);
    for (int leaf = 0; leaf < opening.leaves; ++leaf) {
        const float a = s0 + (width * static_cast<float>(leaf));
        const float b = a + width;
        if (!opening.glassDoor) {
            OrnamentAlong(edge, a, b, y0, head, middle - (kLeafThick * 0.5F), middle + (kLeafThick * 0.5F),
                          Ornament::Door, PieceKind::Furniture);
            continue;
        }
        const auto steel = [&](float from, float to, float low, float high, float out) {
            AddAlong(edge, from, to, low, high, middle - out, middle + out, PieceKind::Frame);
        };
        constexpr float kThin = 0.025F;
        steel(a, a + kStile, y0, head, kThin);
        steel(b - kStile, b, y0, head, kThin);
        steel(a + kStile, b - kStile, y0, y0 + (2.0F * kStile), kThin);
        steel(a + kStile, b - kStile, head - kStile, head, kThin);
        // A pull bar on both faces, by the edge that opens.
        const bool right = leaf % 2 == 0;
        const float bar = right ? b - kStile - 0.06F : a + kStile + 0.03F;
        steel(bar, bar + 0.03F, y0 + 0.75F, y0 + 1.45F, 0.06F);
        AddAlong(edge, a + kStile, b - kStile, y0 + (2.0F * kStile), head - kStile, middle - 0.01F, middle + 0.01F,
                 glass);
    }
    for (std::size_t index = first; index < pieces_.size(); ++index) {
        pieces_[index].door = true;
        if (pieces_[index].kind == PieceKind::Panorama) {
            pieces_[index].outward = 1;
        }
    }
}

}  // namespace mechapunk::kit
