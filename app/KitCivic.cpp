// REQ-304
// City Hall's front, on the masses MassingOf puts down: two towers of dark
// panels with red strips and slits of light, two columns of lit windows between
// them, a head for the clock, and a blank wall for the emblem over the doors. The
// marks are `Parapet` in a paint of their own, which every level of detail draws.

#include <algorithm>
#include <array>
#include <cstdint>
#include <initializer_list>

#include "BuildingKitInternal.hpp"

namespace mechapunk::kit {
namespace {

// How far the panels stand out of the walls: with the ledges over them, no
// further than the margin of the lot.
constexpr float kProud = kCityHallPanelMeters;
constexpr float kStrip = 0.55F;
constexpr float kMid = 0.4F;
constexpr float kFlat = 0.25F;
constexpr std::uint32_t kLedge = 28;  // The floor the thin ledges run along.

enum class Side : std::uint8_t { South, East, North, West };

}  // namespace

void Builder::PaintCivic() {
    for (KitPiece& piece : pieces_) {
        if (piece.paint == Paint::OfKind && (piece.kind == PieceKind::Wall || piece.kind == PieceKind::Parapet)) {
            piece.paint = Paint::Panel;
        }
    }
}

void Builder::CivicMarks() {
    const auto w = static_cast<float>(p_.lotWidth);
    const auto d = static_cast<float>(p_.lotDepth);
    // The two towers to their roofs, and what stands between them.
    const int third = p_.lotWidth / 3;
    const Mass west{.x0 = 0, .x1 = third, .z0 = 0, .z1 = p_.lotDepth, .firstFloor = 0, .endFloor = p_.floors};
    const Mass east{.x0 = p_.lotWidth - third, .x1 = p_.lotWidth, .z0 = 0, .z1 = p_.lotDepth, .firstFloor = 0, .endFloor = p_.floors};
    const Mass middle{.x0 = third, .x1 = p_.lotWidth - third, .z0 = kCityHallRecessMeters,
                      .z1 = p_.lotDepth - kCityHallRecessMeters, .firstFloor = kCityHallBlockFloors,
                      .endFloor = kCityHallShaftFloors};
    const auto x0 = static_cast<float>(middle.x0);
    const auto x1 = static_cast<float>(middle.x1);
    const auto recess = static_cast<float>(middle.z0);

    // Everything belongs to the floor it ends on; a long panel is cut where a
    // floor below that opens (`GoneAbove`).
    const auto box = [this](std::uint32_t floor, vec3 low, vec3 high, Paint paint) {
        floor_ = floor;
        Add(low, high, PieceKind::Parapet);
        pieces_.back().paint = paint;
    };
    // A box on a side of the lot: from `a0` to `a1` along it, `d0` to `d1` out of it.
    const auto on = [&](Side side, std::uint32_t floor, float a0, float a1, float y0, float y1, float d0, float d1,
                        Paint paint) {
        switch (side) {
            case Side::South: box(floor, {a0, y0, d + d0}, {a1, y1, d + d1}, paint); break;
            case Side::North: box(floor, {a0, y0, -d1}, {a1, y1, -d0}, paint); break;
            case Side::East: box(floor, {w + d0, y0, a0}, {w + d1, y1, a1}, paint); break;
            case Side::West: box(floor, {-d1, y0, a0}, {-d0, y1, a1}, paint); break;
        }
    };
    // A panel up the wall between two floors: a storey at a time where the
    // floors open, in two long pieces above them that meet behind the ledges.
    const auto panel = [&](Side side, std::uint32_t from, std::uint32_t to, float a0, float a1, float d0, float d1,
                           Paint paint) {
        for (std::uint32_t floor = from; floor < to;) {
            const std::uint32_t next = floor < kCityHallBlockFloors ? floor + 1
                                       : floor < kLedge            ? std::min(to, kLedge)
                                                                   : to;
            on(side, next - 1, a0, a1, Base(floor), Base(next), d0, d1, paint);
            floor = next;
        }
    };
    // A pane before the wall. It is no part of the wall's own window cells, so
    // every level of detail draws it with its painted room.
    const auto pane = [&](Side side, std::uint32_t floor, float a0, float a1, float y0, float y1, float out) {
        on(side, floor, a0, a1, y0, y1, out, out + 0.03F, Paint::OfKind);
        pieces_.back().kind = PieceKind::Glass;
        pieces_.back().index = glassIndex_++;
    };
    // A pier with a slit about `at` on every floor but its first and last: two
    // jambs, blocks between the slits, and glass deep behind them.
    const auto slitted = [&](Side side, std::uint32_t from, std::uint32_t to, float a0, float a1, float at, float d0,
                             float d1, Paint paint) {
        constexpr float kHalf = 0.35F;
        constexpr float kSill = 0.7F;
        constexpr float kHead = 2.6F;
        panel(side, from, to, a0, at - kHalf, d0, d1, paint);
        panel(side, from, to, at + kHalf, a1, d0, d1, paint);
        for (std::uint32_t floor = from; floor < to; ++floor) {
            const bool slit = floor > from && floor + 1 < to;
            on(side, floor, at - kHalf, at + kHalf, Base(floor), Base(floor) + (slit ? kSill : kHead), d0, d1, paint);
            on(side, floor, at - kHalf, at + kHalf, Base(floor) + kHead, Base(floor + 1), d0, d1, paint);
            if (slit) {
                pane(side, floor, at - kHalf, at + kHalf, Base(floor) + kSill, Base(floor) + kHead, d1 - 0.3F);
            }
        }
    };
    // Two strips and a ribbed band between them, 9.8 m in all about `at`.
    const auto strips = [&](Side side, std::uint32_t to, float at) {
        for (const float strip : {at - 3.8F, at + 3.8F}) {
            slitted(side, 0, to, strip - 1.1F, strip + 1.1F, strip, 0.0F, kStrip, Paint::Red);
        }
        panel(side, 0, to, at - 2.7F, at + 2.7F, 0.0F, kFlat, Paint::PanelLight);
        for (const float rib : {-1.6F, 0.0F, 1.6F}) {
            panel(side, 0, to, at + rib - 0.2F, at + rib + 0.2F, kFlat, kStrip, Paint::Panel);
        }
    };
    // A column of wide windows on a dark ground, a ledge between floors.
    const auto windows = [&](Side side, std::uint32_t from, float at, float out) {
        panel(side, from, kLedge, at - 2.1F, at + 2.1F, out, out + 0.08F, Paint::Dark);
        for (std::uint32_t floor = from; floor < kLedge; ++floor) {
            const float y0 = Base(floor) + 0.45F;
            const float y1 = Base(floor) + 2.7F;
            pane(side, floor, at - 1.95F, at + 1.95F, y0, y1, out + 0.1F);
            for (const float mullion : {-0.65F, 0.65F}) {
                on(side, floor, at + mullion - 0.05F, at + mullion + 0.05F, y0, y1, out + 0.08F, out + 0.2F, Paint::Dark);
            }
            on(side, floor, at - 2.1F, at + 2.1F, Base(floor), y0, out, out + 0.35F, Paint::Panel);
            on(side, floor, at - 2.1F, at + 2.1F, y1, Base(floor + 1), out, out + 0.35F, Paint::Panel);
        }
    };

    const std::uint32_t top = p_.floors;
    for (const Side side : {Side::South, Side::North}) {
        for (const bool right : {false, true}) {
            // Mirrored about the middle of the lot; `at` runs from the corner in.
            const auto place = [&](float from, float to, float out, Paint paint) {
                panel(side, 0, top, right ? w - to : from, right ? w - from : to, 0.0F, out, paint);
            };
            place(-kProud, 5.0F, kProud, Paint::Panel);
            place(5.0F, 8.1F, kMid, Paint::PanelLight);
            strips(side, top, right ? w - 13.0F : 13.0F);
            place(17.9F, 21.5F, kMid, Paint::PanelLight);
            place(21.5F, x0, kProud, Paint::Panel);
            // A line of light up the edge of the recess.
            const float edge = right ? x1 + 0.35F : x0 - 0.35F;
            panel(side, kCityHallBlockFloors, kLedge, edge - 0.1F, edge + 0.1F, kProud, kProud + 0.08F, Paint::RedLight);
        }
        // Between the towers: broad piers with slits, and two columns of windows.
        const float back = -recess;
        const float half = w * 0.5F;
        for (const float sign : {-1.0F, 1.0F}) {
            windows(side, kCityHallBlockFloors + 1, half + (sign * 5.6F), back);
            // From the middle out: where each pier starts, its slit, its end.
            for (const auto& [from, at, to] : {std::array{0.0F, 1.7F, 3.5F}, std::array{7.7F, 9.5F, 11.3F},
                                               std::array{11.3F, 13.0F, 15.0F}}) {
                slitted(side, kCityHallBlockFloors, kLedge + 1, half + std::min(sign * from, sign * to),
                        half + std::max(sign * from, sign * to), half + (sign * at), back, back + 0.9F, Paint::Panel);
            }
        }
        // The head the clock hangs on, between two red ledges.
        panel(side, kLedge + 1, kCityHallShaftFloors, x0, x1, back, -kCityHallHeadMeters, Paint::PanelLight);
        on(side, 28, x0, x1, Base(29) - 1.0F, Base(29) + 0.4F, back, 0.4F - kCityHallHeadMeters, Paint::Red);
        on(side, kCityHallShaftFloors - 1, x0, x1, Base(kCityHallShaftFloors) - 0.4F, Base(kCityHallShaftFloors) + 1.2F,
           back, 0.4F - kCityHallHeadMeters, Paint::Red);
        // The blank wall below them, over the doors on the street.
        panel(side, side == Side::South ? 3U : 0U, kCityHallBlockFloors, x0, x1, 0.0F, 0.6F, Paint::PanelLight);
        on(side, kCityHallBlockFloors - 1, x0, x1, Base(kCityHallBlockFloors), Base(kCityHallBlockFloors) + 1.3F, -0.6F,
           1.0F, Paint::Red);
    }
    for (const Side side : {Side::East, Side::West}) {
        const float half = d * 0.5F;
        panel(side, 0, top, 0.0F, 5.0F, 0.0F, kProud, Paint::Panel);
        panel(side, 0, top, d - 5.0F, d, 0.0F, kProud, Paint::Panel);
        for (const float sign : {-1.0F, 1.0F}) {
            const auto place = [&](float from, float to, float out, Paint paint) {
                panel(side, 0, top, half + std::min(sign * from, sign * to), half + std::max(sign * from, sign * to), 0.0F,
                      out, paint);
            };
            place(21.4F, 25.0F, kMid, Paint::PanelLight);
            strips(side, top, half + (sign * 16.5F));
            place(8.5F, 11.6F, kProud, Paint::Panel);
            windows(side, 2, half + (sign * 4.2F), kFlat);
        }
        panel(side, 0, top, half - 8.5F, half + 8.5F, 0.0F, kFlat, Paint::PanelLight);
        // The piers beside the windows stop for the head the clock hangs on.
        for (const auto& [from, to] : {std::array{0U, kLedge + 1}, std::array{kCityHallShaftFloors, top}}) {
            panel(side, from, to, half - 8.5F, half - 6.4F, kFlat, kProud, Paint::Panel);
            panel(side, from, to, half - 2.0F, half + 2.0F, kFlat, kProud, Paint::Panel);
            panel(side, from, to, half + 6.4F, half + 8.5F, kFlat, kProud, Paint::Panel);
        }
        panel(side, kLedge + 1, kCityHallShaftFloors, half - 8.5F, half + 8.5F, kFlat, kProud, Paint::PanelLight);
    }
    // Red ledges round both towers: two thin ones under the heads and a heavy
    // one along the top.
    const auto ledge = [&](const Mass& mass, std::uint32_t floor, float y0, float y1, float out, Paint paint) {
        const auto a = static_cast<float>(mass.x0) - out;
        const auto b = static_cast<float>(mass.x1) + out;
        box(floor, {a, y0, d}, {b, y1, d + out}, paint);
        box(floor, {a, y0, -out}, {b, y1, 0.0F}, paint);
        box(floor, {a, y0, 0.0F}, {static_cast<float>(mass.x0), y1, d}, paint);
        box(floor, {static_cast<float>(mass.x1), y0, 0.0F}, {b, y1, d}, paint);
    };
    for (const Mass* tower : {&west, &east}) {
        ledge(*tower, kLedge - 1, Base(kLedge) - 0.3F, Base(kLedge) + 0.3F, 0.9F, Paint::Red);
        ledge(*tower, kLedge, Base(kLedge + 1) - 0.3F, Base(kLedge + 1) + 0.3F, 0.9F, Paint::Red);
        ledge(*tower, top - 1, Base(top) - 0.7F, Base(top) + 1.1F, 1.0F, Paint::Red);
        // A line of light under each, which draws the building in the dark.
        ledge(*tower, kLedge - 1, Base(kLedge) - 0.45F, Base(kLedge) - 0.3F, 0.85F, Paint::RedLight);
        ledge(*tower, top - 1, Base(top) - 0.9F, Base(top) - 0.7F, 0.95F, Paint::RedLight);
        // A mast with a light on the outer corner behind.
        const float x = tower == &west ? 6.0F : w - 6.0F;
        const float roof = RoofOf(*tower);
        floor_ = top - 1;
        Add({x - 0.2F, roof, 5.8F}, {x + 0.2F, roof + 11.0F, 6.2F}, PieceKind::Frame);
        Add({x - 0.3F, roof + 11.0F, 5.7F}, {x + 0.3F, roof + 11.5F, 6.3F}, PieceKind::Beacon);
    }
    // Machines behind blades on the roof between them.
    const float roof = RoofOf(middle);
    for (const float sign : {-1.0F, 1.0F}) {
        const float from = (w * 0.5F) + (sign > 0.0F ? 0.6F : 0.6F - (x1 - x0) * 0.5F);
        const float to = from + ((x1 - x0) * 0.5F) - 1.2F;
        box(kCityHallShaftFloors - 1, {from, roof, recess + 3.0F}, {to, roof + 6.4F, d - recess - 3.0F}, Paint::Dark);
        for (int blade = 0; blade < 8; ++blade) {
            const float y = roof + 0.5F + (static_cast<float>(blade) * 0.75F);
            box(kCityHallShaftFloors - 1, {from - 0.15F, y, recess + 2.7F}, {to + 0.15F, y + 0.25F, d - recess - 2.7F},
                Paint::Panel);
        }
    }
    // Over the doors a row of lit windows, and over them a red canopy the width
    // of the front and beyond, with lines of light under it.
    on(Side::South, 2, x0, x1, Base(2), Base(3), 0.0F, 0.3F, Paint::Dark);
    for (int column = 0; column < 16; ++column) {
        const float at = x0 + 0.95F + (static_cast<float>(column) * (x1 - x0 - 1.9F) / 15.0F);
        pane(Side::South, 2, at - 0.75F, at + 0.75F, Base(2) + 0.2F, Base(3) - 0.6F, 0.32F);
    }
    on(Side::South, 2, x0 - 6.0F, x1 + 6.0F, Base(3) - 0.4F, Base(3) + 1.0F, 0.0F, 2.8F, Paint::Red);
    for (const float out : {1.3F, 2.4F}) {
        on(Side::South, 2, x0 - 5.0F, x1 + 5.0F, Base(3) - 0.5F, Base(3) - 0.4F, out, out + 0.25F, Paint::WarmLight);
    }
    // Two banners beside the emblem: red, with a stripe of gold.
    for (const float sign : {-1.0F, 1.0F}) {
        const float at = (w * 0.5F) + (sign * 11.0F);
        for (std::uint32_t floor = 4; floor < 7; ++floor) {
            const float y0 = Base(floor);
            const float y1 = Base(floor + 1);
            on(Side::South, floor, at - 1.5F, at + 1.5F, y0, y1, 0.6F, 0.7F, Paint::Red);
            on(Side::South, floor, at - 0.35F, at + 0.35F, y0, y1, 0.7F, 0.74F, Paint::Gold);
        }
    }
}

}  // namespace mechapunk::kit
