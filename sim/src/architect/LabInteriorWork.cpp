// The open-plan interiors of the lab's workplaces and venues
// (LabPlan.hpp). A building's style says what it does: offices, a
// sales floor, a police station's desks and cells, a hospital's wards. On
// every floor a bar through the middle of the part all floors share holds
// the core (so the stairs run straight up) and beside it the closed rooms
// the floor needs, as many as fit with open floor left round them; the
// rest of the floor is cut into open zones (a greedy merge of its tiles),
// furnished by what the building does. A hall (a shed, a factory, a
// warehouse, an auditorium, a stage) is one room the height of its mass:
// the largest rectangle of its tiles, the corners left over stock rooms.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <optional>
#include <vector>

#include "LabInteriorCivic.hpp"
#include "LabInteriorOffices.hpp"
#include "mechapunk/sim/architect/KitFloorplate.hpp"
#include "mechapunk/sim/architect/LabMall.hpp"
#include "mechapunk/sim/architect/LabPlan.hpp"
#include "mechapunk/sim/architect/LabTowerHomes.hpp"
#include "mechapunk/sim/architect/LabWorkGrid.hpp"

namespace mechapunk {
namespace {

using kit::Floorplate;
using kit::Rect;
using kit::RectsWhere;

// The bar's depth: the core and the closed rooms.
constexpr int kBarDepth = 5;
// Open floor kept between a closed room and an outside wall.
constexpr int kOpenAround = 3;

// What a building does with its floors: the open zones on the ground floor
// along the street and elsewhere, and above; the closed rooms of the bar.
struct Program {
    LabSpace street;
    LabSpace ground;
    LabSpace upper;
    std::vector<LabSpace> groundRooms;
    std::vector<LabSpace> upperRooms;
};

Program ProgramOf(LabStyle style) {
    using S = LabSpace;
    switch (style) {
        case LabStyle::OfficeTower:
        case LabStyle::Skyscraper:
            return {S::Lobby, S::Office, S::Office, {S::Restroom}, {S::Restroom, S::Meeting, S::Meeting, S::Meeting}};
        case LabStyle::Mall: return {S::Market, S::Market, S::Market, {S::Restroom, S::Stock}, {S::Restroom, S::Stock}};
        case LabStyle::MiniMarket: return {S::Market, S::Market, S::Stock, {}, {S::Restroom}};
        case LabStyle::PoliceStation:
            return {S::Lobby, S::Office, S::Office, {S::Cell, S::Cell, S::Restroom, S::Cell, S::Cell}, {S::Restroom, S::Meeting, S::Meeting}};
        case LabStyle::Hospital:
            return {S::Lobby, S::Ward, S::Ward, {S::Restroom, S::Treatment, S::Treatment, S::Treatment, S::Treatment},
                    {S::Restroom, S::Treatment, S::Treatment}};
        case LabStyle::CityHall:
            return {S::PublicHall, S::PublicHall, S::Office, {S::Restroom, S::Restroom}, {S::Restroom, S::Meeting, S::Meeting}};
        case LabStyle::Cinema:
        case LabStyle::Theater: return {S::Foyer, S::Foyer, S::Foyer, {S::Restroom}, {S::Restroom}};
        case LabStyle::PointTower:
        case LabStyle::TwinTowers:  // The podium under a tower of homes.
            return {S::Market, S::Foyer, S::Office, {S::Restroom}, {S::Restroom, S::Meeting}};
        default:  // The offices of sheds, warehouses and factories.
            return {S::Office, S::Office, S::Office, {S::Restroom}, {S::Restroom, S::Meeting}};
    }
}

// A hall's room: the first hall of a theater is its stage (the fly tower).
LabSpace HallOf(LabStyle style, bool first) {
    switch (style) {
        case LabStyle::Shed: return LabSpace::Workshop;
        case LabStyle::Factory: return LabSpace::Production;
        case LabStyle::Warehouse: return LabSpace::Racks;
        case LabStyle::Theater: return first ? LabSpace::Stage : LabSpace::Auditorium;
        case LabStyle::Cinema: return LabSpace::Cinema;
        default: return LabSpace::Stock;
    }
}

int WidthOf(LabSpace room) {
    switch (room) {
        case LabSpace::Cell: return 3;
        case LabSpace::Meeting: return 5;
        default: return 4;
    }
}

// Wide enough for the stair's two flights and landing and the lifts beside it.
int CoreWidth(const KitParams& p, std::uint32_t lifts) {
    const int risers = 2 * std::max(1, static_cast<int>(std::lround(p.floorHeight / 0.36F)));
    const float run = static_cast<float>(risers / 2) * 0.28F;
    return static_cast<int>(std::ceil(0.2F + 1.2F + run + 1.2F + 0.2F + (static_cast<float>(lifts) * 2.4F) + 0.1F));
}

// The largest rectangle of tiles where `keep` holds (heights of columns of
// kept tiles, row by row, and the widest bar under each).
template <typename Keep>
Rect LargestRect(int width, int depth, Keep keep) {
    std::vector<int> height(static_cast<std::size_t>(width), 0);
    Rect best{0, 0, 0, 0};
    int bestArea = 0;
    for (int z = 0; z < depth; ++z) {
        for (int x = 0; x < width; ++x) {
            height[static_cast<std::size_t>(x)] = keep(x, z) ? height[static_cast<std::size_t>(x)] + 1 : 0;
        }
        for (int x = 0; x < width; ++x) {
            const int h = height[static_cast<std::size_t>(x)];
            if (h == 0) {
                continue;
            }
            int x0 = x;
            int x1 = x + 1;
            while (x0 > 0 && height[static_cast<std::size_t>(x0 - 1)] >= h) {
                --x0;
            }
            while (x1 < width && height[static_cast<std::size_t>(x1)] >= h) {
                ++x1;
            }
            if ((x1 - x0) * h > bestArea) {
                bestArea = (x1 - x0) * h;
                best = {x0, x1, z + 1 - h, z + 1};
            }
        }
    }
    return best;
}

class WorkArchitect {
public:
    WorkArchitect(const KitParams& p, LabInterior& interior)
        : p_(p), interior_(interior), masses_(MassingOf(p)), program_(ProgramOf(p.style)),
          homes_(p.style == LabStyle::PointTower || p.style == LabStyle::TwinTowers) {
        for (const Mass& mass : masses_) {
            top_ = std::max(top_, mass.endFloor);
        }
        // A tower of homes stands on a podium, the first mass.
        podium_ = homes_ && !masses_.empty() ? masses_.front().endFloor : 0U;
        if (homes_) {
            tower_.emplace(p, kBarDepth);
        }
        if (p.style == LabStyle::Mall) {
            mall_.emplace(p, masses_);
        }
    }

