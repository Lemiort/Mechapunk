// How the building kit's pieces look. See KitLook.hpp.

#include "KitLook.hpp"

#include <algorithm>
#include <cmath>

#include <glm/common.hpp>
#include <glm/trigonometric.hpp>

namespace mechapunk {
namespace {

using glm::vec3;

constexpr std::array<vec3, kPieceKinds> kColors{
    vec3{0.20F, 0.20F, 0.22F}, vec3{0.27F, 0.15F, 0.12F}, vec3{0.08F, 0.11F, 0.16F},
    vec3{0.10F, 0.08F, 0.06F}, vec3{0.36F, 0.26F, 0.13F}, vec3{0.30F, 0.22F, 0.12F},
    vec3{0.16F, 0.16F, 0.17F}, vec3{0.12F, 0.15F, 0.14F}, vec3{0.42F, 0.41F, 0.38F},
    vec3{0.13F, 0.13F, 0.14F}, vec3{1.0F, 0.1F, 0.1F},    vec3{1.0F, 0.2F, 0.6F},
    vec3{1.0F, 0.15F, 0.6F},   vec3{0.62F, 0.64F, 0.62F}, vec3{0.26F, 0.36F, 0.44F},
    vec3{0.55F, 0.55F, 0.57F}, vec3{0.24F, 0.2F, 0.17F},  vec3{0.4F, 0.4F, 0.43F}};

constexpr std::array kNeon{vec3{1.0F, 0.15F, 0.6F}, vec3{0.1F, 0.9F, 1.0F}, vec3{1.0F, 0.6F, 0.1F},
                           vec3{0.6F, 0.25F, 1.0F}, vec3{0.3F, 1.0F, 0.4F}};

// Furniture in a few dark finishes, one a piece.
constexpr std::array kFinishes{vec3{1.0F}, vec3{1.6F, 0.7F, 0.7F}, vec3{0.6F, 1.1F, 1.2F},
                               vec3{1.4F, 1.2F, 0.8F}, vec3{0.75F}};

// Upholstery, one a piece: charcoal, slate blue, olive, rust, teal, plum.
constexpr std::array kUpholstery{vec3{0.16F, 0.16F, 0.17F}, vec3{0.2F, 0.26F, 0.36F}, vec3{0.3F, 0.32F, 0.18F},
                                 vec3{0.45F, 0.2F, 0.12F},  vec3{0.12F, 0.3F, 0.32F}, vec3{0.3F, 0.16F, 0.26F}};
// Bedding: linen, grey, sand, dusty blue.
constexpr std::array kBedding{vec3{0.72F, 0.7F, 0.64F}, vec3{0.45F, 0.46F, 0.48F}, vec3{0.62F, 0.55F, 0.42F},
                              vec3{0.42F, 0.5F, 0.58F}};
constexpr vec3 kHospitalLinen{0.78F, 0.82F, 0.82F};
// The printed sides of arcade machines: red, violet, blue, orange, green.
constexpr std::array kPrints{vec3{0.55F, 0.05F, 0.07F}, vec3{0.28F, 0.07F, 0.50F}, vec3{0.04F, 0.16F, 0.55F},
                             vec3{0.70F, 0.24F, 0.03F}, vec3{0.05F, 0.36F, 0.16F}};
constexpr vec3 kStopRed{0.65F, 0.05F, 0.03F};
constexpr vec3 kPrintTeal{0.03F, 0.36F, 0.42F};
constexpr vec3 kSteel{0.50F, 0.52F, 0.55F};

// Things with a look of their own, whatever furniture they stand among.
std::optional<PaintLook> OwnLook(Ornament ornament) {
    switch (ornament) {
        case Ornament::Carton:
        case Ornament::CartonOpen:
        case Ornament::ShoppingBag: return PaintLook{.color = kCardboard};
        case Ornament::LiftCar:
        case Ornament::LiftDoor: return PaintLook{.color = kSteel, .finish = Finish::Metal};
        default: return std::nullopt;
    }
}

// Neon and lit signs shine this many times their colour, so they bloom.
constexpr float kShine = 3.0F;

}  // namespace

vec3 PieceColor(PieceKind kind) {
    return kColors.at(static_cast<std::size_t>(kind));
}

Finish PieceFinish(PieceKind kind) {
    switch (kind) {
        case PieceKind::Frame:
        case PieceKind::Fin:
        case PieceKind::Louvre:
        case PieceKind::Rail:
        case PieceKind::Clutter:
        case PieceKind::Furniture: return Finish::Satin;
        case PieceKind::Glass:
        case PieceKind::Spandrel:
        case PieceKind::Panorama:
        case PieceKind::Beacon:
        case PieceKind::Sign:
        case PieceKind::Neon: return Finish::Gloss;
        default: return Finish::Matte;
    }
}

Pattern PiecePattern(PieceKind kind) {
    switch (kind) {
        case PieceKind::Wall: return Pattern::Brick;
        case PieceKind::Slab:
        case PieceKind::Parapet:
            return Pattern::Concrete;
        case PieceKind::Finish: return Pattern::Floor;
        case PieceKind::Roof: return Pattern::Roof;
        default: return Pattern::None;
    }
}

// REQ-304
std::optional<PaintLook> LookOfPaint(Paint paint) {
    switch (paint) {
        case Paint::Panel: return PaintLook{.color = {0.125F, 0.165F, 0.215F}};
        case Paint::PanelLight: return PaintLook{.color = {0.19F, 0.24F, 0.295F}};
        case Paint::Dark: return PaintLook{.color = {0.025F, 0.028F, 0.032F}};
        case Paint::Red: return PaintLook{.color = {0.5F, 0.085F, 0.065F}};
        case Paint::Gold: return PaintLook{.color = {0.6F, 0.4F, 0.11F}, .finish = Finish::Metal};
        case Paint::WarmLight:
            return PaintLook{.color = {0.95F, 0.78F, 0.48F}, .glow = {1.5F, 1.15F, 0.62F}, .finish = Finish::Gloss};
        case Paint::RedLight:
            return PaintLook{.color = {1.0F, 0.14F, 0.09F}, .glow = {1.7F, 0.18F, 0.1F}, .finish = Finish::Gloss};
        case Paint::OfKind:
        case Paint::Count: break;
    }
    return std::nullopt;
}

vec3 UpholsteryColor(Ornament ornament, std::uint32_t index) {
    switch (ornament) {
        case Ornament::Bed:
        case Ornament::BedSingle: return kBedding.at(index % kBedding.size());
        case Ornament::HospitalBed: return kHospitalLinen;
        case Ornament::ArcadeCabinet: return kPrints.at(index % kPrints.size());
        case Ornament::Charger: return kStopRed;
        case Ornament::Carton:
        case Ornament::CartonOpen:
        case Ornament::ShoppingBag: return kPrintTeal;
        default: return kUpholstery.at(index % kUpholstery.size());
    }
}

vec3 KindLineColor(PieceKind kind) {
    const float hue = static_cast<float>(kind) / static_cast<float>(kPieceKinds) * 6.0F;
    const auto channel = [&](float offset) {
        const float at = std::fmod(hue + offset, 6.0F);
        return std::clamp(std::abs(at - 3.0F) - 1.0F, 0.0F, 1.0F);
    };
    return (vec3{channel(0.0F), channel(4.0F), channel(2.0F)} * 0.85F) + vec3(0.15F);
}

vec3 KitNeon(std::uint64_t seed) {
    return kNeon.at(seed % kNeon.size());
}

// REQ-118
bool WindowLit(std::uint64_t seed, std::uint32_t floor, std::uint32_t index, float share) {
    std::uint32_t hash = (index * 2654435761U) ^ (floor * 83492791U) ^ static_cast<std::uint32_t>(seed * 73856093U);
    hash ^= hash >> 15U;
    hash *= 2246822519U;
    hash ^= hash >> 13U;
    return static_cast<float>(hash % 1000U) < share * 1000.0F;
}

Transform FitOrnament(const KitMeshBounds& mesh, const KitPiece& piece) {
    const vec3 size = glm::max(mesh.maximum - mesh.minimum, vec3(1e-4F));
    const vec3 box = piece.maximum - piece.minimum;
    const bool turned = piece.facing % 2U == 1U;
    const vec3 scale{(turned ? box.z : box.x) / size.x, box.y / size.y, (turned ? box.x : box.z) / size.z};
    const float angle = 90.0F * static_cast<float>(piece.facing);
    const vec3 local{(mesh.minimum.x + mesh.maximum.x) * 0.5F * scale.x, mesh.minimum.y * scale.y,
                     (mesh.minimum.z + mesh.maximum.z) * 0.5F * scale.z};
    const float cosine = std::cos(glm::radians(angle));
    const float sine = std::sin(glm::radians(angle));
    const vec3 moved{(local.x * cosine) + (local.z * sine), local.y, (-local.x * sine) + (local.z * cosine)};
    const vec3 bottom{(piece.minimum.x + piece.maximum.x) * 0.5F, piece.minimum.y,
                      (piece.minimum.z + piece.maximum.z) * 0.5F};
    return {.position = bottom - moved, .rotationDegrees = vec3{0.0F, angle, 0.0F}, .scale = scale};
}

HallView ViewOf(const KitPiece& pane) {
    const vec3 size = pane.maximum - pane.minimum;
    const float at = size.z < size.x ? pane.minimum.x + pane.maximum.x : pane.minimum.z + pane.maximum.z;
    return {.picture = pane.hall.picture,
            .across = (at * 0.5F) - pane.hall.middle,
            .up = pane.minimum.y - pane.hall.foot,
            .width = pane.hall.width,
            .height = pane.hall.height};
}

std::vector<KitDraw> LookOf(std::span<const KitPiece> pieces, std::uint64_t seed, const KitMeshes& meshes,
                            float litShare) {
    std::vector<KitDraw> draws;
    draws.reserve(pieces.size());
    const vec3 neon = KitNeon(seed);
    for (const KitPiece& piece : pieces) {
        const auto ornament = static_cast<std::size_t>(piece.ornament);
        const std::optional<KitMeshBounds>& mesh = meshes.bounds.at(ornament);
        vec3 color = PieceColor(piece.kind);
        vec3 glow{0.0F};
        if (piece.kind == PieceKind::Furniture) {
            color *= kFinishes.at(piece.index % kFinishes.size());
        }
        if (piece.kind == PieceKind::Neon) {
            color = neon;
            glow = neon * kShine;
        } else if (piece.kind == PieceKind::Beacon || piece.kind == PieceKind::Sign) {
            glow = color * kShine;
        } else if ((piece.kind == PieceKind::Glass || piece.kind == PieceKind::Panorama) &&
                   (piece.hall.picture != HallPicture::None ? litShare > 0.0F
                                                            : WindowLit(seed, piece.floor, piece.index, litShare))) {
            glow = kKitWindowLight;
        }
        const PaintLook look = LookOfPaint(piece.paint).value_or(
            PaintLook{.color = color, .glow = glow, .finish = PieceFinish(piece.kind), .pattern = PiecePattern(piece.kind)});
        if (!mesh.has_value()) {
            draws.push_back({.color = look.color,
                             .glow = look.glow,
                             .ad = piece.ad,
                             .transform = {.position = vec3{(piece.minimum.x + piece.maximum.x) * 0.5F, piece.minimum.y,
                                                            (piece.minimum.z + piece.maximum.z) * 0.5F},
                                           .rotationDegrees = vec3(0.0F),
                                           .scale = piece.maximum - piece.minimum},
                             .pane = piece.kind == PieceKind::Glass || piece.kind == PieceKind::Panorama,
                             .panorama = piece.kind == PieceKind::Panorama,
                             .cornerLow = piece.cornerLow,
                             .cornerHigh = piece.cornerHigh,
                             .outward = piece.outward,
                             .floor = piece.floor,
                             .finish = look.finish,
                             .pattern = look.pattern,
                             .hall = piece.hall.picture != HallPicture::None ? ViewOf(piece) : HallView{}});
            continue;
        }
        const Transform fitted = FitOrnament(*mesh, piece);
        const PaintLook own = OwnLook(piece.ornament).value_or(look);
        draws.push_back({.ornament = piece.ornament,
                         .color = own.color,
                         .glow = own.glow,
                         .ad = piece.ad,
                         .transform = fitted,
                         .finish = own.finish,
                         .pattern = own.pattern});
        if (meshes.accent.at(ornament)) {
            draws.push_back({.ornament = piece.ornament, .accent = true, .color = neon, .glow = neon * 2.0F,
                             .transform = fitted, .finish = Finish::Gloss});
        }
        if (meshes.soft.at(ornament)) {
            const bool painted = piece.ornament >= Ornament::Carton;
            draws.push_back({.ornament = piece.ornament,
                             .soft = true,
                             .color = UpholsteryColor(piece.ornament, piece.index),
                             .transform = fitted,
                             .finish = painted ? Finish::Satin : Finish::Matte,
                             .pattern = painted ? Pattern::None : Pattern::Fabric});
        }
        if (meshes.dark.at(ornament)) {
            draws.push_back({.ornament = piece.ornament, .dark = true, .color = kDarkPart, .transform = fitted, .finish = Finish::Satin});
        }
    }
    return draws;
}

float SignHeightMeters(const KitParams& params) {
    const std::vector<Mass> masses = MassingOf(params);
    if (masses.empty()) {
        return 2.0F;
    }
    int front = masses.front().z1;
    std::uint32_t floors = 0;
    for (const Mass& mass : masses) {
        front = std::max(front, mass.z1);
        floors = std::max(floors, mass.endFloor);
    }
    // Floors from the ground whose street face is whole across the lot's
    // middle, 4 m each side.
    const float middle = static_cast<float>(params.lotWidth) * 0.5F;
    std::uint32_t whole = 0;
    for (; whole < floors; ++whole) {
        const bool face = std::ranges::any_of(masses, [&](const Mass& mass) {
            return mass.z1 == front && mass.firstFloor <= whole && whole < mass.endFloor &&
                   static_cast<float>(mass.x0) <= middle - 4.0F &&
                   static_cast<float>(mass.x1) >= middle + 4.0F;
        });
        if (!face) {
            break;
        }
    }
    const auto topOf = [&](std::uint32_t floor) {
        return static_cast<float>(floor) * params.floorHeight;
    };
    return std::max(2.0F, std::min(topOf(floors) * 0.6F, topOf(std::max(whole, 1U)) - 1.0F));
}

}  // namespace mechapunk
