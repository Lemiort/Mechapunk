// REQ-259

#include "ObjectDraws.hpp"

#include <algorithm>
#include <limits>

#include <glm/common.hpp>
#include <glm/ext/matrix_float4x4.hpp>

#include "CityViewInternal.hpp"
#include "SignAds.hpp"

namespace mechapunk {

namespace {

using glm::vec3;
using cityview_detail::kConcrete;
using cityview_detail::kGlow;
using cityview_detail::kS;
using cityview_detail::kSlabMeters;

constexpr vec3 kGrass{0.16F, 0.32F, 0.17F};
constexpr vec3 kPavement{0.36F, 0.36F, 0.38F};

// The kind of piece the kit builds each ornament as, which gives its color.
PieceKind KindOf(Ornament ornament) {
    using enum Ornament;
    switch (ornament) {
        case Mask:
        case Spire: return PieceKind::Fin;
        case Portal:
        case Surround: return PieceKind::Parapet;
        case Vent:
        case AirCon:
        case WindowUnit:
        case BoxFan: return PieceKind::Clutter;
        case SashOne:
        case SashTwo:
        case SashSix:
        case Grille: return PieceKind::Rail;
        case BevelDown:
        case BevelUp: return PieceKind::Slab;
        case DoorFrame: return PieceKind::Frame;
        default: return ornament >= Bed ? PieceKind::Furniture : PieceKind::Frame;
    }
}

// Adds the parts of a box prop standing at `origin`.
void AddProp(std::vector<ObjectDraw>& draws, PropKind kind, vec3 origin, float yawDegrees) {
    ForEachPropPart(Prop(kind), origin, yawDegrees, 0.0F, 1.0F, [&](const PropPart& part, const Transform& transform) {
        const PartLook look = LookOfPart(part, part.color);
        draws.push_back({.mesh = {},
                         .transform = transform,
                         .color = look.color,
                         .glow = look.glow,
                         .finish = look.finish,
                         .pattern = look.pattern,
                         .glass = part.glass,
                         .opacity = part.glass ? kGlassOpacity : 1.0F});
    });
}

}  // namespace

DrawBounds BoundsOf(std::span<const ObjectDraw> draws,
                    const std::function<DrawBounds(const std::string&)>& meshBounds) {
    if (draws.empty()) {
        return {};
    }
    DrawBounds bounds{.minimum = vec3(std::numeric_limits<float>::max()),
                      .maximum = vec3(std::numeric_limits<float>::lowest())};
    for (const ObjectDraw& draw : draws) {
        const DrawBounds own = draw.mesh.empty()
                                   ? DrawBounds{.minimum = {-0.5F, 0.0F, -0.5F}, .maximum = {0.5F, 1.0F, 0.5F}}
                                   : meshBounds(draw.mesh);
        const glm::mat4 turn = draw.transform.RotationMatrix();
        for (int corner = 0; corner < 8; ++corner) {
            const vec3 local{(corner & 1) != 0 ? own.maximum.x : own.minimum.x,
                             (corner & 2) != 0 ? own.maximum.y : own.minimum.y,
                             (corner & 4) != 0 ? own.maximum.z : own.minimum.z};
            const vec3 at = draw.transform.position + vec3(turn * glm::vec4(local * draw.transform.scale, 1.0F));
            bounds.minimum = glm::min(bounds.minimum, at);
            bounds.maximum = glm::max(bounds.maximum, at);
        }
    }
    return bounds;
}

PartLook LookOfPart(const PropPart& part, vec3 tint) {
    const vec3 color = part.tinted ? tint : part.color;
    return {.color = color,
            .glow = part.glows ? color * kGlow : vec3(0.0F),
            .glows = part.glows,
            .finish = part.glass ? Finish::Gloss : part.finish,
            .pattern = part.pattern};
}

std::vector<ObjectDraw> OrnamentDraws(Ornament ornament, const KitMeshes& meshes, std::uint32_t upholstery) {
    const ModelSize size = ModelSizeOf(ornament);
    const KitPiece piece{.minimum = {-size.width * 0.5F, size.lift, -size.depth * 0.5F},
                         .maximum = {size.width * 0.5F, size.lift + size.height, size.depth * 0.5F},
                         .kind = KindOf(ornament),
                         .index = upholstery,
                         .ornament = ornament};
    std::vector<ObjectDraw> draws;
    for (const KitDraw& draw : LookOf(std::span{&piece, 1}, 0, meshes)) {
        std::string mesh;
        if (draw.ornament != Ornament::None) {
            mesh = std::string("models/deco/") + OrnamentName(draw.ornament) +
                   (draw.accent ? "_accent" : draw.soft ? "_soft" : draw.dark ? "_dark" : "");
        }
        draws.push_back({.mesh = std::move(mesh),
                         .transform = draw.transform,
                         .color = draw.color,
                         .glow = draw.glow,
                         .finish = draw.finish,
                         .pattern = draw.pattern});
    }
    return draws;
}

std::vector<ObjectDraw> PropDraws(PropKind kind) {
    std::vector<ObjectDraw> draws;
    AddProp(draws, kind, vec3(0.0F), 0.0F);
    return draws;
}

std::vector<ObjectDraw> PropDrawsAt(PropKind kind, vec3 origin, float yawDegrees) {
    std::vector<ObjectDraw> draws;
    AddProp(draws, kind, origin, yawDegrees);
    return draws;
}

std::vector<ObjectDraw> SignDraws(int poster) {
    // The four shapes SignAd tells apart: blade, panel, billboard and band.
    constexpr std::array<std::array<float, 2>, 4> kShapes{{{1.5F, 3.0F}, {1.6F, 2.0F}, {6.0F, 2.4F}, {8.0F, 1.0F}}};
    const auto [width, height] = kShapes.at(static_cast<std::size_t>(poster) % kShapes.size());
    const KitPiece piece{.minimum = {-width * 0.5F, 0.0F, -0.1F},
                         .maximum = {width * 0.5F, height, 0.1F},
                         .kind = PieceKind::Sign,
                         .ad = poster};
    std::vector<ObjectDraw> draws;
    for (const KitDraw& draw : LookOf(std::span{&piece, 1}, 0, KitMeshes{})) {
        draws.push_back({.mesh = {},
                         .transform = draw.transform,
                         .color = draw.color,
                         .glow = draw.glow,
                         .finish = draw.finish,
                         .pattern = draw.pattern,
                         .poster = draw.ad});
    }
    return draws;
}

// A building going up: its finished floors as bare concrete plates on columns,
// wrapped in scaffolding (poles a little out from the walls, a plank deck and a
// guard rail at every floor) that rises with it, and a tower crane behind it.
// All lengths in meters, on the lot: x along its street, +z towards it.
// REQ-168
std::vector<SiteBox> SiteBoxes(std::uint32_t floors, float floorMeters, std::uint32_t lotWidth,
                               std::uint32_t lotDepth) {
    constexpr vec3 kScaffoldSteel{0.78F, 0.56F, 0.14F};
    constexpr vec3 kPlank{0.42F, 0.31F, 0.18F};
    constexpr float kOut = 1.3F;          // Scaffold poles out from the walls.
    constexpr float kDeck = 0.9F;         // Width of the plank deck.
    constexpr float kPole = 0.12F;
    constexpr float kPoleSpacing = 3.0F;
    constexpr float kRail = 1.0F;         // Guard rail over each deck.
    const float halfW = static_cast<float>(lotWidth) * 0.5F;
    const float halfD = static_cast<float>(lotDepth) * 0.5F;
    const float top = static_cast<float>(floors) * floorMeters;
    std::vector<SiteBox> boxes;
    const auto box = [&](float x0, float y0, float z0, float x1, float y1, float z1, vec3 color) {
        boxes.push_back({.minimum = {x0, y0, z0}, .maximum = {x1, y1, z1}, .color = color});
    };

    // The floor plates, the lowest just clear of the ground so the two never
    // share a plane, and the columns that carry them.
    for (std::uint32_t floor = 0; floor < floors; ++floor) {
        const float base = (static_cast<float>(floor) * floorMeters) + (floor == 0 ? 0.03F : 0.0F);
        box(-halfW, base, -halfD, halfW, base + kSlabMeters, halfD, kConcrete);
    }
    for (const float x : {-halfW + 0.3F, 0.0F, halfW - 0.8F}) {
        for (const float z : {-halfD + 0.3F, halfD - 0.8F}) {
            box(x, 0.0F, z, x + 0.5F, top, z + 0.5F, kConcrete);
        }
    }

    // Poles along the four sides, out from the walls.
    const float outerW = halfW + kOut;
    const float outerD = halfD + kOut;
    const auto poles = [&](float from, float to, bool alongX, float at) {
        const int count = std::max(2, static_cast<int>((to - from) / kPoleSpacing) + 1);
        for (int index = 0; index < count; ++index) {
            const float t = from + ((to - from) * static_cast<float>(index) / static_cast<float>(count - 1));
            const float x = alongX ? t : at;
            const float z = alongX ? at : t;
            box(x - (kPole * 0.5F), 0.0F, z - (kPole * 0.5F), x + (kPole * 0.5F), top + kRail,
                z + (kPole * 0.5F), kScaffoldSteel);
        }
    };
    poles(-outerW, outerW, true, -outerD);
    poles(-outerW, outerW, true, outerD);
    poles(-outerD, outerD, false, -outerW);
    poles(-outerD, outerD, false, outerW);

    // A plank deck and a guard rail at every floor, up to the one going up now.
    for (std::uint32_t level = 1; level <= floors; ++level) {
        const float y = static_cast<float>(level) * floorMeters;
        const float inW = outerW - kDeck;
        const float inD = outerD - kDeck;
        box(-outerW, y, -outerD, outerW, y + 0.06F, -inD, kPlank);
        box(-outerW, y, inD, outerW, y + 0.06F, outerD, kPlank);
        box(-outerW, y, -inD, -inW, y + 0.06F, inD, kPlank);
        box(inW, y, -inD, outerW, y + 0.06F, inD, kPlank);
        const float rail = y + kRail;
        box(-outerW, rail, -outerD - 0.04F, outerW, rail + 0.08F, -outerD + 0.04F, kScaffoldSteel);
        box(-outerW, rail, outerD - 0.04F, outerW, rail + 0.08F, outerD + 0.04F, kScaffoldSteel);
        box(-outerW - 0.04F, rail, -outerD, -outerW + 0.04F, rail + 0.08F, outerD, kScaffoldSteel);
        box(outerW - 0.04F, rail, -outerD, outerW + 0.04F, rail + 0.08F, outerD, kScaffoldSteel);
    }

    // A tower crane behind the building, away from the street, its jib
    // reaching over the building to its front and a counterweight behind; it
    // stands a few meters over the floors going up.
    const float mastZ = -(outerD + 2.5F);
    const float craneTop = top + 8.0F;
    box(-0.8F, 0.0F, mastZ - 0.8F, 0.8F, craneTop, mastZ + 0.8F, kScaffoldSteel);
    box(-0.5F, craneTop, mastZ - 0.8F, 0.5F, craneTop + 1.0F, halfD, kScaffoldSteel);
    box(-0.5F, craneTop, mastZ - 8.0F, 0.5F, craneTop + 1.0F, mastZ - 0.8F, kScaffoldSteel);
    box(-1.0F, craneTop - 2.0F, mastZ - 8.0F, 1.0F, craneTop, mastZ - 5.5F, kConcrete);
    box(0.8F, craneTop - 2.2F, mastZ - 0.8F, 2.4F, craneTop - 0.2F, mastZ + 1.2F, kScaffoldSteel);
    // The hook's cable and its load, hanging over the middle of the building.
    box(-0.05F, top + 2.0F, -0.05F, 0.05F, craneTop, 0.05F, kConcrete);
    box(-1.0F, top + 1.2F, -0.6F, 1.0F, top + 2.0F, 0.6F, kPlank);
    return boxes;
}

std::vector<ObjectDraw> SiteDraws(std::uint32_t floors, std::uint32_t lotWidth, std::uint32_t lotDepth) {
    std::vector<ObjectDraw> draws;
    for (const SiteBox& box : SiteBoxes(floors, CityView::kFloorHeight / kS, lotWidth, lotDepth)) {
        draws.push_back({.mesh = {},
                         .transform = {.position = {(box.minimum.x + box.maximum.x) * 0.5F, box.minimum.y,
                                                    (box.minimum.z + box.maximum.z) * 0.5F},
                                       .rotationDegrees = vec3(0.0F),
                                       .scale = box.maximum - box.minimum},
                         .color = box.color});
    }
    return draws;
}

// The park fills its lot (task X, step X6b2): grass over the whole rect, a
// path along its longer axis - the stretch's direction - trees either side of
// the path, and benches along it.
// REQ-168
ParkShape ShapeOfPark(sim::LandRect lot, sim::Pcg32& random) {
    const float widthMeters = static_cast<float>(lot.x1 - lot.x0);
    const float depthMeters = static_cast<float>(lot.z1 - lot.z0);
    const bool alongX = widthMeters >= depthMeters;
    const float along = std::max(widthMeters, depthMeters);
    const float across = std::min(widthMeters, depthMeters);
    ParkShape park;
    park.slabs[0] = {.size = {widthMeters, 0.15F, depthMeters}, .color = kGrass, .pattern = Pattern::Grass};
    park.slabs[1] = {.size = alongX ? vec3{along, 0.17F, 2.0F} : vec3{2.0F, 0.17F, along},
                     .color = kPavement,
                     .pattern = Pattern::Paving};
    // A few trees, and benches along the path. The draws of each tree stay in
    // this order, or every park of a saved city changes.
    const int trees = static_cast<int>(random.UniformInt(4, 7));
    for (int tree = 0; tree < trees; ++tree) {
        const float alongT = (static_cast<float>(random.UniformInt(0, 100)) / 100.0F - 0.5F) * (along - 4.0F);
        const float side = tree % 2 == 0 ? 1.0F : -1.0F;
        const float acrossT =
            side * (3.0F + (static_cast<float>(random.UniformInt(0, 100)) / 100.0F * (across * 0.5F - 5.0F)));
        const vec3 offset = alongX ? vec3(alongT, 0.0F, acrossT) : vec3(acrossT, 0.0F, alongT);
        const float yaw = static_cast<float>(random.UniformInt(0, 359));
        park.props.push_back({.kind = PropKind::Tree, .offset = offset, .yawDegrees = yaw});
    }
    for (const float alongB : {-6.0F, 6.0F}) {
        const vec3 offset = alongX ? vec3(alongB, 0.0F, 1.6F) : vec3(1.6F, 0.0F, alongB);
        park.props.push_back({.kind = PropKind::Bench, .offset = offset, .yawDegrees = 180.0F});
    }
    return park;
}

std::vector<ObjectDraw> ParkDraws(sim::LandRect lot, sim::Pcg32& random) {
    const ParkShape park = ShapeOfPark(lot, random);
    std::vector<ObjectDraw> draws;
    for (const ParkSlab& slab : park.slabs) {
        draws.push_back({.mesh = {},
                         .transform = {.position = vec3(0.0F), .rotationDegrees = vec3(0.0F), .scale = slab.size},
                         .color = slab.color,
                         .pattern = slab.pattern});
    }
    for (const ParkProp& prop : park.props) {
        AddProp(draws, prop.kind, prop.offset, prop.yawDegrees);
    }
    return draws;
}

}  // namespace mechapunk
