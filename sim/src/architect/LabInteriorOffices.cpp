// The rooms of an office floor (LabPlan.hpp). An open office zone keeps a way
// along every side that is not an outside wall - together they are the
// floor's main corridors - and the block inside them is cut into rows of rooms
// along inner corridors: private offices by the windows, bays for teams,
// meeting rooms, a kitchen, toilets. A zone never loses the seats its jobs
// need: rooms with fewer seats are cut only while enough are left. A zone too
// small for rooms, or whose rooms could not be reached, stays open.
// REQ-317

#include "LabInteriorOffices.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace mechapunk::offices {
namespace {

constexpr float kWay = 1.2F;        // Kept along the zone's inner sides.
constexpr float kCorridor = 1.6F;
constexpr float kWall = 0.1F;
constexpr float kDoor = 0.9F;
constexpr float kLeastRow = 3.2F;   // The depth a pod of desks needs.
constexpr float kLeastSegment = 3.2F;
constexpr float kSlot = 4.3F;       // The width of a pod with its chairs.
constexpr float kLeastSlot = 3.6F;
constexpr float kTurnedSlot = 3.3F;  // The same of a pod turned.
constexpr float kLeastTurned = 3.05F;
constexpr float kPodPitch = 3.6F;
constexpr float kPlaceArea = 8.0F;  // The default of city.deskAreaSquareMeters.
constexpr float kCubicle = 1.0F;
constexpr float kOutside = 0.35F;   // An outside wall's thickness, and a little.

struct Row {
    float b0{};
    float b1{};
    bool doorsLow{};  // Its rooms open toward lower b.
    int hall{-1};     // The corridor they open on; -1: the way round the block.
    bool window{};
};

struct Slot {
    std::size_t row{};
    int segment{};
    float a0{};
    float a1{};
    LabRoomKind kind{LabRoomKind::TeamBay};
};

// One zone's cut, along its axis a (x, or z when turned) and across it (b).
class Cut {
public:
    // `outer`: the sides taken as outside walls, no way kept along them.
    Cut(LabUnit& unit, const LabRect& core, std::uint8_t outer, bool turned, bool toilets, std::size_t variant)
        : unit_(unit), turned_(turned), toilets_(toilets), variant_(variant) {
        const auto side = [&](std::uint8_t plain, std::uint8_t swapped) { return (outer & (turned ? swapped : plain)) == 0; };
        endLow_ = side(1U, 4U);
        endHigh_ = side(2U, 8U);
        bandLow_ = side(4U, 1U);
        bandHigh_ = side(8U, 2U);
        const float length = turned ? unit.rect.Depth() : unit.rect.Width();
        const float depth = turned ? unit.rect.Width() : unit.rect.Depth();
        a0_ = endLow_ ? kWay : 0.0F;
        a1_ = length - (endHigh_ ? kWay : 0.0F);
        b0_ = bandLow_ ? kWay : 0.0F;
        b1_ = depth - (bandHigh_ ? kWay : 0.0F);
        const float x = ((core.x0 + core.x1) * 0.5F) - unit.rect.x0;
        const float z = ((core.z0 + core.z1) * 0.5F) - unit.rect.z0;
        coreA_ = turned ? z : x;
        coreB_ = turned ? x : z;
    }

    // False, and the unit untouched, where the rooms do not fit.
    bool Run() {
        if (a1_ - a0_ < 2.0F * kLeastSegment || b1_ - b0_ < kLeastRow || !Rows()) {
            return false;
        }
        Slots();
        unit_.rooms.clear();
        unit_.walls.clear();
        unit_.doors.clear();
        for (const LabRect& corridor : corridors_) {
            unit_.rooms.push_back({LabRoomKind::Hall, corridor});
        }
        Exits();
        Assign();
        Rooms();
        Walls();
        const LabRect block = At(a0_, a1_, b0_, b1_);
        unit_.block = {unit_.rect.x0 + block.x0, unit_.rect.x0 + block.x1, unit_.rect.z0 + block.z0, unit_.rect.z0 + block.z1};
        return true;
    }

private:
    [[nodiscard]] LabRect At(float a0, float a1, float b0, float b1) const {
        return turned_ ? LabRect{b0, b1, a0, a1} : LabRect{a0, a1, b0, b1};
    }
    void Door(float a, float b, float da, float db, int from, int to) {
        unit_.doors.push_back(turned_ ? LabDoor{b, a, db, da, from, to} : LabDoor{a, b, da, db, from, to});
    }
    void WallAlong(float a0, float a1, float b, bool lintel = false) {
        if (a1 - a0 > 0.01F) {
            unit_.walls.push_back({At(a0, a1, b - (kWall * 0.5F), b + (kWall * 0.5F)), lintel});
        }
    }
    void WallAcross(float a, float b0, float b1, float height = 0.0F) {
        unit_.walls.push_back({At(a - (kWall * 0.5F), a + (kWall * 0.5F), b0, b1), false, height});
    }

