// REQ-334
#include "ShelfGoods.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <numeric>

namespace mechapunk {
namespace {

using glm::vec3;

// The boards of the shelf's model (assets/forma/shop_shelf.forma) and the
// cartons side by side on one: those at hand first, the top one last.
constexpr std::array kBoards{1.115F, 0.615F, 0.115F, 1.615F};
constexpr std::array kAcross{-0.56F, 0.0F, 0.56F};
// The glass shelves of the back bar's model (assets/forma/bar_shelf.forma),
// from the middle of its bottom.
constexpr std::array kGlassShelves{1.315F, 1.765F};
constexpr float kBottleBack = -0.1F;
constexpr float kBottlePitch = 0.15F;
constexpr int kBottlesAcross = 19;

// The pieces of a kind in the rectangle, on the floor.
template <typename Put>
void EachIn(std::span<const KitPiece> pieces, Ornament ornament, const LabRect& rect, std::uint32_t floor, Put put) {
    for (const KitPiece& piece : pieces) {
        const vec3 foot{(piece.minimum.x + piece.maximum.x) * 0.5F, piece.minimum.y, (piece.minimum.z + piece.maximum.z) * 0.5F};
        if (piece.ornament == ornament && piece.floor == floor && foot.x > rect.x0 && foot.x < rect.x1 && foot.z > rect.z0 && foot.z < rect.z1) {
            put(foot, 90.0F * static_cast<float>(piece.facing));
        }
    }
}

// What one carton holds of a kind.
std::int64_t InCarton(sim::ItemKind kind) { return std::max<std::int64_t>(1, kCartonUnits / sim::SpaceOf(kind)); }

}  // namespace

std::vector<PlacedCarton> ShelfPlaces(std::span<const KitPiece> pieces, const LabRect& rect, std::uint32_t floor) {
    std::vector<PlacedCarton> places;
    for (const float board : kBoards) {
        EachIn(pieces, Ornament::ShopShelf, rect, floor, [&](const vec3& foot, float yaw) {
            for (const float across : kAcross) {
                places.push_back({.position = foot + TurnedBy({across, board, 0.01F}, yaw), .yawDegrees = yaw, .floor = floor, .kind = {}});
            }
        });
    }
    return places;
}

CartonLoad FillShelves(std::span<const PlacedCarton> places, sim::StockCounts& stock) {
    std::array<std::int64_t, sim::kItemKindCount> boxes{};
    for (std::size_t kind = 0; kind < boxes.size(); ++kind) {
        boxes.at(kind) = CartonsOf(static_cast<sim::ItemKind>(kind), stock.at(kind));
    }
    const std::int64_t total = std::accumulate(boxes.begin(), boxes.end(), std::int64_t{0});
    if (const std::int64_t room = std::ssize(places); total > room) {
        for (std::int64_t& some : boxes) {
            some = some > 0 ? std::max<std::int64_t>(1, some * room / total) : 0;
        }
    }
    CartonLoad load;
    std::size_t at = 0;
    for (std::size_t index = 0; index < boxes.size(); ++index) {
        const auto kind = static_cast<sim::ItemKind>(index);
        for (std::int64_t left = boxes.at(index); left > 0 && at < places.size(); --left, ++at) {
            load.cartons.push_back(places[at]);
            load.cartons.back().kind = kind;
            stock.at(index) = std::max<std::int64_t>(0, stock.at(index) - InCarton(kind));
        }
    }
    return load;
}

CartonLoad FillBackBars(std::span<const KitPiece> pieces, const LabRect& rect, std::uint32_t floor, sim::StockCounts& stock) {
    CartonLoad load;
    std::int64_t& left = stock.at(static_cast<std::size_t>(sim::ItemKind::Bottle));
    EachIn(pieces, Ornament::BarShelf, rect, floor, [&](const vec3& foot, float yaw) {
        for (const float shelf : kGlassShelves) {
            for (int bottle = 0; bottle < kBottlesAcross && left > 0; ++bottle, --left) {
                const float across = (static_cast<float>(bottle) - (static_cast<float>(kBottlesAcross - 1) * 0.5F)) * kBottlePitch;
                load.bottles.push_back({.position = foot + TurnedBy({across, shelf, kBottleBack}, yaw), .floor = floor});
            }
        }
    });
    return load;
}

}  // namespace mechapunk