    void Plan() {
        // The floors with rooms, and the tiles every one of them has.
        std::vector<std::uint32_t> floors;
        std::vector<char> shared(static_cast<std::size_t>(p_.lotWidth * p_.lotDepth), 1);
        for (std::uint32_t floor = 0; floor < top_; ++floor) {
            const Floorplate plate(masses_, p_.lotWidth, p_.lotDepth, floor);
            std::vector<char> rooms(shared.size(), 0);
            bool any = false;
            for (int z = 0; z < p_.lotDepth; ++z) {
                for (int x = 0; x < p_.lotWidth; ++x) {
                    rooms[Cell(x, z)] = static_cast<char>(RoomTile(plate, floor, x, z));
                    any = any || rooms[Cell(x, z)] != 0;
                }
            }
            if (any) {
                floors.push_back(floor);
                for (std::size_t cell = 0; cell < shared.size(); ++cell) {
                    shared[cell] = static_cast<char>(shared[cell] != 0 && rooms[cell] != 0);
                }
            }
        }
        if (p_.style == LabStyle::CityHall) {
            civic::KeepCoreBehindTheStair(p_, shared);
        }
        interior_.lifts = floors.size() > 8 ? 2U : 1U;
        Rect core{0, 0, 0, 0};
        if (floors.size() > 1) {
            core = PlaceCore(shared);
            if (mall_) {
                // Behind the street, where the floors' crowds meet it.
                const Rect behind = mall_->Core(shared, CoreWidth(p_, interior_.lifts), kBarDepth);
                core = behind.x1 > behind.x0 ? behind : core;
            }
            // A slim tower too narrow for a core of two lifts takes one
            // (task Z, step Z2), so it still gets its homes.
            // REQ-175
            if (homes_ && core.x1 <= core.x0 && interior_.lifts > 1) {
                interior_.lifts = 1;
                core = PlaceCore(shared);
            }
            if (homes_ && core.x1 > core.x0) {
                core = TowerCore(shared, floors, core);
            }
        }
        for (const std::uint32_t floor : floors) {
            lastHomes_ = homes_ && floor >= podium_ ? floor : lastHomes_;
        }
        for (const std::uint32_t floor : floors) {
            Floor(floor, core);
        }
        Halls();
    }

private:
    [[nodiscard]] std::size_t Cell(int x, int z) const { return static_cast<std::size_t>((z * p_.lotWidth) + x); }