    // The rows of rooms and the corridors between them, and the link that
    // brings the corridors out to the way round the block.
    bool Rows() {
        const float depth = b1_ - b0_;
        const bool towardLow = bandLow_ && (!bandHigh_ || coreB_ < (b0_ + b1_) * 0.5F);
        if (depth < (2.0F * kLeastRow) + kCorridor) {
            if (bandLow_ || bandHigh_) {
                rows_.push_back({b0_, b1_, towardLow, -1, towardLow ? !bandHigh_ : !bandLow_});
                return true;
            }
            if (depth < kLeastRow + kCorridor || (!endLow_ && !endHigh_)) {
                return false;
            }
            corridors_.push_back(At(a0_, a1_, b0_, b0_ + kCorridor));
            corridorB_.push_back(b0_ + (kCorridor * 0.5F));
            rows_.push_back({b0_ + kCorridor, b1_, true, 0, true});
            return true;
        }
        const int pairs = depth < 17.0F ? 1 : 2 + static_cast<int>((depth - 17.0F) / 10.0F);
        const float row = (depth - (static_cast<float>(pairs) * kCorridor)) / static_cast<float>(2 * pairs);
        for (int pair = 0; pair < pairs; ++pair) {
            const float b = b0_ + (static_cast<float>(pair) * ((2.0F * row) + kCorridor));
            rows_.push_back({b, b + row, false, pair, pair == 0 && !bandLow_});
            corridors_.push_back(At(a0_, a1_, b + row, b + row + kCorridor));
            corridorB_.push_back(b + row + (kCorridor * 0.5F));
            const float far = b + row + kCorridor;
            rows_.push_back({far, far + row, true, pair, pair + 1 == pairs && !bandHigh_});
        }
        const bool ends = endLow_ || endHigh_;
        const bool shortEnough = endLow_ && endHigh_ && a1_ - a0_ < 14.0F;
        if ((bandLow_ || bandHigh_) && !shortEnough && (!ends || a1_ - a0_ > 10.0F)) {
            Link(towardLow);
        }
        return ends || linked_;
    }

    void Link(bool towardLow) {
        const float half = kCorridor * 0.5F;
        float middle = std::clamp(coreA_, a0_ + half, a1_ - half);
        // No sliver of a row beside it.
        if (middle - half - a0_ < kLeastSegment) {
            middle = a0_ + half;
        } else if (a1_ - middle - half < kLeastSegment) {
            middle = a1_ - half;
        }
        linked_ = true;
        linkLow_ = towardLow;
        link0_ = middle - half;
        link1_ = middle + half;
        linkB0_ = towardLow ? b0_ : corridorB_.front() - half;
        linkB1_ = towardLow ? corridorB_.back() + half : b1_;
        corridors_.push_back(At(link0_, link1_, linkB0_, linkB1_));
    }

    void Exits() {
        const int link = static_cast<int>(corridors_.size()) - 1;
        for (std::size_t index = 0; index < corridorB_.size(); ++index) {
            const int hall = static_cast<int>(index);
            const float b = corridorB_[index];
            if (endLow_) {
                Door(a0_, b, -1.0F, 0.0F, hall, -1);
            }
            if (endHigh_) {
                Door(a1_, b, 1.0F, 0.0F, hall, -1);
            }
            if (linked_) {
                Door((link0_ + link1_) * 0.5F, b, 0.0F, 0.0F, hall, link);
            }
        }
        if (linked_) {
            Door((link0_ + link1_) * 0.5F, linkLow_ ? b0_ : b1_, 0.0F, linkLow_ ? -1.0F : 1.0F, link, -1);
        }
    }

