// Where the rooms of a lab home go (LabPlan.hpp): the core, the
// corridor, a dorm's shared rooms, shops and lobby, and the homes the
// demand asks for, cut strip by strip as a bounded knapsack.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

#include "mechapunk/sim/architect/KitFloorplate.hpp"
#include "mechapunk/sim/architect/KitPlan.hpp"
#include "mechapunk/sim/architect/LabPlan.hpp"

namespace mechapunk {
namespace {

using kit::Floorplate;
using kit::Hash;

constexpr float kCorridorHalf = 0.8F;
constexpr int kHomeTypes = 4;
// The most a home grows past its least size before the bays left go to
// another home.
constexpr int kGrowth = 2;
// Showers a dorm's shower room holds a bay.
constexpr int kShowersPerBay = 3;
// The core's dog-leg stair: the height of a step's rise at most, the
// depth of its tread, and the landing it turns on.
constexpr float kRiser = 0.18F;
constexpr float kTread = 0.28F;
constexpr float kLanding = 1.2F;

// The tiles a floor stands on, as one rectangle (the home styles' floors
// are rectangles); none when the floor is empty.
bool FloorRect(const std::vector<Mass>& masses, const KitParams& p, std::uint32_t floor, LabRect& rect) {
    const Floorplate plate(masses, p.lotWidth, p.lotDepth, floor);
    bool any = false;
    for (int z = 0; z < p.lotDepth; ++z) {
        for (int x = 0; x < p.lotWidth; ++x) {
            if (plate.At(x, z) < 0) {
                continue;
            }
            const auto fx = static_cast<float>(x);
            const auto fz = static_cast<float>(z);
            if (!any) {
                rect = {fx, fx + 1.0F, fz, fz + 1.0F};
                any = true;
            }
            rect.x0 = std::min(rect.x0, fx);
            rect.x1 = std::max(rect.x1, fx + 1.0F);
            rect.z0 = std::min(rect.z0, fz);
            rect.z1 = std::max(rect.z1, fz + 1.0F);
        }
    }
    return any;
}

// Shops: two bays each, the bays left over spread from the middle.
std::vector<int> ShopSizes(int count) {
    if (count <= 0) {
        return {};
    }
    std::vector<int> sizes(static_cast<std::size_t>(std::max(1, count / 2)), 2);
    sizes.front() += count - (2 * static_cast<int>(sizes.size()));
    return sizes;
}

// A run of bays between the corridor (or the walkway) and the outside wall.
struct Strip {
    int from;
    int to;
    float z0;
    float z1;
    bool doorOnPlusZ;
    bool windowsOnPlusZ;
};

struct Home {
    LabSpace kind;
    int bays;
};

class Architect {
public:
    Architect(const KitParams& p, LabFloorPlan& plan, float bayWidth, bool top)
        : p_(p), plan_(plan), bayWidth_(bayWidth), top_(top) {}