    // A tile of a floor with rooms: a block's, or a glass lobby's on its
    // first floor (above it the lobby is open to its roof).
    [[nodiscard]] bool RoomTile(const Floorplate& plate, std::uint32_t floor, int x, int z) const {
        const int index = plate.At(x, z);
        if (index < 0) {
            return false;
        }
        const Mass& mass = masses_[static_cast<std::size_t>(index)];
        return mass.kind == MassKind::Block || (mass.kind == MassKind::Glass && floor == mass.firstFloor);
    }

    // The core, kBarDepth deep, as near the middle of the shared tiles as it
    // fits; none when it fits nowhere.
    [[nodiscard]] Rect PlaceCore(const std::vector<char>& shared) const {
        Rect bounds{p_.lotWidth, 0, p_.lotDepth, 0};
        for (int z = 0; z < p_.lotDepth; ++z) {
            for (int x = 0; x < p_.lotWidth; ++x) {
                if (shared[Cell(x, z)] != 0) {
                    bounds = {std::min(bounds.x0, x), std::max(bounds.x1, x + 1), std::min(bounds.z0, z), std::max(bounds.z1, z + 1)};
                }
            }
        }
        const int width = CoreWidth(p_, interior_.lifts);
        const int cx = ((bounds.x0 + bounds.x1) / 2) - (width / 2);
        const int cz = ((bounds.z0 + bounds.z1) / 2) - (kBarDepth / 2);
        const auto fits = [&](int x0, int z0) {
            for (int z = z0; z < z0 + kBarDepth; ++z) {
                for (int x = x0; x < x0 + width; ++x) {
                    if (x < 0 || z < 0 || x >= p_.lotWidth || z >= p_.lotDepth || shared[Cell(x, z)] == 0) {
                        return false;
                    }
                }
            }
            return true;
        };
        for (int ring = 0; ring < std::max(p_.lotWidth, p_.lotDepth); ++ring) {
            for (int dz = -ring; dz <= ring; ++dz) {
                for (int dx = -ring; dx <= ring; ++dx) {
                    if (std::max(std::abs(dx), std::abs(dz)) == ring && fits(cx + dx, cz + dz)) {
                        return {cx + dx, cx + dx + width, cz + dz, cz + dz + kBarDepth};
                    }
                }
            }
        }
        return {0, 0, 0, 0};
    }

