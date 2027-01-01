// REQ-329
#include "CartonShelves.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numeric>
#include <optional>
#include <ranges>

#include <glm/trigonometric.hpp>

#include "FurnitureLook.hpp"

namespace mechapunk {

namespace {

using glm::vec3;

// Where the pallets are in the rack's model (assets/forma/rack.forma), from
// the middle of its bottom.
constexpr std::array kPalletTops{0.35F, 1.65F, 2.95F};
constexpr float kPalletSide = 0.62F;
// The carton (art/props/make_props.py) and its places on a pallet.
constexpr float kCartonHeight = 0.408F;
constexpr float kStepAcross = 0.28F;
constexpr float kStepDeep = 0.24F;
// Cartons a pallet gets before the next one is begun, while there are enough
// pallets on the lowest level: the row at the aisle.
constexpr std::int64_t kFrontRow = 2;
constexpr vec3 kPalletSize{1.15F, 0.14F, 1.0F};

constexpr vec3 kPalletWood{0.30F, 0.21F, 0.12F};
constexpr vec3 kGlass{0.10F, 0.45F, 0.32F};

// Every pallet of the racks, level by level, from the loading side, where the
// last racks laid stand (Racks in LabInteriorWorkRooms.cpp).
std::vector<LoadedPallet> PalletsOf(std::span<const KitPiece> pieces) {
    std::vector<LoadedPallet> pallets;
    for (const float top : kPalletTops) {
        for (const KitPiece& piece : std::views::reverse(pieces)) {
            if (piece.ornament != Ornament::Rack) {
                continue;
            }
            const vec3 foot{(piece.minimum.x + piece.maximum.x) * 0.5F, piece.minimum.y,
                            (piece.minimum.z + piece.maximum.z) * 0.5F};
            const float yaw = 90.0F * static_cast<float>(piece.facing);
            for (const float side : {-kPalletSide, kPalletSide}) {
                pallets.push_back({.top = foot + TurnedBy({side, top, 0.0F}, yaw), .yawDegrees = yaw, .floor = piece.floor});
            }
        }
    }
    return pallets;
}

using Boxes = std::array<std::int64_t, sim::kItemKindCount>;

Boxes BoxesOf(const sim::StockCounts& stock) {
    Boxes boxes{};
    for (std::size_t kind = 0; kind < boxes.size(); ++kind) {
        boxes.at(kind) = CartonsOf(static_cast<sim::ItemKind>(kind), stock.at(kind));
    }
    return boxes;
}

// The pallets a load takes with so many boxes on each, every kind on its own.
std::int64_t PalletsFor(const Boxes& boxes, std::int64_t each) {
    return std::accumulate(boxes.begin(), boxes.end(), std::int64_t{0},
                           [&](std::int64_t sum, std::int64_t some) { return sum + ((some + each - 1) / each); });
}

// Boxes of these kinds on the pallet that is the load's `at`th.
void Stack(CartonLoad& load, const LoadedPallet& pallet, std::size_t at, std::span<const std::optional<sim::ItemKind>> kinds) {
    load.pallets.push_back(pallet);
    for (std::size_t box = 0; box < kinds.size(); ++box) {
        // The front row first, where it is seen from the aisle.
        const vec3 local{box % 2 == 0 ? -kStepAcross : kStepAcross, static_cast<float>(box / 4) * kCartonHeight,
                         box % 4 < 2 ? kStepDeep : -kStepDeep};
        // Nobody sets a box down quite straight.
        const float askew = static_cast<float>(((at * 7) + (box * 5)) % 7) - 3.0F;
        load.cartons.push_back({.position = pallet.top + TurnedBy(local, pallet.yawDegrees),
                                .yawDegrees = pallet.yawDegrees + askew,
                                .floor = pallet.floor,
                                .kind = kinds[box]});
    }
}

CartonLoad LoadOn(std::span<const LoadedPallet> pallets, Boxes boxes, std::int64_t each) {
    CartonLoad load;
    const std::int64_t total = std::accumulate(boxes.begin(), boxes.end(), std::int64_t{0});
    const std::int64_t count = std::ssize(pallets);
    if (PalletsFor(boxes, each) > count && total <= count * kCartonsPerPallet) {
        // No pallet for each kind, but room for all when they share.
        std::vector<std::optional<sim::ItemKind>> kinds;
        for (std::size_t kind = 0; kind < boxes.size(); ++kind) {
            kinds.insert(kinds.end(), static_cast<std::size_t>(boxes.at(kind)), static_cast<sim::ItemKind>(kind));
        }
        for (std::size_t from = 0; from < kinds.size(); from += kCartonsPerPallet) {
            const std::size_t at = from / kCartonsPerPallet;
            Stack(load, pallets[at], at, std::span{kinds}.subspan(from, std::min<std::size_t>(kCartonsPerPallet, kinds.size() - from)));
        }
        return load;
    }
    if (PalletsFor(boxes, each) > count) {
        // Too many: every kind keeps a pallet and its share of the others.
        const std::int64_t shared = std::max<std::int64_t>(0, count - std::ranges::count_if(boxes, [](std::int64_t some) { return some > 0; }));
        for (std::int64_t& some : boxes) {
            some = std::min(some, (1 + (some * shared / total)) * kCartonsPerPallet);
        }
    }
    std::size_t at = 0;
    for (std::size_t kind = 0; kind < boxes.size(); ++kind) {
        for (std::int64_t left = boxes.at(kind); left > 0 && at < pallets.size(); left -= each, ++at) {
            Stack(load, pallets[at], at, std::vector<std::optional<sim::ItemKind>>(static_cast<std::size_t>(std::min(left, each)), static_cast<sim::ItemKind>(kind)));
        }
    }
    return load;
}

// What a unit of a kind looks like out of its box.
Ornament ThingOf(sim::ItemKind kind) {
    switch (kind) {
        case sim::ItemKind::Meal:
        case sim::ItemKind::Snack: return Ornament::GoodsPouch;
        case sim::ItemKind::Coolant: return Ornament::GoodsCan;
        case sim::ItemKind::Bottle: return Ornament::Bottle;
        case sim::ItemKind::Plate:
        case sim::ItemKind::Cup: return Ornament::GoodsCup;
        default: return Ornament::GoodsCase;
    }
}

// An open carton, from the middle of its bottom, its front toward +z.
// REQ-348
void DrawOpen(std::vector<KitDraw>& draws, const PlacedCarton& carton) {
    constexpr int kInRow = 5;
    const auto draw = [&](Ornament ornament, vec3 foot, float yaw, vec3 color, bool soft, Finish finish,
                          Pattern pattern = Pattern::None) {
        draws.push_back({.ornament = ornament,
                         .soft = soft,
                         .color = color,
                         .transform = {.position = carton.position + TurnedBy(foot, carton.yawDegrees),
                                       .rotationDegrees = {0.0F, carton.yawDegrees + yaw, 0.0F},
                                       .scale = vec3(1.0F)},
                         .floor = carton.floor,
                         .finish = finish,
                         .pattern = pattern});
    };
    const vec3 label = carton.kind ? LabelColor(*carton.kind) : kCardboard;
    draw(Ornament::CartonOpen, {}, 0.0F, kCardboard, false, Finish::Paper, Pattern::Cardboard);
    draw(Ornament::CartonOpen, {}, 0.0F, label, true, Finish::Paper);
    const Ornament thing = carton.kind ? ThingOf(*carton.kind) : Ornament::GoodsCase;
    const Finish made = thing == Ornament::Bottle ? Finish::Gloss : MadeOf(thing, 0).value_or(Made{.finish = Finish::Satin}).finish;
    // The front row first: where a hand takes from last.
    for (std::int64_t at = 0; at < carton.open; ++at) {
        const auto column = static_cast<float>(at % kInRow) - (static_cast<float>(kInRow - 1) * 0.5F);
        // Nothing in a box stands quite straight.
        const float askew = static_cast<float>((at * 11) % 7) * 4.0F - 12.0F;
        draw(thing, {column * 0.096F, 0.009F, at < kInRow ? 0.1F : -0.08F}, askew, label, false, made);
    }
}

}  // namespace

std::int64_t InCarton(sim::ItemKind kind) { return std::max<std::int64_t>(1, kCartonUnits / sim::SpaceOf(kind)); }

void OpenTheBegun(std::vector<PlacedCarton>& cartons, const sim::StockCounts& stock) {
    for (std::size_t index = 0; index < stock.size(); ++index) {
        const auto kind = static_cast<sim::ItemKind>(index);
        const std::int64_t begun = stock.at(index) % InCarton(kind);
        if (begun <= 0 || std::ranges::count(cartons, kind, &PlacedCarton::kind) != CartonsOf(kind, stock.at(index))) {
            continue;
        }
        const auto free = [&](const PlacedCarton& one) {
            return one.kind == kind && std::ranges::none_of(cartons, [&](const PlacedCarton& other) {
                       const vec3 up = other.position - one.position;
                       return other.floor == one.floor && up.y > 0.01F && up.y < kCartonHeight + 0.01F && std::hypot(up.x, up.z) < 0.1F;
                   });
        };
        if (const auto last = std::ranges::find_if(std::views::reverse(cartons), free); last != std::views::reverse(cartons).end()) {
            last->open = begun;
        }
    }
}

vec3 TurnedBy(vec3 local, float yawDegrees) {
    const float cosine = std::cos(glm::radians(yawDegrees));
    const float sine = std::sin(glm::radians(yawDegrees));
    return {(local.x * cosine) + (local.z * sine), local.y, (local.z * cosine) - (local.x * sine)};
}

std::int64_t CartonsOf(sim::ItemKind kind, std::int64_t units) {
    return ((units * sim::SpaceOf(kind)) + kCartonUnits - 1) / kCartonUnits;
}

vec3 LabelColor(sim::ItemKind kind) {
    switch (kind) {
        case sim::ItemKind::Meal:
        case sim::ItemKind::Snack: return {0.16F, 0.55F, 0.14F};
        case sim::ItemKind::Bottle:
        case sim::ItemKind::Coolant: return {0.05F, 0.42F, 0.75F};
        case sim::ItemKind::Plate:
        case sim::ItemKind::Cup: return {0.85F, 0.85F, 0.80F};
        case sim::ItemKind::Battery:
        case sim::ItemKind::Wrench:
        case sim::ItemKind::Welder:
        case sim::ItemKind::Scanner: return {0.90F, 0.55F, 0.04F};
        case sim::ItemKind::Baton:
        case sim::ItemKind::Knife:
        case sim::ItemKind::Pipe:
        case sim::ItemKind::Pistol: return {0.70F, 0.05F, 0.05F};
        case sim::ItemKind::BodyPart: return {0.42F, 0.12F, 0.70F};
        case sim::ItemKind::Garment: return {0.85F, 0.20F, 0.50F};
        case sim::ItemKind::Bag:
        case sim::ItemKind::Parcel: break;
    }
    return {0.25F, 0.25F, 0.27F};
}

CartonLoad CartonsOn(std::span<const KitPiece> pieces, const sim::StockCounts& stock) {
    const std::vector<LoadedPallet> pallets = PalletsOf(pieces);
    const Boxes boxes = BoxesOf(stock);
    // Spread over the lowest level, the front row of each pallet first.
    std::int64_t each = kFrontRow;
    while (each < kCartonsPerPallet && PalletsFor(boxes, each) > std::ssize(pallets) / std::ssize(kPalletTops)) {
        ++each;
    }
    CartonLoad load = LoadOn(pallets, boxes, each);
    OpenTheBegun(load.cartons, stock);
    return load;
}

CartonLoad CartonsOnFloor(std::span<const LoadedPallet> pallets, const sim::StockCounts& stock) {
    CartonLoad load = LoadOn(pallets, BoxesOf(stock), kCartonsPerPallet);
    OpenTheBegun(load.cartons, stock);
    return load;
}

CartonLoad EmptyCartons(std::span<const LoadedPallet> pallets, std::int64_t count) {
    CartonLoad load;
    for (std::size_t at = 0; at < pallets.size() && count > 0; ++at, count -= kCartonsPerPallet) {
        Stack(load, pallets[at], at, std::vector<std::optional<sim::ItemKind>>(static_cast<std::size_t>(std::min(count, kCartonsPerPallet))));
    }
    return load;
}

std::vector<LoadedPallet> FloorPallets(const RoomPlan& room, std::size_t people, std::span<const KitPiece> pieces,
                                       std::span<const NavPoint> way, std::span<const LabRect> drawn, std::uint32_t floor,
                                       float y, std::size_t most) {
    constexpr float kStep = 0.25F;
    constexpr float kFromWall = 0.1F;
    constexpr float kBetween = 0.15F;
    constexpr float kPerson = 0.35F;
    constexpr float kWayHalf = 0.7F;
    constexpr float kReach = 1.2F;  // Of a robot over the floor: what is higher is in nobody's way.
    const LabRect inside{.x0 = room.minimum.x + kFromWall, .x1 = room.maximum.x - kFromWall,
                         .z0 = room.minimum.z + kFromWall, .z1 = room.maximum.z - kFromWall};
    std::vector<LabRect> taken;
    for (const KitPiece& piece : pieces) {
        if (piece.floor == floor && (piece.door || piece.ornament == Ornament::DoorFrame || piece.ornament == Ornament::Door)) {
            // Clear before and behind it; a street door more than one inside.
            const float through = piece.door ? 1.5F : 0.9F;
            const bool alongX = piece.maximum.x - piece.minimum.x >= piece.maximum.z - piece.minimum.z;
            const float x = alongX ? 0.2F : through;
            const float z = alongX ? through : 0.2F;
            taken.push_back({.x0 = piece.minimum.x - x, .x1 = piece.maximum.x + x, .z0 = piece.minimum.z - z, .z1 = piece.maximum.z + z});
            continue;
        }
        const bool solid = piece.kind == PieceKind::Furniture || piece.kind == PieceKind::Wall || piece.kind == PieceKind::Partition;
        if (piece.floor == floor && solid && piece.maximum.y > y + 0.05F && piece.minimum.y < y + kReach) {
            taken.push_back({.x0 = piece.minimum.x - kFromWall, .x1 = piece.maximum.x + kFromWall,
                             .z0 = piece.minimum.z - kFromWall, .z1 = piece.maximum.z + kFromWall});
        }
    }
    const auto keep = [&](const vec3& at, float half) {
        taken.push_back({.x0 = at.x - half, .x1 = at.x + half, .z0 = at.z - half, .z1 = at.z + half});
    };
    for (std::size_t spot = 0; spot < room.spots.size(); ++spot) {
        if (spot < people || spot + room.staffSpots >= room.spots.size()) {
            keep(room.spots[spot].position, kPerson);
        }
    }
    for (std::size_t at = 0; at < way.size(); ++at) {
        if (way[at].floor != floor) {
            break;  // Down the stairs.
        }
        // Its points may be metres apart.
        const vec3 from = way[at > 0 ? at - 1 : 0].position;
        const vec3 to = way[at].position;
        const int steps = std::max(1, static_cast<int>(std::ceil(std::hypot(to.x - from.x, to.z - from.z) / kWayHalf)));
        for (int step = 0; step <= steps; ++step) {
            keep(from + ((to - from) * (static_cast<float>(step) / static_cast<float>(steps))), kWayHalf);
        }
    }
    const auto overlap = [](const LabRect& a, const LabRect& b) { return a.x0 < b.x1 && b.x0 < a.x1 && a.z0 < b.z1 && b.z0 < a.z1; };
    std::erase_if(taken, [&](const LabRect& each) { return !overlap(each, inside); });
    const auto stands = [&](float x, float z) {
        return drawn.empty() || std::ranges::any_of(drawn, [&](const LabRect& each) { return x >= each.x0 && x <= each.x1 && z >= each.z0 && z <= each.z1; });
    };
    struct Place {
        LabRect rect;
        float yaw;
        bool middle;  // Not along a wall.
    };
    std::vector<Place> places;
    for (const float yaw : {0.0F, 90.0F}) {
        const float width = yaw == 0.0F ? kPalletSize.x : kPalletSize.z;
        const float depth = yaw == 0.0F ? kPalletSize.z : kPalletSize.x;
        const int across = static_cast<int>(std::floor((inside.Width() - width) / kStep));
        const int along = static_cast<int>(std::floor((inside.Depth() - depth) / kStep));
        for (int iz = 0; iz <= along; ++iz) {
            for (int ix = 0; ix <= across; ++ix) {
                const float x0 = inside.x0 + (static_cast<float>(ix) * kStep);
                const float z0 = inside.z1 - depth - (static_cast<float>(iz) * kStep);
                const LabRect rect{.x0 = x0, .x1 = x0 + width, .z0 = z0, .z1 = z0 + depth};
                // Its long side to the wall it stands at.
                const bool wall = yaw == 0.0F ? iz == 0 || iz == along : ix == 0 || ix == across;
                if (!wall && yaw != 0.0F) {
                    continue;
                }
                places.push_back({.rect = rect, .yaw = yaw, .middle = !wall});
            }
        }
    }
    std::ranges::stable_sort(places, [](const Place& a, const Place& b) {
        return a.middle != b.middle ? b.middle : a.rect.z1 > b.rect.z1 + 0.01F;
    });
    std::vector<LoadedPallet> pallets;
    std::vector<LabRect> set;
    for (const Place& place : places) {
        if (pallets.size() >= most) {
            break;
        }
        // Asked only until there are enough: a hall has thousands of places.
        const LabRect& rect = place.rect;
        const auto over = [&](const LabRect& each) { return overlap(each, rect); };
        if (std::ranges::any_of(set, over) || std::ranges::any_of(taken, over) || !stands(rect.x0, rect.z0) ||
            !stands(rect.x1, rect.z0) || !stands(rect.x0, rect.z1) || !stands(rect.x1, rect.z1)) {
            continue;
        }
        // Rows in the middle leave an aisle between them.
        const float gap = place.middle ? 1.1F : kBetween;
        set.push_back({.x0 = place.rect.x0 - kBetween, .x1 = place.rect.x1 + kBetween, .z0 = place.rect.z0 - gap, .z1 = place.rect.z1 + gap});
        pallets.push_back({.top = {(place.rect.x0 + place.rect.x1) * 0.5F, y + kPalletSize.y, (place.rect.z0 + place.rect.z1) * 0.5F},
                           .yawDegrees = place.yaw,
                           .floor = floor});
    }
    return pallets;
}

std::vector<KitDraw> CartonDraws(const CartonLoad& load) {
    std::vector<KitDraw> draws;
    draws.reserve((load.cartons.size() * 2) + load.pallets.size());
    for (const LoadedPallet& pallet : load.pallets) {
        draws.push_back({.color = kPalletWood,
                         .transform = {.position = pallet.top - vec3{0.0F, kPalletSize.y, 0.0F},
                                       .rotationDegrees = {0.0F, pallet.yawDegrees, 0.0F},
                                       .scale = kPalletSize},
                         .floor = pallet.floor,
                         .finish = Finish::Wood,
                         .pattern = Pattern::Wood});
    }
    for (const PlacedCarton& carton : load.cartons) {
        if (carton.open > 0) {
            DrawOpen(draws, carton);
            continue;
        }
        const Transform transform{
            .position = carton.position, .rotationDegrees = {0.0F, carton.yawDegrees, 0.0F}, .scale = vec3(1.0F)};
        draws.push_back({.ornament = Ornament::Carton, .color = kCardboard, .transform = transform, .floor = carton.floor,
                         .finish = Finish::Paper, .pattern = Pattern::Cardboard});
        if (carton.kind) {
            draws.push_back({.ornament = Ornament::Carton,
                             .soft = true,
                             .color = LabelColor(*carton.kind),
                             .transform = transform,
                             .floor = carton.floor});
        }
    }
    for (const PlacedBottle& bottle : load.bottles) {
        draws.push_back({.ornament = Ornament::Bottle, .color = kGlass, .glow = kGlass * 0.6F, .transform = {.position = bottle.position}, .floor = bottle.floor});
    }
    return draws;
}

}  // namespace mechapunk