    // The homes of a strip: as many still-wanted homes as fit (a bounded
    // knapsack over the bays, each wanted home worth one), the bays left
    // making them bigger or, past that, more homes of the most wanted type.
    std::vector<Home> Homes(const Strip& strip, std::array<int, kHomeTypes>& remaining) const {
        const int n = strip.to - strip.from;
        const float depth = strip.z1 - strip.z0;
        std::array<int, kHomeTypes> least{};
        for (int type = 0; type < kHomeTypes; ++type) {
            least[type] = 0;
            for (int bays = 1; bays <= n; ++bays) {
                LabUnit probe;
                if (LayOutHome(HomeType(type), (static_cast<float>(bays) * bayWidth_) - 0.35F, depth, probe)) {
                    least[type] = bays;
                    break;
                }
            }
        }
        // The items: one for each home of a type still wanted that could fit.
        struct Item {
            int type;
            int bays;
            float value;
        };
        std::vector<Item> items;
        for (int type = 0; type < kHomeTypes; ++type) {
            if (least[type] == 0) {
                continue;
            }
            const int copies = std::min(remaining[type], n / least[type]);
            // Worth one; a little more for a bigger one (fewer bays wasted),
            // and on the top floor big flats are worth more.
            const float value = 1.0F + (0.01F * static_cast<float>(least[type])) + (top_ && type >= 2 ? 0.5F : 0.0F);
            for (int copy = 0; copy < copies; ++copy) {
                items.push_back({type, least[type], value});
            }
        }
        // 0/1 knapsack: best[i] the most value with exactly i bays used.
        constexpr float kNone = -1.0F;
        std::vector<float> best(static_cast<std::size_t>(n + 1), kNone);
        best[0] = 0.0F;
        std::vector<std::vector<char>> took(items.size(), std::vector<char>(static_cast<std::size_t>(n + 1), 0));
        for (std::size_t item = 0; item < items.size(); ++item) {
            const int bays = items[item].bays;
            for (int used = n; used >= bays; --used) {
                const float before = best[static_cast<std::size_t>(used - bays)];
                if (before >= 0.0F && before + items[item].value > best[static_cast<std::size_t>(used)] + 1e-4F) {
                    best[static_cast<std::size_t>(used)] = before + items[item].value;
                    took[item][static_cast<std::size_t>(used)] = 1;
                }
            }
        }
        int used = 0;
        for (int bays = 0; bays <= n; ++bays) {
            if (best[static_cast<std::size_t>(bays)] >= best[static_cast<std::size_t>(used)] - 1e-4F) {
                used = bays;
            }
        }
        std::vector<Home> homes;
        for (int item = static_cast<int>(items.size()) - 1, at = used; item >= 0 && at > 0; --item) {
            if (took[static_cast<std::size_t>(item)][static_cast<std::size_t>(at)] != 0) {
                homes.push_back({HomeType(items[static_cast<std::size_t>(item)].type), items[static_cast<std::size_t>(item)].bays});
                at -= items[static_cast<std::size_t>(item)].bays;
            }
        }
        for (const Home& home : homes) {
            remaining[static_cast<int>(home.kind) - static_cast<int>(LabSpace::Studio)] -= 1;
        }
        int left = n - used;
        // Past what growing the homes takes: more homes of the most wanted
        // type that fits (the demand is met here).
        int fallback = -1;
        for (int type = 0; type < kHomeTypes; ++type) {
            if (least[type] > 0 && (fallback < 0 || p_.demand.at(static_cast<std::size_t>(type)) >
                                                       p_.demand.at(static_cast<std::size_t>(fallback)))) {
                fallback = type;
            }
        }
        while (fallback >= 0 && left >= least[fallback]) {
            homes.push_back({HomeType(fallback), least[fallback]});
            left -= least[fallback];
        }
        if (homes.empty()) {
            // Too small for any home's rooms: one studio of what there is.
            homes.push_back({LabSpace::Studio, n});
            left = 0;
        }
        // The bays left make homes bigger, the biggest first; a home grown
        // wide enough for another bedroom gets it, so no room is stretched
        // long.
        std::ranges::sort(homes, [](const Home& a, const Home& b) { return a.bays > b.bays; });
        for (std::size_t index = 0; left > 0; index = (index + 1) % homes.size(), --left) {
            homes[index].bays += 1;
        }
        for (Home& home : homes) {
            // Only a home that grew: one cut at its least stays what was wanted.
            if (home.bays <= least[static_cast<int>(home.kind) - static_cast<int>(LabSpace::Studio)]) {
                continue;
            }
            for (int type = kHomeTypes - 1; type >= 0; --type) {
                if (least[type] > 0 && least[type] <= home.bays) {
                    home.kind = std::max(home.kind, HomeType(type));
                    break;
                }
            }
        }
        return homes;
    }