    void Floor(std::uint32_t floor, const Rect& core) {
        const Floorplate plate(masses_, p_.lotWidth, p_.lotDepth, floor);
        const auto room = [&](int x, int z) { return RoomTile(plate, floor, x, z); };
        LabFloorPlan plan;
        plan.floor = floor;
        plan.inside = Bounds(room);
        const bool plant = PlantFloor(plate);
        if (homes_ && floor >= podium_ && !plant && core.x1 > core.x0) {
            plan.core = Inside(core, room);
            std::vector<char> mask(static_cast<std::size_t>(p_.lotWidth * p_.lotDepth), 0);
            for (int z = 0; z < p_.lotDepth; ++z) {
                for (int x = 0; x < p_.lotWidth; ++x) {
                    mask[Cell(x, z)] = room(x, z) ? 1 : 0;
                }
            }
            tower_->Floor(core, mask, plan, floor == lastHomes_);
            interior_.floors.push_back(plan);
            return;
        }
        if (mall_ && !plant) {
            plan.core = core.x1 > core.x0 ? Inside(core, room) : LabRect{};
            mall_->Floor(floor, core, plan);
            interior_.floors.push_back(plan);
            return;
        }
        std::vector<Rect> bar;
        if (core.x1 > core.x0) {
            plan.core = Inside(core, room);
            bar.push_back(core);
            if (!plant) {
                Rooms(floor, core, room, plan, bar);
            }
        }
        const auto inBar = [&](int x, int z) {
            return std::ranges::any_of(bar, [&](const Rect& r) { return x >= r.x0 && x < r.x1 && z >= r.z0 && z < r.z1; });
        };
        const float front = plan.inside.z1;
        const bool civic = p_.style == LabStyle::CityHall;
        std::vector<Rect> zones;
        for (const Rect& part : civic ? civic::Regions(p_, core) : std::vector<Rect>{{0, p_.lotWidth, 0, p_.lotDepth}}) {
            const auto cut = RectsWhere(p_.lotWidth, p_.lotDepth, [&](int x, int z) {
                return x >= part.x0 && x < part.x1 && z >= part.z0 && z < part.z1 && room(x, z) && !inBar(x, z);
            });
            zones.insert(zones.end(), cut.begin(), cut.end());
        }
        for (const Rect& zone : zones) {
            LabUnit unit;
            unit.enclosure = LabEnclosure::Open;
            unit.facade = FacadeOf(zone, [&](int x, int z) { return room(x, z) || inBar(x, z); });
            unit.rect = Inset(zone, unit.facade);
            const bool street = (unit.facade & 8U) != 0 && unit.rect.z1 >= front - 0.01F;
            unit.kind = plant ? LabSpace::Plant : floor > 0 ? program_.upper : street ? program_.street : program_.ground;
            unit.kind = civic && !plant ? civic::SpaceOf(p_, floor, zone) : unit.kind;
            unit.main = !civic && street && floor == 0 && (plan.core.Width() <= 0.0F || (unit.rect.x0 < plan.core.x1 && unit.rect.x1 > plan.core.x0));
            Open(unit);
            plan.units.push_back(unit);
        }
        interior_.floors.push_back(plan);
    }

    // A tower's core: where its floors of homes lay out best.
    // REQ-173
    Rect TowerCore(const std::vector<char>& shared, const std::vector<std::uint32_t>& floors, Rect core) {
        std::map<std::vector<char>, int> shapes;
        for (const std::uint32_t floor : floors) {
            const Floorplate plate(masses_, p_.lotWidth, p_.lotDepth, floor);
            if (floor < podium_ || PlantFloor(plate)) {
                continue;
            }
            std::vector<char> mask(shared.size(), 0);
            for (int z = 0; z < p_.lotDepth; ++z) {
                for (int x = 0; x < p_.lotWidth; ++x) {
                    mask[Cell(x, z)] = RoomTile(plate, floor, x, z) ? 1 : 0;
                }
            }
            ++shapes[mask];
        }
        // Off the street wall, so there is a way from the stairs to the front
        // door; at it only where the core fits nowhere else.
        // REQ-113
        constexpr int kBeforeTheDoor = 2;
        std::vector<char> back = shared;
        const Floorplate ground(masses_, p_.lotWidth, p_.lotDepth, 0);
        for (int x = 0; x < p_.lotWidth; ++x) {
            int line = p_.lotDepth;
            while (line > 0 && !RoomTile(ground, 0, x, line - 1)) {
                --line;
            }
            for (int z = std::max(0, line - kBeforeTheDoor); z < p_.lotDepth; ++z) {
                back[Cell(x, z)] = 0;
            }
        }
        const Rect behind = PlaceCore(back);
        return behind.x1 > behind.x0 ? tower_->Core(back, shapes, behind) : tower_->Core(shared, shapes, core);
    }

