// The open-plan interiors of the lab's workplaces and venues
// (LabInterior.hpp). A building's style says what it does: offices, a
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
#include <vector>

#include "BuildingKitInternal.hpp"
#include "LabInterior.hpp"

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
    const int risers = std::max(2, static_cast<int>(std::lround(p.floorHeight / 0.18F)));
    const float run = static_cast<float>(risers / 2) * 0.28F;
    return static_cast<int>(std::ceil(0.2F + run + 1.2F + 0.2F + (static_cast<float>(lifts) * 2.4F) + 0.1F));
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
        for (int type = 0; type < 4; ++type) {
            remaining_.at(static_cast<std::size_t>(type)) = p.demand.at(static_cast<std::size_t>(type));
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
        interior_.lifts = floors.size() > 8 ? 2U : 1U;
        Rect core{0, 0, 0, 0};
        if (floors.size() > 1) {
            core = PlaceCore(shared);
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
        // Machine floors hold the plant and no rooms.
        bool plant = false;
        for (int z = 0; z < p_.lotDepth && !plant; ++z) {
            for (int x = 0; x < p_.lotWidth && !plant; ++x) {
                const int index = plate.At(x, z);
                plant = index >= 0 && masses_[static_cast<std::size_t>(index)].ownFacade &&
                        masses_[static_cast<std::size_t>(index)].facade == FacadeKit::Louvres;
            }
        }
        if (homes_ && floor >= podium_ && !plant && core.x1 > core.x0) {
            plan.core = Inside(core, room);
            HomeFloor(core, room, plan);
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
        for (const Rect& zone : RectsWhere(p_.lotWidth, p_.lotDepth, [&](int x, int z) { return room(x, z) && !inBar(x, z); })) {
            LabUnit unit;
            unit.enclosure = LabEnclosure::Open;
            unit.facade = FacadeOf(zone, [&](int x, int z) { return room(x, z) || inBar(x, z); });
            unit.rect = Inset(zone, unit.facade);
            const bool street = (unit.facade & 8U) != 0 && unit.rect.z1 >= front - 0.01F;
            unit.kind = plant ? LabSpace::Plant : floor > 0 ? program_.upper : street ? program_.street : program_.ground;
            unit.main = street && floor == 0 && (plan.core.Width() <= 0.0F || (unit.rect.x0 < plan.core.x1 && unit.rect.x1 > plan.core.x0));
            Open(unit);
            plan.units.push_back(unit);
        }
        interior_.floors.push_back(plan);
    }

    // A floor of a tower of homes, the best of three layouts. A ring, where
    // the floor runs past the core on both sides: a corridor in front of the core and one behind
    // it, linked beside it, homes from each out to the windows, tenants'
    // homes beside the core too. Elsewhere one corridor past the core
    // (in front, or behind where that runs longer), homes on both sides.
    // Homes are cut on runs of the same depth by the homes' architect;
    // tiles no corridor reaches are shut store rooms.
    template <typename Room>
    void HomeFloor(const Rect& core, Room room, LabFloorPlan& plan) {
        // Tries each layout; keeps the one with the most homes, then the
        // most room in them.
        LabFloorPlan best;
        std::array<int, 4> bestLeft{};
        float bestScore = -1.0F;
        for (const Layout layout : {Layout::Ring, Layout::Front, Layout::Back}) {
            LabFloorPlan trial = plan;
            std::array<int, 4> left = remaining_;
            if (!HomeLayout(core, room, trial, layout, left)) {
                continue;
            }
            float score = 0.0F;
            for (const LabUnit& unit : trial.units) {
                const float area = unit.rect.Width() * unit.rect.Depth();
                score += IsHome(unit.kind) ? 1000.0F + area : -0.25F * area;
            }
            if (score > bestScore) {
                bestScore = score;
                best = trial;
                bestLeft = left;
            }
        }
        if (bestScore > -1.0F) {
            plan = best;
            remaining_ = bestLeft;
        }
    }

    enum class Layout : std::uint8_t { Ring, Front, Back };

    template <typename Room>
    bool HomeLayout(const Rect& core, Room room, LabFloorPlan& plan, Layout layout, std::array<int, 4>& remaining) {
        constexpr int kCorridor = 2;
        const auto band = [&](int z0) {
            const auto open = [&](int x) {
                for (int z = z0; z < z0 + kCorridor; ++z) {
                    if (!room(x, z)) {
                        return false;
                    }
                }
                return true;
            };
            for (int x = core.x0; x < core.x1; ++x) {
                if (!open(x)) {
                    return std::pair{0, 0};
                }
            }
            int x0 = core.x0;
            int x1 = core.x1;
            while (x0 > 0 && open(x0 - 1)) {
                --x0;
            }
            while (x1 < p_.lotWidth && open(x1)) {
                ++x1;
            }
            return std::pair{x0, x1};
        };
        std::vector<char> used(static_cast<std::size_t>(p_.lotWidth * p_.lotDepth), 0);
        const auto take = [&](const Rect& r) {
            for (int z = r.z0; z < r.z1; ++z) {
                for (int x = r.x0; x < r.x1; ++x) {
                    used[Cell(x, z)] = 1;
                }
            }
        };
        // Homes from a corridor at cz0 outward (dir -1: toward -z).
        const auto strips = [&](int cz0, int rx0, int rx1, int dir) {
            const int start = dir < 0 ? cz0 - 1 : cz0 + kCorridor;
            const auto depth = [&](int x) {
                int n = 0;
                while (room(x, start + (dir * n)) && used[Cell(x, start + (dir * n))] == 0) {
                    ++n;
                }
                return n;
            };
            for (int x = rx0; x < rx1;) {
                const int n = depth(x);
                int x1 = x + 1;
                while (x1 < rx1 && depth(x1) == n) {
                    ++x1;
                }
                if (n > 0) {
                    const Rect strip = dir < 0 ? Rect{x, x1, start + 1 - n, start + 1} : Rect{x, x1, start, start + n};
                    take(strip);
                    const std::uint8_t facade = FacadeOf(strip, room);
                    const LabRect rect = Inset(strip, facade);
                    // Homes need windows at the far end, away from the corridor.
                    const bool windows = (facade & (dir < 0 ? 4U : 8U)) != 0;
                    if (!windows || !CutHomes(p_, plan, rect, dir < 0, plan.floor == lastHomes_, remaining)) {
                        Lockers(rect, dir < 0, plan);
                    }
                }
                x = x1;
            }
        };
        take(core);
        const auto front = band(core.z1);
        const auto back = band(core.z0 - kCorridor);
        const auto length = [](std::pair<int, int> run) { return run.second - run.first; };
        const int width = core.x1 - core.x0;
        const bool ring = layout == Layout::Ring;
        if (ring && (length(front) < width + 8 || length(back) < width + 8 || core.x0 - 2 < front.first ||
                     core.x1 + 2 > front.second || core.x0 - 2 < back.first || core.x1 + 2 > back.second)) {
            return false;
        }
        const bool before = layout != Layout::Back;
        const auto [rx0, rx1] = before ? front : back;
        if (rx1 <= rx0) {
            return false;
        }
        const int cz0 = before ? core.z1 : core.z0 - kCorridor;
        const Rect corridor{rx0, rx1, cz0, cz0 + kCorridor};
        take(corridor);
        const LabRect inside = Inside(corridor, room);
        plan.corridor = true;
        plan.corridorZ0 = static_cast<float>(cz0);
        plan.corridorZ1 = static_cast<float>(cz0 + kCorridor);
        plan.corridorX0 = inside.x0;
        plan.corridorX1 = inside.x1;
        if (ring) {
            const Rect behind{back.first, back.second, core.z0 - kCorridor, core.z0};
            take(behind);
            plan.halls.push_back(Inside(behind, room));
            for (const Rect& link : {Rect{core.x0 - 2, core.x0, core.z0, core.z1}, Rect{core.x1, core.x1 + 2, core.z0, core.z1}}) {
                take(link);
                plan.halls.push_back(Inset(link, 0U));
            }
            strips(cz0, rx0, rx1, 1);
            strips(behind.z0, behind.x0, behind.x1, -1);
            // Beside the links, between the corridors: homes off the front one.
            strips(cz0, rx0, rx1, -1);
        } else {
            strips(cz0, rx0, rx1, -1);
            strips(cz0, rx0, rx1, 1);
        }
        // Whatever no corridor reaches: shut rooms.
        for (const Rect& rest : RectsWhere(p_.lotWidth, p_.lotDepth, [&](int x, int z) { return room(x, z) && used[Cell(x, z)] == 0; })) {
            if (rest.x1 - rest.x0 >= 2 && rest.z1 - rest.z0 >= 2) {
                Store(Inset(rest, FacadeOf(rest, room)), plan, false);
            }
        }
        return true;
    }

    // Tenants' store rooms off a corridor, about 6 m wide each.
    static void Lockers(const LabRect& rect, bool doorOnPlusZ, LabFloorPlan& plan) {
        const int count = std::max(1, static_cast<int>(std::lround(rect.Width() / 6.0F)));
        const float wide = rect.Width() / static_cast<float>(count);
        for (int i = 0; i < count; ++i) {
            LabRect part = rect;
            part.x0 = rect.x0 + (wide * static_cast<float>(i));
            part.x1 = part.x0 + wide;
            const std::size_t before = plan.units.size();
            Store(part, plan, rect.Depth() >= 1.5F);
            if (plan.units.size() > before) {
                plan.units.back().doorOnPlusZ = doorOnPlusZ;
            }
        }
    }

    // A store room: walled round; a tenants' one has a door onto the
    // corridor on its +z side, a shut one (a riser) none.
    static void Store(const LabRect& rect, LabFloorPlan& plan, bool door) {
        if (rect.Width() < 1.0F || rect.Depth() < 1.0F) {
            return;
        }
        LabUnit unit;
        unit.kind = LabSpace::Stock;
        unit.enclosure = LabEnclosure::Boxed;
        unit.rect = rect;
        unit.doorX = door ? (rect.x0 + rect.x1) * 0.5F : rect.x0 - 1.0F;
        unit.doorOnPlusZ = true;
        unit.windowsOnPlusZ = true;
        unit.rooms = {{LabRoomKind::Whole, {0.0F, rect.Width(), 0.0F, rect.Depth()}}};
        plan.units.push_back(unit);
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
                unit.rect = Inset(rect, 15U);
                Open(unit);
                if (unit.rect.Width() > 1.0F && unit.rect.Depth() > 1.0F) {
                    plan->units.push_back(unit);
                }
            };
            const LabSpace kind = HallOf(p_.style, first);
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
        return Inset(r, FacadeOf(r, keep));
    }

    // Which sides of a rectangle of tiles face no tile where `keep` holds
    // (most of the side): those stand on an outside wall.
    template <typename Keep>
    [[nodiscard]] static std::uint8_t FacadeOf(const Rect& r, Keep keep) {
        const auto outside = [&](int count, auto tile) {
            int out = 0;
            for (int i = 0; i < count; ++i) {
                out += keep(tile(i).first, tile(i).second) ? 0 : 1;
            }
            return out * 2 > count;
        };
        std::uint8_t sides = 0;
        const int w = r.x1 - r.x0;
        const int d = r.z1 - r.z0;
        sides |= outside(d, [&](int i) { return std::pair{r.x0 - 1, r.z0 + i}; }) ? 1U : 0U;
        sides |= outside(d, [&](int i) { return std::pair{r.x1, r.z0 + i}; }) ? 2U : 0U;
        sides |= outside(w, [&](int i) { return std::pair{r.x0 + i, r.z0 - 1}; }) ? 4U : 0U;
        sides |= outside(w, [&](int i) { return std::pair{r.x0 + i, r.z1}; }) ? 8U : 0U;
        return sides;
    }

    [[nodiscard]] LabRect Inset(const Rect& r, std::uint8_t sides) const {
        const float wall = p_.wallThickness;
        return {static_cast<float>(r.x0) + ((sides & 1U) != 0 ? wall : 0.0F), static_cast<float>(r.x1) - ((sides & 2U) != 0 ? wall : 0.0F),
                static_cast<float>(r.z0) + ((sides & 4U) != 0 ? wall : 0.0F), static_cast<float>(r.z1) - ((sides & 8U) != 0 ? wall : 0.0F)};
    }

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
    std::array<int, 4> remaining_{};
};

}  // namespace

LabInterior PlanWorkInterior(const KitParams& params) {
    LabInterior interior;
    WorkArchitect(params, interior).Plan();
    return interior;
}

}  // namespace mechapunk