    void Slots() {
        for (std::size_t index = 0; index < rows_.size(); ++index) {
            const Row& row = rows_[index];
            const auto segment = [&](float a0, float a1, int number) {
                if (a1 - a0 < 1.0F) {
                    return;
                }
                // A row too deep for one pod and not deep enough for two
                // takes its pods turned, side by side.
                const float deep = row.b1 - row.b0;
                const bool narrow = deep >= 4.6F && deep < kLeastRow + kPodPitch;
                const float pitch = narrow ? kTurnedSlot : kSlot;
                const float least = narrow ? kLeastTurned : kLeastSlot;
                const int count = std::max(1, std::min(static_cast<int>(std::lround((a1 - a0) / pitch)), static_cast<int>((a1 - a0) / least)));
                const float wide = (a1 - a0) / static_cast<float>(count);
                for (int slot = 0; slot < count; ++slot) {
                    slots_.push_back({index, number, a0 + (static_cast<float>(slot) * wide), a0 + (static_cast<float>(slot + 1) * wide)});
                }
            };
            if (linked_ && row.b0 >= linkB0_ - 0.01F && row.b1 <= linkB1_ + 0.01F) {
                segment(a0_, link0_, 0);
                segment(link1_, a1_, 1);
            } else {
                segment(a0_, a1_, 0);
            }
        }
    }

    [[nodiscard]] int Seats(const Slot& slot, LabRoomKind kind) const {
        const float depth = rows_[slot.row].b1 - rows_[slot.row].b0;
        switch (kind) {
            case LabRoomKind::TeamBay: return 4 * (1 + static_cast<int>((depth - kLeastRow) / kPodPitch));
            case LabRoomKind::Cabinet: return (slot.a1 - slot.a0 >= 4.0F ? 2 : 1) * (depth >= 3.8F ? 2 : 1);  // A visitor's chair each.
            case LabRoomKind::MeetingRoom: return 6;
            case LabRoomKind::Pantry: return depth >= 3.7F ? 4 : 2;
            default: return 0;
        }
    }

    // Every slot a team's bay, then other rooms while the seats allow.
    void Assign() {
        const float area = unit_.rect.Width() * unit_.rect.Depth();
        const int need = std::clamp(static_cast<int>(std::lround(area / kPlaceArea)), 2, 40);
        int seats = 0;
        for (const Slot& slot : slots_) {
            seats += Seats(slot, slot.kind);
        }
        const auto turn = [&](Slot& slot, LabRoomKind kind) {
            const int after = seats - Seats(slot, slot.kind) + Seats(slot, kind);
            if (after < need) {
                return false;
            }
            seats = after;
            slot.kind = kind;
            return true;
        };
        // One room of a kind, off the windows if it can, by the core first.
        const auto one = [&](LabRoomKind kind, bool window) {
            Slot* best = nullptr;
            const auto score = [&](const Slot& slot) {
                return std::abs(((slot.a0 + slot.a1) * 0.5F) - coreA_) + (rows_[slot.row].window == window ? 0.0F : 1000.0F);
            };
            for (Slot& slot : slots_) {
                if (slot.kind == LabRoomKind::TeamBay && (best == nullptr || score(slot) < score(*best))) {
                    best = &slot;
                }
            }
            return best != nullptr && turn(*best, kind);
        };
        const std::size_t count = slots_.size();
        for (std::size_t rooms = 0; rooms < std::max<std::size_t>(1, count / 7); ++rooms) {
            one(LabRoomKind::MeetingRoom, rooms % 2 == 1);
        }
        if (count >= 3) {
            one(LabRoomKind::Pantry, false);
        }
        if (count >= 8 || (toilets_ && count >= 3)) {
            one(LabRoomKind::Toilets, false);
        }
        // Private offices, two of every three slots by the windows and one of
        // four elsewhere, another one on every floor.
        for (std::size_t index = 0; index < count; ++index) {
            Slot& slot = slots_[index];
            const std::size_t beat = index + variant_;
            if (slot.kind == LabRoomKind::TeamBay && (rows_[slot.row].window ? beat % 3 != 0 : beat % 4 == 0)) {
                turn(slot, LabRoomKind::Cabinet);
            }
        }
    }