    // A machine floor: it holds the plant and no rooms.
    [[nodiscard]] bool PlantFloor(const Floorplate& plate) const {
        for (int z = 0; z < p_.lotDepth; ++z) {
            for (int x = 0; x < p_.lotWidth; ++x) {
                const int index = plate.At(x, z);
                if (index >= 0 && masses_[static_cast<std::size_t>(index)].ownFacade &&
                    masses_[static_cast<std::size_t>(index)].facade == FacadeKit::Louvres) {
                    return true;
                }
            }
        }
        return false;
    }

    // The closed rooms of a floor beside the core, east and west in turn,
    // each with open floor round it.
    template <typename Room>
    void Rooms(std::uint32_t floor, const Rect& core, Room room, LabFloorPlan& plan, std::vector<Rect>& bar) const {
        const auto clear = [&](int x0, int x1) {
            for (int z = core.z0 - kOpenAround; z < core.z1 + kOpenAround; ++z) {
                for (int x = x0 - kOpenAround; x < x1 + kOpenAround; ++x) {
                    if (!room(x, z)) {
                        return false;
                    }
                }
            }
            return true;
        };
        int east = core.x1;
        int west = core.x0;
        bool toEast = true;
        for (const LabSpace kind : floor == 0 ? program_.groundRooms : program_.upperRooms) {
            const int width = WidthOf(kind);
            for (int attempt = 0; attempt < 2; ++attempt, toEast = !toEast) {
                const int x0 = toEast ? east : west - width;
                if (!clear(x0, x0 + width)) {
                    continue;
                }
                const Rect rect{x0, x0 + width, core.z0, core.z1};
                (toEast ? east : west) = toEast ? east + width : west - width;
                bar.push_back(rect);
                LabUnit unit;
                unit.kind = kind;
                unit.enclosure = LabEnclosure::Boxed;
                unit.rect = {static_cast<float>(rect.x0), static_cast<float>(rect.x1), static_cast<float>(rect.z0), static_cast<float>(rect.z1)};
                // Doors on the street side of the bar, at the end nearer the core.
                unit.doorOnPlusZ = true;
                unit.windowsOnPlusZ = true;
                unit.doorX = toEast ? unit.rect.x0 + 0.8F : unit.rect.x1 - 0.8F;
                if (!LayOutHome(kind, unit.rect.Width(), unit.rect.Depth(), unit)) {
                    unit.rooms = {{LabRoomKind::Whole, {0.0F, unit.rect.Width(), 0.0F, unit.rect.Depth()}}};
                }
                plan.units.push_back(unit);
                toEast = !toEast;
                break;
            }
        }
    }

    // Every hall: its largest rectangle the hall's room, the rest stock rooms.
    void Halls() {
        bool first = true;
        for (std::size_t index = 0; index < masses_.size(); ++index) {
            const Mass& mass = masses_[index];
            if (mass.kind != MassKind::Hall) {
                continue;
            }
            const Floorplate plate(masses_, p_.lotWidth, p_.lotDepth, mass.firstFloor);
            const auto mine = [&](int x, int z) { return plate.At(x, z) == static_cast<int>(index); };
            const Rect main = LargestRect(p_.lotWidth, p_.lotDepth, mine);
            if (main.x1 <= main.x0) {
                continue;
            }
            LabFloorPlan* plan = PlanOf(mass.firstFloor);
            const float height = (static_cast<float>(mass.endFloor - mass.firstFloor) * p_.floorHeight) - p_.slabThickness;
            const auto add = [&](const Rect& rect, LabSpace kind) {
                LabUnit unit;
                unit.kind = kind;
                unit.enclosure = LabEnclosure::Open;
                unit.height = height;
                unit.facade = p_.style == LabStyle::CityHall ? FacadeOf(rect, [&](int x, int z) { return plate.At(x, z) >= 0; }) : std::uint8_t{};
                unit.rect = Inset(rect, p_.style == LabStyle::CityHall ? unit.facade : std::uint8_t{15U});
                Open(unit);
                if (unit.rect.Width() > 1.0F && unit.rect.Depth() > 1.0F) {
                    plan->units.push_back(unit);
                }
            };
            const LabSpace kind = p_.style == LabStyle::CityHall ? civic::HallOf(p_, mass) : HallOf(p_.style, first);
            if (kind == LabSpace::Cinema) {
                Screens(main, height, *plan);
            } else {
                add(main, kind);
            }
            const auto rest = [&](int x, int z) {
                return mine(x, z) && !(x >= main.x0 && x < main.x1 && z >= main.z0 && z < main.z1);
            };
            for (const Rect& corner : RectsWhere(p_.lotWidth, p_.lotDepth, rest)) {
                add(corner, LabSpace::Stock);
            }
            first = false;
        }
    }