    // Puts units of `sizes` along the strip, the biggest on its corners.
    void Place(const Strip& strip, std::vector<Home> homes) {
        std::ranges::sort(homes, [](const Home& a, const Home& b) { return a.bays > b.bays; });
        const bool cornerFirst = strip.from == 0;
        const bool cornerLast = strip.to == Bays();
        std::vector<Home> order;
        if (cornerFirst && cornerLast) {
            // The biggest at both ends, the smallest in the middle.
            std::vector<Home> tail;
            for (std::size_t index = 0; index < homes.size(); ++index) {
                (index % 2 == 0 ? order : tail).push_back(homes[index]);
            }
            order.insert(order.end(), tail.rbegin(), tail.rend());
        } else {
            order = homes;
            if (cornerLast) {
                std::ranges::reverse(order);
            }
        }
        int line = strip.from;
        for (const Home& home : order) {
            Add(strip, line, line + home.bays, home.kind);
            line += home.bays;
        }
    }

    // Makes the first homes of the floor shops, as many as `count`: for a
    // gallery, whose ground floor has none. REQ-333
    void OpenShops(std::uint32_t count) {
        for (LabUnit& unit : plan_.units) {
            if (count > 0 && IsHome(unit.kind)) {
                unit.kind = LabSpace::Shop;
                unit.doorX = (unit.rect.x0 + unit.rect.x1) * 0.5F;
                unit.rooms = {{LabRoomKind::Whole, {0.0F, unit.rect.Width(), 0.0F, unit.rect.Depth()}}};
                unit.walls.clear();
                --count;
            }
        }
    }

    void Add(const Strip& strip, int from, int to, LabSpace kind) {
        LabUnit unit;
        unit.kind = kind;
        unit.rect = {At(from), At(to), strip.z0, strip.z1};
        unit.bays = static_cast<std::uint32_t>(to - from);
        unit.doorOnPlusZ = strip.doorOnPlusZ;
        unit.windowsOnPlusZ = strip.windowsOnPlusZ;
        // Shops and the lobby open in the middle; homes at the end nearer the core.
        const float middle = (unit.rect.x0 + unit.rect.x1) * 0.5F;
        const float coreMiddle = (plan_.core.x0 + plan_.core.x1) * 0.5F;
        const bool centred = IsShop(kind) || kind == LabSpace::Lobby;
        unit.doorX = centred ? middle : middle < coreMiddle ? unit.rect.x1 - 0.8F : unit.rect.x0 + 0.8F;
        const bool laidOut = (IsHome(kind) && kind != LabSpace::DormRoom) || kind == LabSpace::ShowerRoom;
        if (!laidOut || !LayOutHome(kind, unit.rect.Width(), unit.rect.Depth(), unit)) {
            unit.rooms = {{LabRoomKind::Whole, {0.0F, unit.rect.Width(), 0.0F, unit.rect.Depth()}}};
            unit.walls.clear();
        }
        plan_.units.push_back(unit);
    }