    void AddRoom(const Row& row, float a0, float a1, LabRoomKind kind) {
        const int room = static_cast<int>(unit_.rooms.size());
        unit_.rooms.push_back({kind, At(a0, a1, row.b0, row.b1)});
        const float front = row.doorsLow ? row.b0 : row.b1;
        const float middle = (a0 + a1) * 0.5F;
        Door(middle, front, 0.0F, row.doorsLow ? -1.0F : 1.0F, room, row.hall);
        if (kind != LabRoomKind::TeamBay) {  // A bay is open to its corridor.
            WallAlong(a0, middle - (kDoor * 0.5F), front);
            WallAlong(middle - (kDoor * 0.5F), middle + (kDoor * 0.5F), front, true);
            WallAlong(middle + (kDoor * 0.5F), a1, front);
        }
        if (kind == LabRoomKind::Toilets) {
            // Cubicles along the back, the basins' side left free.
            const float back = row.doorsLow ? row.b1 : row.b0;
            const float cubicle = back + (row.doorsLow ? -1.5F : 1.5F);
            const int cubicles = static_cast<int>((a1 - a0 - 1.0F) / kCubicle);
            for (int index = 1; index <= cubicles; ++index) {
                WallAcross(a0 + (static_cast<float>(index) * kCubicle), std::min(back, cubicle), std::max(back, cubicle), 2.0F);
            }
        }
    }

    void Rooms() {
        for (std::size_t index = 0; index < slots_.size();) {
            const Slot& slot = slots_[index];
            const Row& row = rows_[slot.row];
            std::size_t end = index + 1;
            const auto follows = [&](std::size_t next) {
                return next < slots_.size() && slots_[next].row == slot.row && slots_[next].segment == slot.segment;
            };
            if (slot.kind == LabRoomKind::TeamBay) {
                while (end - index < 3 && follows(end) && slots_[end].kind == LabRoomKind::TeamBay) {
                    ++end;
                }
            }
            const float a1 = slots_[end - 1].a1;
            if (slot.kind == LabRoomKind::Cabinet && a1 - slot.a0 >= 4.0F) {
                const float middle = (slot.a0 + a1) * 0.5F;
                AddRoom(row, slot.a0, middle, slot.kind);
                WallAcross(middle, row.b0, row.b1);
                AddRoom(row, middle, a1, slot.kind);
            } else {
                AddRoom(row, slot.a0, a1, slot.kind);
            }
            // Its walls to the next room, and at the row's ends.
            const bool first = index == 0 || slots_[index - 1].row != slot.row || slots_[index - 1].segment != slot.segment;
            if (first && (slot.a0 > a0_ + 0.01F || endLow_)) {
                WallAcross(slot.a0, row.b0, row.b1);
            }
            if (follows(end) || a1 < a1_ - 0.01F || endHigh_) {
                WallAcross(a1, row.b0, row.b1);
            }
            index = end;
        }
    }

    // The rows' backs: where the block meets the way round it, and once
    // between two rows back to back.
    void Walls() {
        for (std::size_t index = 0; index < rows_.size(); ++index) {
            const Row& row = rows_[index];
            const float back = row.doorsLow ? row.b1 : row.b0;
            const bool outside = row.doorsLow ? (!bandHigh_ && back > b1_ - 0.01F) : (!bandLow_ && back < b0_ + 0.01F);
            const bool shared = index > 0 && !row.doorsLow && rows_[index - 1].doorsLow;
            if (outside || shared) {
                continue;
            }
            if (linked_ && back >= linkB0_ - 0.01F && back <= linkB1_ + 0.01F) {
                WallAlong(a0_, link0_, back);
                WallAlong(link1_, a1_, back);
            } else {
                WallAlong(a0_, a1_, back);
            }
        }
    }