    // A multiplex: the hall cut into screens about 20 m wide, walls between
    // them up to the roof.
    void Screens(const Rect& hall, float height, LabFloorPlan& plan) const {
        const LabRect inside = Inset(hall, 15U);
        const int screens = std::max(1, static_cast<int>(std::lround(inside.Width() / 20.0F)));
        const float wide = inside.Width() / static_cast<float>(screens);
        for (int index = 0; index < screens; ++index) {
            LabUnit unit;
            unit.kind = LabSpace::Cinema;
            unit.enclosure = LabEnclosure::Open;
            unit.height = height;
            unit.rect = {inside.x0 + (static_cast<float>(index) * wide), inside.x0 + (static_cast<float>(index + 1) * wide), inside.z0, inside.z1};
            Open(unit);
            if (index + 1 < screens) {
                unit.walls.push_back({{wide - 0.2F, wide, 0.0F, unit.rect.Depth()}, false, height});
            }
            plan.units.push_back(unit);
        }
    }

    LabFloorPlan* PlanOf(std::uint32_t floor) {
        for (LabFloorPlan& plan : interior_.floors) {
            if (plan.floor == floor) {
                return &plan;
            }
        }
        LabFloorPlan plan;
        plan.floor = floor;
        plan.inside = {0.0F, static_cast<float>(p_.lotWidth), 0.0F, static_cast<float>(p_.lotDepth)};
        interior_.floors.push_back(plan);
        std::ranges::sort(interior_.floors, {}, &LabFloorPlan::floor);
        return PlanOf(floor);
    }

    template <typename Keep>
    [[nodiscard]] LabRect Bounds(Keep keep) const {
        Rect r{p_.lotWidth, 0, p_.lotDepth, 0};
        for (int z = 0; z < p_.lotDepth; ++z) {
            for (int x = 0; x < p_.lotWidth; ++x) {
                if (keep(x, z)) {
                    r = {std::min(r.x0, x), std::max(r.x1, x + 1), std::min(r.z0, z), std::max(r.z1, z + 1)};
                }
            }
        }
        return Inset(r, 15U);
    }

    // The core inside the outside walls where it meets them.
    template <typename Keep>
    [[nodiscard]] LabRect Inside(const Rect& r, Keep keep) const {
        return workgrid::Inside(r, keep, p_.wallThickness);
    }
    template <typename Keep>
    [[nodiscard]] static std::uint8_t FacadeOf(const Rect& r, Keep keep) {
        return workgrid::FacadeOf(r, keep);
    }
    [[nodiscard]] LabRect Inset(const Rect& r, std::uint8_t sides) const { return workgrid::Inset(r, sides, p_.wallThickness); }

    // An open zone: one room, its frame the lot's (no door to keep clear).
    static void Open(LabUnit& unit) {
        unit.doorX = unit.rect.x0;
        unit.doorOnPlusZ = false;
        unit.windowsOnPlusZ = true;
        unit.rooms = {{LabRoomKind::Whole, {0.0F, unit.rect.Width(), 0.0F, unit.rect.Depth()}}};
    }

    const KitParams& p_;
    LabInterior& interior_;
    std::vector<Mass> masses_;
    Program program_;
    bool homes_;
    std::uint32_t top_{};
    std::uint32_t podium_{};
    std::uint32_t lastHomes_{};
    std::optional<TowerHomes> tower_;  // A tower of homes' floors above the podium.
    std::optional<MallFloors> mall_;   // A shopping centre's floors.
};

}  // namespace

LabInterior PlanWorkInterior(const KitParams& params) {
    LabInterior interior;
    WorkArchitect(params, interior).Plan();
    if (params.style == LabStyle::CityHall) {
        civic::WallRooms(params, interior);
    }
    offices::CutOffices(interior);
    return interior;
}

}  // namespace mechapunk
