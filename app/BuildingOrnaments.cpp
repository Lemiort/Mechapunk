// Where the building kit puts the art deco ornaments modelled in Forma
// (assets/forma/*.forma, exported to assets/models/deco): a portal, a
// sunburst and robot masks at the front door, chevron friezes on the
// parapets and over the ground floor, finials on open roof corners, arched
// crowns and a spire on towers, vents on roofs. Each is a box the lab fits
// the mesh into, turned to face out of its wall. Relief panels under the
// windows are put by Builder::Wall.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

#include "BuildingKitInternal.hpp"

namespace mechapunk {

const char* OrnamentName(Ornament ornament) {
    static constexpr std::array<const char*, kOrnaments> kNames{
        "", "sunburst", "chevron", "relief", "finial", "crown", "spire", "portal", "mask", "vent"};
    return kNames.at(static_cast<std::size_t>(ornament));
}

namespace kit {

namespace {

// The sizes the meshes were modelled at (m): width along the wall, height,
// depth out of it. Boxes keep these proportions so nothing looks stretched.
struct Modelled {
    float width;
    float height;
    float depth;
};
constexpr std::array<Modelled, kOrnaments> kModelled{{{.width = 1.0F, .height = 1.0F, .depth = 1.0F},
                                                      {.width = 4.6F, .height = 2.25F, .depth = 0.36F},
                                                      {.width = 2.0F, .height = 0.7F, .depth = 0.16F},
                                                      {.width = 1.2F, .height = 0.9F, .depth = 0.11F},
                                                      {.width = 0.9F, .height = 3.6F, .depth = 0.9F},
                                                      {.width = 10.4F, .height = 10.1F, .depth = 1.39F},
                                                      {.width = 3.4F, .height = 21.0F, .depth = 3.4F},
                                                      {.width = 4.4F, .height = 4.7F, .depth = 0.7F},
                                                      {.width = 1.3F, .height = 1.75F, .depth = 0.43F},
                                                      {.width = 1.2F, .height = 3.0F, .depth = 1.2F}}};

Modelled SizeOf(Ornament ornament) { return kModelled.at(static_cast<std::size_t>(ornament)); }

// The four sides of a mass as edges facing out of it.
std::array<Edge, 4> SidesOf(const Mass& mass, int index) {
    return {{{.alongX = true, .line = mass.z1, .a0 = mass.x0, .a1 = mass.x1, .out = 1.0F, .mass = index},
             {.alongX = true, .line = mass.z0, .a0 = mass.x0, .a1 = mass.x1, .out = -1.0F, .mass = index},
             {.alongX = false, .line = mass.x1, .a0 = mass.z0, .a1 = mass.z1, .out = 1.0F, .mass = index},
             {.alongX = false, .line = mass.x0, .a0 = mass.z0, .a1 = mass.z1, .out = -1.0F, .mass = index}}};
}

// The tile just outside (or just inside) an edge at `at` along it.
int TileBy(const Floorplate& plate, const Edge& edge, int at, bool outside) {
    const int step = (edge.out > 0.0F) == outside ? 0 : -1;
    return edge.alongX ? plate.At(at, edge.line + step) : plate.At(edge.line + step, at);
}

}  // namespace

void Builder::AddOrnament(vec3 a, vec3 b, Ornament ornament, PieceKind kind, std::uint8_t facing) {
    const std::size_t before = pieces_.size();
    Add(a, b, kind);
    if (pieces_.size() > before) {
        pieces_.back().ornament = ornament;
        pieces_.back().facing = facing;
    }
}

void Builder::OrnamentAlong(const Edge& edge, float s0, float s1, float y0, float y1, float d0, float d1,
                            Ornament ornament, PieceKind kind) {
    const std::size_t before = pieces_.size();
    AddAlong(edge, s0, s1, y0, y1, d0, d1, kind);
    if (pieces_.size() > before) {
        pieces_.back().ornament = ornament;
        if (edge.alongX) {
            pieces_.back().facing = edge.out > 0.0F ? 0 : 2;
        } else {
            pieces_.back().facing = edge.out > 0.0F ? 1 : 3;
        }
    }
}

void Builder::Ornaments(const Mass* highest) {
    using enum LabStyle;
    if (!p_.ornaments || masses_.empty() || p_.style == Shed || p_.style == Warehouse || p_.style == Factory) {
        return;
    }
    Entrance();
    for (const Mass& mass : masses_) {
        if (mass.kind != MassKind::Block || KitOf(mass) != FacadeKit::Deco) {
            continue;
        }
        Parapets(mass);
        Finials(mass);
    }
    for (const Mass* mass : TopsOf()) {
        if (mass->kind == MassKind::Block && KitOf(*mass) == FacadeKit::Deco) {
            Crowns(*mass, highest);
        }
        if (mass->kind != MassKind::Block || mass->endFloor < 2) {
            continue;
        }
        // Vents along the back of the roof.
        const auto index = static_cast<std::uint32_t>(mass - masses_.data());
        const std::uint32_t count = 1U + (Hash(p_.seed, 700U + index) % 3U);
        const float roof = RoofOf(*mass);
        const auto z = static_cast<float>(mass->z0) + 2.0F;
        floor_ = mass->endFloor - 1;
        for (std::uint32_t vent = 0; vent < count; ++vent) {
            const float x = static_cast<float>(mass->x0) + 3.0F + (static_cast<float>(vent) * 2.6F);
            if (x + 1.0F < static_cast<float>(mass->x1) - 8.0F && z + 1.2F < static_cast<float>(mass->z1)) {
                AddOrnament({x - 0.6F, roof, z - 0.6F}, {x + 0.6F, roof + 3.0F, z + 0.6F}, Ornament::Vent,
                            PieceKind::Clutter, 0);
            }
        }
    }
}

// A stepped portal round the front door, a sunburst in its transom and two
// robot masks watching the street.
void Builder::Entrance() {
    using enum LabStyle;
    if (p_.style == MiniMarket || p_.style == Mall || p_.style == Cinema || p_.style == Theater) {
        return;
    }
    const Mass* front = nullptr;
    for (const Mass& mass : masses_) {
        if (mass.kind == MassKind::Block && mass.firstFloor == 0 && mass.z1 == p_.lotDepth && mass.endFloor >= 2 &&
            (front == nullptr || mass.x1 - mass.x0 > front->x1 - front->x0)) {
            front = &mass;
        }
    }
    if (front == nullptr || front->x1 - front->x0 < 8) {
        return;
    }
    floor_ = 0;
    const Edge edge{.alongX = true, .line = front->z1, .a0 = front->x0, .a1 = front->x1, .out = 1.0F,
                    .mass = static_cast<int>(front - masses_.data())};
    const Modelled portal = SizeOf(Ornament::Portal);
    const float height = std::min(portal.height, p_.floorHeight * 1.3F);
    const float scale = height / portal.height;
    const float width = portal.width * scale;
    const float middle = static_cast<float>(front->x1 - front->x0) * 0.5F;
    const float d0 = std::max(0.0F, p_.pierDepth - 0.4F);
    const float d1 = d0 + (portal.depth * scale) + 0.2F;
    OrnamentAlong(edge, middle - (width * 0.5F), middle + (width * 0.5F), 0.0F, height, d0, d1, Ornament::Portal,
                  PieceKind::Parapet);
    // The sunburst fills the transom between the door's head and the top step.
    const Modelled sun = SizeOf(Ornament::Sunburst);
    const float transom = height * (0.85F / portal.height);
    const float sunWidth = std::min(2.5F * scale, transom * sun.width / sun.height);
    const float sunHeight = sunWidth * sun.height / sun.width;
    const float sunFloor = height * (3.03F / portal.height);
    const float face = d0 + (0.5F * scale);
    OrnamentAlong(edge, middle - (sunWidth * 0.5F), middle + (sunWidth * 0.5F), sunFloor, sunFloor + sunHeight, face,
                  face + (sun.depth * scale), Ornament::Sunburst, PieceKind::Frame);
    const Modelled mask = SizeOf(Ornament::Mask);
    const float maskScale = 0.8F * scale;
    for (const float side : {-1.0F, 1.0F}) {
        const float at = middle + (side * ((width * 0.5F) + 0.9F));
        OrnamentAlong(edge, at - (mask.width * maskScale * 0.5F), at + (mask.width * maskScale * 0.5F), height * 0.45F,
                      (height * 0.45F) + (mask.height * maskScale), p_.pierDepth, p_.pierDepth + (mask.depth * maskScale),
                      Ornament::Mask, PieceKind::Fin);
    }
}

// Chevron friezes on the parapets of a roof, and a band over the ground
// floor on the street.
void Builder::Parapets(const Mass& mass) {
    const int index = static_cast<int>(&mass - masses_.data());
    const Floorplate below = PlateAt(mass.endFloor - 1);
    const Floorplate above = PlateAt(mass.endFloor);
    const Modelled tile = SizeOf(Ornament::Chevron);
    const float base = Base(mass.endFloor);
    for (const Edge& edge : SidesOf(mass, index)) {
        const int length = edge.a1 - edge.a0;
        floor_ = mass.endFloor - 1;
        for (int at = 0; at + 2 <= length; at += 2) {
            const int a = edge.a0 + at;
            const bool open = TileBy(below, edge, a, true) < 0 && TileBy(below, edge, a + 1, true) < 0;
            const bool roof = TileBy(above, edge, a, false) < 0 && TileBy(above, edge, a + 1, false) < 0;
            if (open && roof && TileBy(below, edge, a, false) == index) {
                OrnamentAlong(edge, static_cast<float>(at), static_cast<float>(at + 2), base,
                              base + std::max(p_.parapetHeight, 0.4F), p_.slabProjection,
                              p_.slabProjection + tile.depth, Ornament::Chevron, PieceKind::Frame);
            }
        }
        const bool street = edge.alongX && edge.out > 0.0F && edge.line == p_.lotDepth;
        if (street && mass.firstFloor == 0 && mass.endFloor > 2) {
            floor_ = 1;
            const float y = p_.floorHeight;
            for (int at = 0; at + 2 <= length; at += 2) {
                OrnamentAlong(edge, static_cast<float>(at), static_cast<float>(at + 2), y - 0.35F, y + 0.35F,
                              p_.pierDepth, p_.pierDepth + tile.depth, Ornament::Chevron, PieceKind::Frame);
            }
        }
    }
}

// Finials on the corners of a roof that stand free.
void Builder::Finials(const Mass& mass) {
    if (mass.endFloor < 3) {
        return;
    }
    const Floorplate below = PlateAt(mass.endFloor - 1);
    const Floorplate above = PlateAt(mass.endFloor);
    const Modelled finial = SizeOf(Ornament::Finial);
    const float scale = mass.endFloor >= 15 ? 1.5F : 1.0F;
    const float half = finial.width * scale * 0.5F;
    const float roof = RoofOf(mass);
    floor_ = mass.endFloor - 1;
    for (const int cx : {mass.x0, mass.x1 - 1}) {
        for (const int cz : {mass.z0, mass.z1 - 1}) {
            const int ox = cx == mass.x0 ? cx - 1 : cx + 1;
            const int oz = cz == mass.z0 ? cz - 1 : cz + 1;
            if (above.At(cx, cz) >= 0 || below.At(ox, cz) >= 0 || below.At(cx, oz) >= 0 || below.At(ox, oz) >= 0) {
                continue;
            }
            const float x = cx == mass.x0 ? static_cast<float>(mass.x0) + half : static_cast<float>(mass.x1) - half;
            const float z = cz == mass.z0 ? static_cast<float>(mass.z0) + half : static_cast<float>(mass.z1) - half;
            AddOrnament({x - half, roof, z - half}, {x + half, roof + (finial.height * scale), z + half},
                        Ornament::Finial, PieceKind::Frame, 0);
        }
    }
}

// Arched crowns on every face of a tower's top, and a spire on a skyscraper.
void Builder::Crowns(const Mass& mass, const Mass* highest) {
    if (mass.endFloor < 12 || (mass.firstFloor == 0 && &mass != highest)) {
        return;
    }
    const int index = static_cast<int>(&mass - masses_.data());
    const Modelled crown = SizeOf(Ornament::Crown);
    const float roof = RoofOf(mass);
    floor_ = mass.endFloor - 1;
    float tallest = 0.0F;
    for (const Edge& edge : SidesOf(mass, index)) {
        const auto length = static_cast<float>(edge.a1 - edge.a0);
        const float width = std::min(length - 2.0F, 14.0F);
        if (width < 6.0F) {
            continue;
        }
        const float height = width * crown.height / crown.width;
        const float depth = width * crown.depth / crown.width;
        tallest = std::max(tallest, height);
        OrnamentAlong(edge, (length - width) * 0.5F, (length + width) * 0.5F, roof, roof + height, -depth - 0.3F,
                      -0.3F, Ornament::Crown, PieceKind::Frame);
    }
    if (p_.style == LabStyle::Skyscraper && &mass == highest) {
        const Modelled spire = SizeOf(Ornament::Spire);
        const float height = p_.spireHeight + (tallest * 0.7F);
        const float half = std::min(height * spire.width / spire.height,
                                    static_cast<float>(std::min(mass.x1 - mass.x0, mass.z1 - mass.z0)) / 3.0F) *
                           0.5F;
        const float cx = static_cast<float>(mass.x0 + mass.x1) * 0.5F;
        const float cz = static_cast<float>(mass.z0 + mass.z1) * 0.5F;
        AddOrnament({cx - half, roof, cz - half}, {cx + half, roof + height, cz + half}, Ornament::Spire,
                    PieceKind::Frame, 0);
        AddOrnament({cx - 0.3F, roof + height, cz - 0.3F}, {cx + 0.3F, roof + height + 0.6F, cz + 0.3F},
                    Ornament::None, PieceKind::Beacon, 0);
    }
}

}  // namespace kit
}  // namespace mechapunk
