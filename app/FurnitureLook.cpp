// REQ-359
// See FurnitureLook.hpp.

#include "FurnitureLook.hpp"

#include <algorithm>
#include <span>

#include "KitLook.hpp"

namespace mechapunk {
namespace {

using glm::vec3;

// Like all the game's paints these are dark; its lights make up for it.
constexpr vec3 kOak{0.36F, 0.25F, 0.15F};
constexpr vec3 kWalnut{0.20F, 0.125F, 0.08F};
constexpr vec3 kBirch{0.43F, 0.35F, 0.25F};
constexpr vec3 kWhite{0.44F, 0.44F, 0.42F};
constexpr vec3 kGrey{0.27F, 0.28F, 0.29F};
constexpr vec3 kCharcoal{0.09F, 0.09F, 0.10F};
constexpr vec3 kSage{0.27F, 0.32F, 0.25F};
constexpr vec3 kSlate{0.16F, 0.20F, 0.26F};

constexpr vec3 kWoods[]{kOak, kWalnut, kBirch};
constexpr vec3 kDarkWoods[]{kWalnut, {0.24F, 0.13F, 0.07F}};
constexpr vec3 kDesks[]{kBirch, kWhite, kOak, kGrey};
constexpr vec3 kCupboards[]{kOak, kWhite, kWalnut, kSage};
constexpr vec3 kKitchens[]{kWhite, kSlate, kSage, kBirch};
constexpr vec3 kChairs[]{kCharcoal, kGrey, kWalnut};
constexpr vec3 kPorcelain[]{{0.48F, 0.48F, 0.47F}};
constexpr vec3 kSteels[]{{0.33F, 0.34F, 0.36F}, {0.40F, 0.41F, 0.42F}};
constexpr vec3 kShelves[]{{0.36F, 0.37F, 0.38F}};
constexpr vec3 kRacks[]{{0.07F, 0.14F, 0.30F}};
constexpr vec3 kMachines[]{{0.38F, 0.39F, 0.36F}, {0.20F, 0.28F, 0.26F}, {0.20F, 0.25F, 0.32F}};
constexpr vec3 kLeaves[]{{0.13F, 0.26F, 0.11F}, {0.17F, 0.29F, 0.10F}, {0.10F, 0.22F, 0.13F}};
constexpr vec3 kBlacks[]{kCharcoal};
constexpr vec3 kWhites[]{kWhite};
constexpr vec3 kKiosks[]{kWhite, {0.42F, 0.13F, 0.08F}, {0.10F, 0.27F, 0.28F}};
constexpr vec3 kCard[]{kCardboard};

struct Kind {
    std::span<const vec3> colors;
    Finish finish;
};

std::optional<Kind> KindOf(Ornament ornament) {
    switch (ornament) {
        case Ornament::Bed:
        case Ornament::BedSingle:
        case Ornament::Table:
        case Ornament::CafeTable:
        case Ornament::Bench:
        case Ornament::Workbench: return Kind{kWoods, Finish::Wood};
        case Ornament::Sofa:
        case Ornament::BarCounter:
        case Ornament::BarShelf: return Kind{kDarkWoods, Finish::Wood};
        case Ornament::Desk: return Kind{kDesks, Finish::Wood};
        case Ornament::Wardrobe: return Kind{kCupboards, Finish::Wood};
        case Ornament::ShopCounter: return Kind{kDesks, Finish::Wood};
        case Ornament::Kitchen: return Kind{kKitchens, Finish::Wood};
        case Ornament::Chair: return Kind{kChairs, Finish::Plastic};
        case Ornament::SeatRow:
        case Ornament::WallScreen:
        case Ornament::ArcadeCabinet: return Kind{kBlacks, Finish::Plastic};
        case Ornament::Toilet:
        case Ornament::Shower:
        case Ornament::Washbasin:
        case Ornament::GoodsCup: return Kind{kPorcelain, Finish::Ceramic};
        case Ornament::Fridge:
        case Ornament::ClothesRack:
        case Ornament::Stool:
        case Ornament::LiftCar:
        case Ornament::LiftDoor: return Kind{kSteels, Finish::Satin};
        case Ornament::ShopShelf: return Kind{kShelves, Finish::Satin};
        case Ornament::Rack: return Kind{kRacks, Finish::Satin};
        case Ornament::Machine: return Kind{kMachines, Finish::Satin};
        case Ornament::HospitalBed:
        case Ornament::Charger:
        case Ornament::GoodsCan: return Kind{kWhites, Finish::Satin};
        case Ornament::FoodCounter: return Kind{kKiosks, Finish::Plastic};
        case Ornament::GoodsPouch:
        case Ornament::GoodsCase: return Kind{kWhites, Finish::Plastic};
        case Ornament::Plant: return Kind{kLeaves, Finish::Matte};
        case Ornament::Carton:
        case Ornament::CartonOpen:
        case Ornament::ShoppingBag: return Kind{kCard, Finish::Paper};
        default: return std::nullopt;
    }
}

// REQ-360
Pattern GrainOf(Ornament ornament, vec3 color, Finish finish) {
    if (color == kCardboard) {
        return Pattern::Cardboard;
    }
    const auto among = [&](std::span<const vec3> woods) { return std::ranges::find(woods, color) != woods.end(); };
    if (finish != Finish::Wood || (!among(kWoods) && !among(kDarkWoods))) {
        return Pattern::None;
    }
    return ornament == Ornament::Wardrobe ? Pattern::WoodUpright : Pattern::Wood;
}

}  // namespace

std::optional<Made> MadeOf(Ornament ornament, std::uint32_t index) {
    const std::optional<Kind> kind = KindOf(ornament);
    if (!kind) {
        return std::nullopt;
    }
    const vec3 color = kind->colors[index % kind->colors.size()];
    return Made{.color = color, .finish = kind->finish, .pattern = GrainOf(ornament, color, kind->finish)};
}

std::optional<Finish> PrintOf(Ornament ornament) {
    switch (ornament) {
        case Ornament::Carton:
        case Ornament::CartonOpen:
        case Ornament::ShoppingBag: return Finish::Paper;
        case Ornament::ArcadeCabinet:
        case Ornament::Charger: return Finish::Plastic;
        default: return std::nullopt;
    }
}

}  // namespace mechapunk
