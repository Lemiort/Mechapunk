// REQ-329
#include "CartonShelves.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numeric>
#include <ranges>

#include <glm/trigonometric.hpp>

namespace mechapunk {

namespace {

using glm::vec3;

// Where the pallets are in the rack's model (assets/forma/rack.forma), from
// the middle of its bottom.
constexpr std::array kPalletTops{0.35F, 1.65F, 2.95F};
constexpr float kPalletSide = 0.62F;
// The carton (assets/forma/carton.forma) and its places on a pallet.
constexpr float kCartonHeight = 0.408F;
constexpr float kStepAcross = 0.28F;
constexpr float kStepDeep = 0.24F;
// Cartons a pallet gets before the next one is begun, while there are enough
// pallets on the lowest level: the row at the aisle.
constexpr std::int64_t kFrontRow = 2;
constexpr vec3 kPalletSize{1.15F, 0.14F, 1.0F};

constexpr vec3 kCardboard{0.44F, 0.33F, 0.21F};
constexpr vec3 kPalletWood{0.30F, 0.21F, 0.12F};

vec3 Turned(vec3 local, float yawDegrees) {
    const float cosine = std::cos(glm::radians(yawDegrees));
    const float sine = std::sin(glm::radians(yawDegrees));
    return {(local.x * cosine) + (local.z * sine), local.y, (local.z * cosine) - (local.x * sine)};
}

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
                pallets.push_back({.top = foot + Turned({side, top, 0.0F}, yaw), .yawDegrees = yaw, .floor = piece.floor});
            }
        }
    }
    return pallets;
}

}  // namespace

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
    if (pallets.empty()) {
        return {};
    }
    std::array<std::int64_t, sim::kItemKindCount> cartons{};
    for (std::size_t kind = 0; kind < cartons.size(); ++kind) {
        cartons.at(kind) = CartonsOf(static_cast<sim::ItemKind>(kind), stock.at(kind));
    }
    const std::int64_t total = std::accumulate(cartons.begin(), cartons.end(), std::int64_t{0});
    const auto count = static_cast<std::int64_t>(pallets.size());
    // The pallets a load of `each` cartons takes, every kind on its own.
    const auto taken = [&](std::int64_t each) {
        return std::accumulate(cartons.begin(), cartons.end(), std::int64_t{0},
                               [&](std::int64_t sum, std::int64_t some) { return sum + ((some + each - 1) / each); });
    };
    std::int64_t each = kFrontRow;
    while (each < kCartonsPerPallet && taken(each) > count / static_cast<std::int64_t>(kPalletTops.size())) {
        ++each;
    }
    if (taken(each) > count) {
        // Too many: every kind keeps a pallet and its share of the others.
        const std::int64_t shared = std::max<std::int64_t>(0, count - std::ranges::count_if(cartons, [](std::int64_t some) { return some > 0; }));
        for (std::int64_t& some : cartons) {
            some = std::min(some, (1 + (some * shared / total)) * kCartonsPerPallet);
        }
    }
    CartonLoad load;
    std::size_t at = 0;
    for (std::size_t kind = 0; kind < cartons.size(); ++kind) {
        for (std::int64_t left = cartons.at(kind); left > 0 && at < pallets.size(); left -= each, ++at) {
            const LoadedPallet& pallet = pallets[at];
            load.pallets.push_back(pallet);
            for (std::int64_t box = 0; box < std::min(left, each); ++box) {
                // The front row first, where it is seen from the aisle.
                const vec3 local{box % 2 == 0 ? -kStepAcross : kStepAcross, static_cast<float>(box / 4) * kCartonHeight,
                                 box % 4 < 2 ? kStepDeep : -kStepDeep};
                // Nobody sets a box down quite straight.
                const float askew = static_cast<float>(((at * 7) + (static_cast<std::size_t>(box) * 5)) % 7) - 3.0F;
                load.cartons.push_back({.position = pallet.top + Turned(local, pallet.yawDegrees),
                                  .yawDegrees = pallet.yawDegrees + askew,
                                  .floor = pallet.floor,
                                  .kind = static_cast<sim::ItemKind>(kind)});
            }
        }
    }
    return load;
}

std::vector<KitDraw> CartonDraws(const CartonLoad& load) {
    std::vector<KitDraw> draws;
    draws.reserve((load.cartons.size() * 2) + load.pallets.size());
    for (const LoadedPallet& pallet : load.pallets) {
        draws.push_back({.color = kPalletWood,
                         .transform = {.position = pallet.top - vec3{0.0F, kPalletSize.y, 0.0F},
                                       .rotationDegrees = {0.0F, pallet.yawDegrees, 0.0F},
                                       .scale = kPalletSize},
                         .floor = pallet.floor});
    }
    for (const PlacedCarton& carton : load.cartons) {
        const Transform transform{
            .position = carton.position, .rotationDegrees = {0.0F, carton.yawDegrees, 0.0F}, .scale = vec3(1.0F)};
        draws.push_back({.ornament = Ornament::Carton, .color = kCardboard, .transform = transform, .floor = carton.floor});
        draws.push_back({.ornament = Ornament::Carton,
                         .soft = true,
                         .color = LabelColor(carton.kind),
                         .transform = transform,
                         .floor = carton.floor});
    }
    return draws;
}

}  // namespace mechapunk