    [[nodiscard]] int Bays() const { return static_cast<int>(plan_.bayLines.size()) - 1; }
    [[nodiscard]] float At(int line) const {
        if (line == 0) {
            return plan_.inside.x0;
        }
        if (line == Bays()) {
            return plan_.inside.x1;
        }
        return plan_.bayLines.at(static_cast<std::size_t>(line));
    }

private:
    const KitParams& p_;
    LabFloorPlan& plan_;
    float bayWidth_;
    bool top_;
};

// A dorm floor: rooms of a bay each, and beside the core as many shower
// rooms and shared kitchens as its residents need.
void DormFloor(const KitParams& p, Architect& architect, const std::vector<Strip>& strips, int core0, int core1) {
    int bays = 0;
    for (const Strip& strip : strips) {
        bays += strip.to - strip.from;
    }
    const auto need = [&](int rooms) {
        const int showers = (rooms + static_cast<int>(std::max(1U, p.dormPerShower)) - 1) / static_cast<int>(std::max(1U, p.dormPerShower));
        const int kitchens = (rooms + static_cast<int>(std::max(1U, p.dormPerKitchen)) - 1) / static_cast<int>(std::max(1U, p.dormPerKitchen));
        return std::pair{(showers + kShowersPerBay - 1) / kShowersPerBay, kitchens};
    };
    int shared = 0;
    for (int round = 0; round < 8; ++round) {
        const auto [showerBays, kitchenBays] = need(bays - shared);
        if (showerBays + kitchenBays == shared) {
            break;
        }
        shared = std::min(bays - 1, showerBays + kitchenBays);
    }
    const auto [showerBays, kitchenBays] = need(bays - shared);
    // Bays nearest the core first, left and right in turn, back strips first.
    struct Slot {
        std::size_t strip;
        int bay;
        int distance;
    };
    std::vector<Slot> slots;
    for (std::size_t index = 0; index < strips.size(); ++index) {
        const Strip& strip = strips[index];
        for (int bay = strip.from; bay < strip.to; ++bay) {
            const int distance = bay < core0 ? core0 - 1 - bay : bay >= core1 ? bay - core1 : 0;
            slots.push_back({index, bay, (distance * 2) + (strip.doorOnPlusZ ? 0 : 1000) + (bay < core0 ? 0 : 1)});
        }
    }
    std::ranges::sort(slots, {}, &Slot::distance);
    std::vector<std::vector<LabSpace>> kinds(strips.size());
    for (std::size_t index = 0; index < strips.size(); ++index) {
        kinds[index].assign(static_cast<std::size_t>(strips[index].to - strips[index].from), LabSpace::DormRoom);
    }
    for (int index = 0; index < showerBays + kitchenBays && index < static_cast<int>(slots.size()); ++index) {
        const Slot& slot = slots[static_cast<std::size_t>(index)];
        kinds[slot.strip][static_cast<std::size_t>(slot.bay - strips[slot.strip].from)] =
            index < showerBays ? LabSpace::ShowerRoom : LabSpace::SharedKitchen;
    }
    for (std::size_t index = 0; index < strips.size(); ++index) {
        for (int bay = strips[index].from; bay < strips[index].to; ++bay) {
            architect.Add(strips[index], bay, bay + 1, kinds[index][static_cast<std::size_t>(bay - strips[index].from)]);
        }
    }
}

}  // namespace

const char* LabSpaceName(LabSpace space) {
    switch (space) {
        case LabSpace::Lobby: return "lobby";
        case LabSpace::Shop: return "shop";
        case LabSpace::DormRoom: return "dorm room";
        case LabSpace::Studio: return "studio";
        case LabSpace::OneBed: return "one bedroom";
        case LabSpace::TwoBed: return "two bedrooms";
        case LabSpace::ThreeBed: return "three bedrooms";
        case LabSpace::SharedKitchen: return "shared kitchen";
        case LabSpace::ShowerRoom: return "shower room";
        case LabSpace::Office: return "office";
        case LabSpace::Meeting: return "meeting room";
        case LabSpace::Restroom: return "restroom";
        case LabSpace::Market: return "sales floor";
        case LabSpace::Stock: return "stock room";
        case LabSpace::Ward: return "ward";
        case LabSpace::Treatment: return "treatment room";
        case LabSpace::Cell: return "cell";
        case LabSpace::Plant: return "plant room";
        case LabSpace::Workshop: return "workshop";
        case LabSpace::Production: return "production hall";
        case LabSpace::Racks: return "racking";
        case LabSpace::Cinema: return "cinema hall";
        case LabSpace::Auditorium: return "auditorium";
        case LabSpace::Stage: return "stage";
        case LabSpace::Foyer: return "foyer";
        case LabSpace::Boutique: return "boutique";
        case LabSpace::Cafe: return "cafe";
        case LabSpace::Bar: return "bar";
        case LabSpace::Kiosk: return "food kiosk";
        case LabSpace::FoodCourt: return "food court";
        case LabSpace::Concourse: return "concourse";
        case LabSpace::PublicHall: return "public hall";
        case LabSpace::CouncilChamber: return "council chamber";
        case LabSpace::CeremonyHall: return "ceremony hall";
        case LabSpace::MayorOffice: return "mayor's office";
        case LabSpace::Counters: return "service counters";
        case LabSpace::Arcade: return "arcade";
        case LabSpace::RepairShop: return "repair shop";
        case LabSpace::Clinic: return "clinic";
        case LabSpace::ChargingBay: return "charging bay";
    }
    return "?";
}

const char* LabRoomName(LabRoomKind kind) {
    switch (kind) {
        case LabRoomKind::Whole: return "whole";
        case LabRoomKind::Entry: return "entry";
        case LabRoomKind::Hall: return "hall";
        case LabRoomKind::Bathroom: return "bathroom";
        case LabRoomKind::Kitchen: return "kitchen";
        case LabRoomKind::Living: return "living room";
        case LabRoomKind::Bedroom: return "bedroom";
        case LabRoomKind::Dining: return "dining";
        case LabRoomKind::Storage: return "dressing room";
        case LabRoomKind::Study: return "study";
        case LabRoomKind::Washroom: return "washroom";
        case LabRoomKind::ToiletCubicle: return "toilet";
        case LabRoomKind::ShowerCubicle: return "shower";
        case LabRoomKind::TeamBay: return "team bay";
        case LabRoomKind::Cabinet: return "private office";
        case LabRoomKind::MeetingRoom: return "meeting room";
        case LabRoomKind::Pantry: return "office kitchen";
        case LabRoomKind::Toilets: return "toilets";
    }
    return "?";
}

LabRect LabFrame::World(const LabRect& local) const {
    const float xa = X(local.x0);
    const float xb = X(local.x1);
    const float za = Z(local.z0);
    const float zb = Z(local.z1);
    const LabRect along{std::min(xa, xb), std::max(xa, xb), std::min(za, zb), std::max(za, zb)};
    return turned ? LabRect{along.z0, along.z1, along.x0, along.x1} : along;
}

LabFrame FrameOf(const LabUnit& unit) {
    LabFrame frame;
    if (unit.turned) {
        frame.turned = true;
        frame.x0 = unit.rect.z0;
        frame.width = unit.rect.Depth();
        frame.depth = unit.rect.Width();
        frame.doorZ = unit.doorOnPlusZ ? unit.rect.x1 : unit.rect.x0;
        frame.sv = unit.doorOnPlusZ ? -1.0F : 1.0F;
        frame.mirror = unit.doorX - unit.rect.z0 > frame.width * 0.5F;
        return frame;
    }
    frame.x0 = unit.rect.x0;
    frame.width = unit.rect.Width();
    frame.depth = unit.rect.Depth();
    frame.doorZ = unit.doorOnPlusZ ? unit.rect.z1 : unit.rect.z0;
    frame.sv = unit.doorOnPlusZ ? -1.0F : 1.0F;
    frame.mirror = unit.doorX - unit.rect.x0 > frame.width * 0.5F;
    return frame;
}

bool HasInterior(LabStyle /*style*/) {
    return true;  // Every style has rooms now: homes, workplaces, venues, towers.
}

static bool IsHomeStyle(LabStyle style) {
    using enum LabStyle;
    return style == Dorm || style == Slab || style == Setback || style == Terraced || style == Gallery;
}

bool CutHomes(const KitParams& params, LabFloorPlan& plan, const LabRect& world, bool doorOnPlusZ, bool top,
              std::array<int, 4>& remaining, bool turned) {
    // A turned strip is cut as if x and z swapped, then turned back.
    const LabRect strip = turned ? LabRect{world.z0, world.z1, world.x0, world.x1} : world;
    LabUnit probe;
    if (!LayOutHome(LabSpace::Studio, strip.Width(), strip.Depth(), probe)) {
        return false;
    }
    LabFloorPlan scratch;
    scratch.floor = plan.floor;
    scratch.core = turned ? LabRect{plan.core.z0, plan.core.z1, plan.core.x0, plan.core.x1} : plan.core;
    scratch.inside = strip;
    const int bays = std::max(1, static_cast<int>(std::lround(strip.Width() / std::max(params.bayWidth, 1.0F))));
    for (int line = 0; line <= bays; ++line) {
        scratch.bayLines.push_back(strip.x0 + (strip.Width() * static_cast<float>(line) / static_cast<float>(bays)));
    }
    Architect architect(params, scratch, strip.Width() / static_cast<float>(bays), top);
    const Strip run{0, bays, strip.z0, strip.z1, doorOnPlusZ, !doorOnPlusZ};
    architect.Place(run, architect.Homes(run, remaining));
    for (LabUnit& unit : scratch.units) {
        if (turned) {
            unit.rect = {unit.rect.z0, unit.rect.z1, unit.rect.x0, unit.rect.x1};
            unit.turned = true;
        }
        plan.units.push_back(unit);
    }
    return true;
}

LabInterior PlanInterior(const KitParams& p) {
    LabInterior interior;
    if (!HasInterior(p.style)) {
        return interior;
    }
    if (!IsHomeStyle(p.style)) {
        return PlanWorkInterior(p);
    }
    const std::vector<Mass> masses = MassingOf(p);
    std::uint32_t top = 0;
    for (const Mass& mass : masses) {
        top = std::max(top, mass.endFloor);
    }
    std::vector<LabRect> rects;
    LabRect shared{0.0F, static_cast<float>(p.lotWidth), 0.0F, static_cast<float>(p.lotDepth)};
    for (std::uint32_t floor = 0; floor < top; ++floor) {
        LabRect rect;
        // Floors that step in at the top (ziggurat steps set in the lab) have
        // no rooms.
        if (!FloorRect(masses, p, floor, rect) ||
            (!rects.empty() && (rect.x0 != rects.front().x0 || rect.x1 != rects.front().x1))) {
            break;
        }
        rects.push_back(rect);
        shared = {std::max(shared.x0, rect.x0), std::min(shared.x1, rect.x1), std::max(shared.z0, rect.z0),
                  std::min(shared.z1, rect.z1)};
    }
    if (rects.empty() || shared.Width() < 6.0F || shared.Depth() < 6.0F) {
        return interior;
    }
    const float wall = p.wallThickness;
    const bool deck = p.style == LabStyle::Gallery;
    const bool dorm = p.style == LabStyle::Dorm;
    const bool shops = RulesOf(p.style).shopfront;
    interior.lifts = rects.size() > 6U && !dorm ? 2U : 1U;
    // The corridor runs through the middle of the part every floor shares.
    const float corridorZ = (shared.z0 + shared.z1) * 0.5F;
    std::array<int, kHomeTypes> remaining{};
    for (int type = 0; type < kHomeTypes; ++type) {
        remaining[type] = p.demand.at(static_cast<std::size_t>(type));
    }
    for (std::uint32_t floor = 0; floor < rects.size(); ++floor) {
        const LabRect& outer = rects[floor];
        LabFloorPlan plan;
        plan.floor = floor;
        plan.inside = {outer.x0 + wall, outer.x1 - wall, outer.z0 + wall, outer.z1 - wall};
        // The facade's bays along the long faces (BuildingKitInternal's Bays).
        const float width = outer.Width();
        const int bays = std::max(1, static_cast<int>(std::lround(width / std::max(p.bayWidth, 1.0F))));
        for (int line = 0; line <= bays; ++line) {
            plan.bayLines.push_back(outer.x0 + (width * static_cast<float>(line) / static_cast<float>(bays)));
        }
        // The core: two bays (three with two lifts) in the middle.
        const int coreBays = std::min(bays, interior.lifts == 2U ? 3 : 2);
        const int core0 = std::max(0, (bays - coreBays) / 2);
        const int core1 = core0 + coreBays;
        plan.corridor = !deck;
        plan.corridorZ0 = corridorZ - kCorridorHalf;
        plan.corridorZ1 = corridorZ + kCorridorHalf;
        Architect architect(p, plan, width / static_cast<float>(bays), floor + 1U == rects.size());
        plan.core = {architect.At(core0), architect.At(core1), plan.inside.z0, deck ? plan.inside.z1 : plan.corridorZ0};
        const float backZ1 = deck ? plan.inside.z1 : plan.corridorZ0;
        std::vector<Strip> strips;
        strips.push_back({0, core0, plan.inside.z0, backZ1, true, false});
        strips.push_back({core1, bays, plan.inside.z0, backZ1, true, false});
        const bool shopFloor = floor == 0 && shops && !deck;
        // Shops parted from bigger ones, added last: the units before them keep
        // their places in the plan, which saves name. REQ-333
        struct Parted {
            Strip strip;
            int from;
            int to;
        };
        std::vector<Parted> parted;
        if (shopFloor) {
            const Strip west{0, core0, plan.corridorZ1, plan.inside.z1, true, true};
            const Strip east{core1, bays, plan.corridorZ1, plan.inside.z1, true, true};
            // The shops' trades, the same for the same lot: a corner shop,
            // a cafe, a boutique, a bar.
            constexpr std::array kTrades{LabSpace::Shop, LabSpace::Cafe, LabSpace::Boutique, LabSpace::Bar};
            std::uint32_t trade = p.seed;
            std::array sizes{ShopSizes(core0), ShopSizes(bays - core1)};
            std::size_t cut = sizes[0].size() + sizes[1].size();
            std::array<int, 2> given{};  // Bays at the core's end of each side.
            for (; cut < p.businesses; ++cut) {
                const auto widest = [&](std::size_t side) { return sizes.at(side).empty() ? 0 : std::ranges::max(sizes.at(side)); };
                const std::size_t side = widest(1) > widest(0) ? 1 : 0;
                if (widest(side) < 2) {
                    break;  // A bay is the least a shop takes.
                }
                int& size = *std::ranges::max_element(sizes.at(side));
                const int part = size / 2;
                size -= part;
                const int end = side == 0 ? core0 - given.at(0) : core1 + given.at(1);
                parted.push_back(side == 0 ? Parted{west, end - part, end} : Parted{east, end, end + part});
                given.at(side) += part;
            }
            for (const std::size_t side : {0U, 1U}) {
                const Strip& strip = side == 0 ? west : east;
                int line = side == 0 ? strip.from : strip.from + given.at(1);
                for (const int size : sizes.at(side)) {
                    trade = (trade * 1103515245U) + 12345U;
                    architect.Add(strip, line, line + size, kTrades.at((trade >> 16U) % kTrades.size()));
                    line += size;
                }
            }
            architect.Add({core0, core1, plan.corridorZ1, plan.inside.z1, true, true}, core0, core1, LabSpace::Lobby);
        } else if (!deck) {
            strips.push_back({0, bays, plan.corridorZ1, plan.inside.z1, false, true});
        }
        std::erase_if(strips, [](const Strip& strip) { return strip.to <= strip.from; });
        if (dorm) {
            DormFloor(p, architect, strips, core0, core1);
        } else {
            for (const Strip& strip : strips) {
                architect.Place(strip, architect.Homes(strip, remaining));
            }
        }
        if (deck && floor == 0) {
            architect.OpenShops(p.businesses);
        }
        for (const Parted& shop : parted) {
            architect.Add(shop.strip, shop.from, shop.to, LabSpace::Shop);
        }
        interior.floors.push_back(plan);
    }
    return interior;
}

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

}  // namespace mechapunk