    LabUnit& unit_;
    bool turned_;
    bool toilets_;
    std::size_t variant_;
    bool endLow_{};
    bool endHigh_{};
    bool bandLow_{};
    bool bandHigh_{};
    float a0_{};
    float a1_{};
    float b0_{};
    float b1_{};
    float coreA_{};
    float coreB_{};
    std::vector<Row> rows_;
    std::vector<LabRect> corridors_;  // Then the link, if any.
    std::vector<float> corridorB_;    // The corridors' middles.
    bool linked_{false};
    bool linkLow_{false};
    float link0_{};
    float link1_{};
    float linkB0_{};
    float linkB1_{};
    std::vector<Slot> slots_;
};

bool CutUnit(LabFloorPlan& plan, std::size_t index, std::uint8_t outer) {
    LabUnit& unit = plan.units[index];
    const bool toilets = std::ranges::none_of(plan.units, [&](const LabUnit& other) {
        return other.kind == LabSpace::Restroom ||
               (&other != &unit && std::ranges::any_of(other.rooms, [](const LabRoom& room) { return room.kind == LabRoomKind::Toilets; }));
    });
    const bool deep = unit.rect.Depth() > unit.rect.Width();
    const std::size_t variant = plan.floor + index;
    return Cut(unit, plan.core, outer, deep, toilets, variant).Run() || Cut(unit, plan.core, outer, !deep, toilets, variant).Run();
}

void OpenAgain(LabUnit& unit) {
    unit.rooms = {{LabRoomKind::Whole, {0.0F, unit.rect.Width(), 0.0F, unit.rect.Depth()}}};
    unit.walls.clear();
    unit.doors.clear();
    unit.block = {};
}

// The sides of a unit where `near` lies against it, an outside wall's inset between at most.
std::uint8_t SidesMeeting(const LabRect& r, const LabRect& near) {
    const bool alongZ = std::min(r.z1, near.z1) - std::max(r.z0, near.z0) > 0.1F;
    const bool alongX = std::min(r.x1, near.x1) - std::max(r.x0, near.x0) > 0.1F;
    std::uint8_t sides = 0;
    sides |= alongZ && std::abs(near.x1 - r.x0) < kOutside ? 1U : 0U;
    sides |= alongZ && std::abs(near.x0 - r.x1) < kOutside ? 2U : 0U;
    sides |= alongX && std::abs(near.z1 - r.z0) < kOutside ? 4U : 0U;
    sides |= alongX && std::abs(near.z0 - r.z1) < kOutside ? 8U : 0U;
    return sides;
}

struct Way {
    LabRect rect;
    std::size_t unit{};
    bool cut{};
    bool loose{};  // Joined to a zone beside it over an outside wall's inset too.
    bool reached{};
};

// The open floor round a unit's block; all of a unit without one.
void AddWays(const LabUnit& unit, std::size_t index, std::vector<Way>& ways) {
    const LabRect& r = unit.rect;
    if (unit.block.Width() <= 0.0F) {
        ways.push_back({r, index, false, true});
        return;
    }
    const std::array<LabRect, 4> sides{{{r.x0, unit.block.x0, r.z0, r.z1}, {unit.block.x1, r.x1, r.z0, r.z1},
                                        {r.x0, r.x1, r.z0, unit.block.z0}, {r.x0, r.x1, unit.block.z1, r.z1}}};
    for (std::size_t side = 0; side < sides.size(); ++side) {
        if (sides[side].Width() > 0.5F && sides[side].Depth() > 0.5F) {
            ways.push_back({sides[side], index, true, (unit.facade & (1U << side)) != 0});
        }
    }
}

// Two pieces of open floor a robot can step between, at most `gap` apart.
bool Meet(const LabRect& a, const LabRect& b, float gap) {
    const float x = std::min(a.x1, b.x1) - std::max(a.x0, b.x0);
    const float z = std::min(a.z1, b.z1) - std::max(a.z0, b.z0);
    return std::min(x, z) > -gap && std::max(x, z) >= 0.8F;
}

// Joins every way of every zone to the core: a zone that shuts another in is
// cut again with a way on that side, and opened again if that does not help.
void OpenUnreached(LabFloorPlan& plan) {
    constexpr float kTouch = 0.02F;
    std::vector<std::uint8_t> inner(plan.units.size(), 0);  // The outer sides given a way.
    for (bool again = true; again;) {
        again = false;
        std::vector<Way> floor;
        for (std::size_t unit = 0; unit < plan.units.size(); ++unit) {
            if (plan.units[unit].enclosure == LabEnclosure::Open) {
                AddWays(plan.units[unit], unit, floor);
            }
        }
        std::vector<Way> reached{{{plan.core.x0, plan.core.x1, plan.core.z1, plan.core.z1 + 1.0F}, plan.units.size()}};
        for (std::size_t next = 0; next < reached.size(); ++next) {
            const Way from = reached[next];
            for (Way& way : floor) {
                if (!way.reached && Meet(from.rect, way.rect, from.loose && way.loose ? kOutside : kTouch)) {
                    way.reached = true;
                    reached.push_back(way);
                }
            }
        }
        // First the zones the floor stops at - some of their ways reached, or
        // an open zone shut in behind them: those further back may be reached
        // once these are open.
        std::vector<char> stops(plan.units.size(), 0);
        std::vector<char> behind(plan.units.size(), 0);
        std::vector<std::uint8_t> shut(plan.units.size(), 0);
        for (const Way& way : floor) {
            if (way.reached) {
                continue;
            }
            for (const Way& other : floor) {
                if (!other.cut || !other.reached) {
                    continue;
                }
                if (other.unit == way.unit) {
                    stops[other.unit] = 1;
                } else if (!way.cut && Meet(plan.units[other.unit].rect, way.rect, kOutside)) {
                    stops[other.unit] = 1;
                    shut[other.unit] |= SidesMeeting(plan.units[other.unit].rect, way.rect);
                }
            }
            behind[way.unit] = static_cast<char>(way.cut);
        }
        const std::vector<char>& opened = std::ranges::count(stops, 1) > 0 ? stops : behind;
        for (std::size_t unit = 0; unit < plan.units.size(); ++unit) {
            if (opened[unit] == 0) {
                continue;
            }
            again = true;
            LabUnit& zone = plan.units[unit];
            const auto sides = static_cast<std::uint8_t>(shut[unit] & zone.facade & ~inner[unit]);
            OpenAgain(zone);
            if (sides != 0) {
                inner[unit] |= sides;
                CutUnit(plan, unit, static_cast<std::uint8_t>(zone.facade & ~inner[unit]));
            }
        }
    }
}

// A side mostly on an outside wall may still meet another zone for a part
// (a stepped floor): a wall there, so no room stands open to it.
void WallNeighbours(LabFloorPlan& plan) {
    for (LabUnit& unit : plan.units) {
        if (unit.block.Width() <= 0.0F) {
            continue;
        }
        const LabRect& r = unit.rect;
        const float half = kWall * 0.5F;
        for (const LabUnit& other : plan.units) {
            if (&other == &unit || other.enclosure != LabEnclosure::Open) {
                continue;
            }
            const LabRect& o = other.rect;
            const LabRect& block = unit.block;
            const float x0 = std::max(r.x0, o.x0) - r.x0;
            const float x1 = std::min(r.x1, o.x1) - r.x0;
            const float z0 = std::max(r.z0, o.z0) - r.z0;
            const float z1 = std::min(r.z1, o.z1) - r.z0;
            const auto across = [&](float x) { unit.walls.push_back({{x - half, x + half, z0, z1}}); };
            const auto along = [&](float z) { unit.walls.push_back({{x0, x1, z - half, z + half}}); };
            // Where the rooms stand against that side; a way kept there stays open.
            const std::uint8_t sides = SidesMeeting(r, o) & unit.facade;
            if ((sides & 1U) != 0 && block.x0 < r.x0 + half) {
                across(0.0F);
            }
            if ((sides & 2U) != 0 && block.x1 > r.x1 - half) {
                across(r.Width());
            }
            if ((sides & 4U) != 0 && block.z0 < r.z0 + half) {
                along(0.0F);
            }
            if ((sides & 8U) != 0 && block.z1 > r.z1 - half) {
                along(r.Depth());
            }
        }
    }
}

}  // namespace

void CutOffices(LabInterior& interior) {
    for (LabFloorPlan& plan : interior.floors) {
        if (plan.corridor || plan.core.Width() < 1.0F) {
            continue;
        }
        bool any = false;
        for (std::size_t index = 0; index < plan.units.size(); ++index) {
            const LabUnit& unit = plan.units[index];
            // The street side of a ground floor is the way in.
            if (unit.kind == LabSpace::Office && unit.enclosure == LabEnclosure::Open && (plan.floor != 0 || (unit.facade & 8U) == 0)) {
                any = CutUnit(plan, index, unit.facade) || any;
            }
        }
        if (any) {
            OpenUnreached(plan);
            WallNeighbours(plan);
        }
    }
}

}  // namespace mechapunk::offices
