// REQ-097
// Where the building kit puts the ornaments modelled in Forma
// (assets/forma/*.forma, exported to assets/models/deco): a portal, a
// sunburst and robot masks at the front door, chevron friezes on the
// parapets and over the ground floor, vents on
// roofs; homes' windows framed with sills and hoods, and air conditioners
// hung all over their walls; offices' clear panoramic glass. Each is a box
// the lab fits the mesh into, turned to face out of its wall. Relief panels
// under the windows are put by Builder::Wall.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

#include "BuildingKitInternal.hpp"

namespace mechapunk {

const char* OrnamentName(Ornament ornament) {
    static constexpr std::array<const char*, kOrnaments> kNames{
        "",      "sunburst", "chevron",     "relief",       "spire",          "portal", "mask",
        "vent",  "window_cross", "window_grid", "window_french", "window_shutter", "aircon",
        "sash_one", "sash_two", "sash_six", "surround", "grille", "window_unit", "box_fan", "brace", "bevel_down", "bevel_up",
        "bed", "bed_single", "sofa", "desk", "chair", "wardrobe", "kitchen", "fridge", "table", "toilet", "shower", "washbasin", "wall_screen", "shop_shelf", "shop_counter", "bench", "plant",
        "workbench", "machine", "rack", "seat_row", "hospital_bed", "door_frame", "door", "clothes_rack", "cafe_table", "stool", "bar_counter", "bar_shelf",
        "food_counter", "emblem", "carton", "bottle", "arcade_cabinet", "charger",
        "carton_open", "goods_can", "goods_pouch", "goods_cup", "goods_case", "shopping_bag", "lift_car", "lift_door"};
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
                                                      {.width = 3.4F, .height = 21.0F, .depth = 3.4F},
                                                      {.width = 4.4F, .height = 4.7F, .depth = 0.7F},
                                                      {.width = 1.3F, .height = 1.75F, .depth = 0.43F},
                                                      {.width = 1.2F, .height = 3.0F, .depth = 1.2F},
                                                      {.width = 1.74F, .height = 1.93F, .depth = 0.41F},
                                                      {.width = 1.7F, .height = 1.8F, .depth = 0.41F},
                                                      {.width = 1.74F, .height = 1.93F, .depth = 0.57F},
                                                      {.width = 1.7F, .height = 1.8F, .depth = 0.45F},
                                                      {.width = 0.8F, .height = 0.75F, .depth = 0.36F},
                                                      {.width = 1.0F, .height = 1.7F, .depth = 0.13F},
                                                      {.width = 1.0F, .height = 1.7F, .depth = 0.13F},
                                                      {.width = 1.0F, .height = 1.7F, .depth = 0.13F},
                                                      {.width = 1.3F, .height = 2.06F, .depth = 0.2F},
                                                      {.width = 1.0F, .height = 1.7F, .depth = 0.05F},
                                                      {.width = 1.0F, .height = 0.72F, .depth = 0.62F},
                                                      {.width = 0.5F, .height = 0.5F, .depth = 0.14F},
                                                      {.width = 0.4F, .height = 1.0F, .depth = 1.0F},
                                                      {.width = 1.0F, .height = 1.0F, .depth = 1.0F},
                                                      {.width = 1.0F, .height = 1.0F, .depth = 1.0F},
                                                      {.width = 1.600F, .height = 1.000F, .depth = 2.100F},
                                                      {.width = 0.950F, .height = 0.900F, .depth = 2.100F},
                                                      {.width = 2.000F, .height = 0.735F, .depth = 0.860F},
                                                      {.width = 1.400F, .height = 1.370F, .depth = 0.650F},
                                                      {.width = 0.480F, .height = 0.930F, .depth = 0.495F},
                                                      {.width = 1.000F, .height = 2.100F, .depth = 0.600F},
                                                      {.width = 2.020F, .height = 2.200F, .depth = 0.620F},
                                                      {.width = 0.700F, .height = 1.950F, .depth = 0.720F},
                                                      {.width = 1.400F, .height = 0.750F, .depth = 0.800F},
                                                      {.width = 0.400F, .height = 0.525F, .depth = 0.660F},
                                                      {.width = 0.900F, .height = 2.075F, .depth = 0.900F},
                                                      {.width = 0.600F, .height = 1.525F, .depth = 0.480F},
                                                      {.width = 1.600F, .height = 0.950F, .depth = 0.040F},
                                                      {.width = 1.800F, .height = 2.000F, .depth = 0.500F},
                                                      {.width = 1.860F, .height = 1.300F, .depth = 0.660F},
                                                      {.width = 1.600F, .height = 0.450F, .depth = 0.450F},
                                                      {.width = 0.690F, .height = 1.370F, .depth = 0.640F},
                                                      {.width = 2.000F, .height = 1.745F, .depth = 0.800F},
                                                      {.width = 1.900F, .height = 2.150F, .depth = 1.340F},
                                                      {.width = 2.700F, .height = 4.000F, .depth = 1.080F},
                                                      {.width = 3.350F, .height = 1.100F, .depth = 0.630F},
                                                      {.width = 0.980F, .height = 1.900F, .depth = 2.200F},
                                                      {.width = 1.060F, .height = 2.280F, .depth = 0.240F},
                                                      {.width = 0.880F, .height = 2.160F, .depth = 0.135F},
                                                      {.width = 1.500F, .height = 1.550F, .depth = 0.550F},
                                                      {.width = 0.700F, .height = 0.760F, .depth = 0.700F},
                                                      {.width = 0.400F, .height = 0.785F, .depth = 0.400F},
                                                      {.width = 3.060F, .height = 1.070F, .depth = 0.720F},
                                                      {.width = 3.000F, .height = 2.200F, .depth = 0.450F},
                                                      {.width = 3.060F, .height = 2.600F, .depth = 0.900F},
                                                      {.width = 11.500F, .height = 11.500F, .depth = 0.605F},
                                                      {.width = 0.520F, .height = 0.408F, .depth = 0.458F},
                                                      {.width = 0.075F, .height = 0.280F, .depth = 0.075F},
                                                      {.width = 0.750F, .height = 1.850F, .depth = 0.780F},
                                                      {.width = 0.800F, .height = 2.100F, .depth = 0.500F},
                                                      {.width = 0.533F, .height = 0.389F, .depth = 0.440F},
                                                      {.width = 0.066F, .height = 0.129F, .depth = 0.064F},
                                                      {.width = 0.084F, .height = 0.150F, .depth = 0.080F},
                                                      {.width = 0.091F, .height = 0.088F, .depth = 0.071F},
                                                      {.width = 0.080F, .height = 0.118F, .depth = 0.067F},
                                                      {.width = 0.157F, .height = 0.463F, .depth = 0.304F},
                                                      {.width = 1.600F, .height = 2.495F, .depth = 1.800F},
                                                      {.width = 0.550F, .height = 2.100F, .depth = 0.040F}}};

// Sash windows, their grilles and surrounds were modelled round an opening
// 1.0 x 1.7 m.
constexpr float kSashWidth = 1.0F;
constexpr float kSashHeight = 1.7F;

// The windows were modelled round an opening 1.4 x 1.6 m whose bottom is
// 0.12 m above the mesh's, with the wall's face 0.21 m in front of the
// mesh's back.
constexpr float kWindowWidth = 1.4F;
constexpr float kWindowHeight = 1.6F;
constexpr float kWindowSill = 0.12F;
constexpr float kWindowFace = 0.21F;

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
    }
    for (const Mass& mass : masses_) {
        if (p_.bevels && mass.ownFacade) {
            Bevels(mass);
        } else {
            Braces(mass);
        }
    }
    // City Hall wears a clock up there, and nothing beside it (REQ-304).
    if (highest != nullptr && highest->endFloor >= 20 && p_.style != CityHall) {
        Beams(*highest);
    }
    for (const Mass* mass : TopsOf()) {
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
    // The widest block on the street, or the one the door is asked for in.
    const auto holdsDoor = [this](const Mass& mass) {
        return p_.doorX && static_cast<float>(mass.x0) < *p_.doorX && *p_.doorX < static_cast<float>(mass.x1);
    };
    const Mass* front = nullptr;
    for (const Mass& mass : masses_) {
        if (mass.kind == MassKind::Block && mass.firstFloor == 0 && mass.z1 == p_.lotDepth && mass.endFloor >= 2 &&
            (front == nullptr || std::pair{holdsDoor(mass), mass.x1 - mass.x0} >
                                     std::pair{holdsDoor(*front), front->x1 - front->x0})) {
            front = &mass;
        }
    }
    if (front == nullptr || front->x1 - front->x0 < 8 || KitOf(*front) == FacadeKit::Panoramic) {
        return;
    }
    floor_ = 0;
    const Edge edge{.alongX = true, .line = front->z1, .a0 = front->x0, .a1 = front->x1, .out = 1.0F,
                    .mass = static_cast<int>(front - masses_.data())};
    const Modelled portal = SizeOf(Ornament::Portal);
    const float height = std::min(portal.height, p_.floorHeight * 1.3F);
    const float scale = height / portal.height;
    const float width = portal.width * scale;
    const float middle = p_.doorX.has_value() ? *p_.doorX - static_cast<float>(front->x0)
                                              : static_cast<float>(front->x1 - front->x0) * 0.5F;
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

// Steel trusses under every overhang: where a block stands out past the
// floor below it, a brace every 5 m from the wall below out to its edge.
void Builder::Braces(const Mass& mass) {
    if (mass.firstFloor == 0 || mass.kind == MassKind::Open) {
        return;
    }
    const int index = static_cast<int>(&mass - masses_.data());
    const Floorplate below = PlateAt(mass.firstFloor - 1);
    const Floorplate here = PlateAt(mass.firstFloor);
    const float base = Base(mass.firstFloor);
    floor_ = mass.firstFloor;
    for (const Edge& edge : SidesOf(mass, index)) {
        const int length = edge.a1 - edge.a0;
        for (int at = 2; at + 1 < length; at += 5) {
            const int a = edge.a0 + at;
            if (TileBy(here, edge, a, false) != index || TileBy(here, edge, a, true) >= 0) {
                continue;  // Not an outside wall of this block here.
            }
            int reach = 0;
            for (int step = 0; step < 10; ++step) {
                const int line = edge.out > 0.0F ? edge.line - 1 - step : edge.line + step;
                const int tile = edge.alongX ? below.At(a, line) : below.At(line, a);
                if (tile >= 0) {
                    reach = step;
                    break;
                }
            }
            if (reach < 2) {
                continue;
            }
            const auto overhang = static_cast<float>(reach);
            const float height = std::min(overhang * 1.1F, p_.floorHeight * 2.0F);
            OrnamentAlong(edge, static_cast<float>(at), static_cast<float>(at) + 0.5F, base - height, base, -overhang,
                          0.0F, Ornament::Brace, PieceKind::Frame);
        }
    }
}

// A megatower's walls slope where they change: a skirt from the lower roof
// up the wall where a block steps in, a sloped underside where a block
// stands out over a narrower floor (up to 3 m of either). Around a machine
// floor the slopes take a whole floor, so it reads as a waist between
// blocks; elsewhere a skirt is low, like a bevelled edge.
void Builder::Bevels(const Mass& mass) {
    if (mass.firstFloor == 0 || mass.kind != MassKind::Block) {
        return;
    }
    const int index = static_cast<int>(&mass - masses_.data());
    const Floorplate below = PlateAt(mass.firstFloor - 1);
    const Floorplate here = PlateAt(mass.firstFloor);
    const float base = Base(mass.firstFloor);
    const bool waist = mass.facade == FacadeKit::Louvres;
    floor_ = mass.firstFloor;
    for (const Edge& edge : SidesOf(mass, index)) {
        const int length = edge.a1 - edge.a0;
        // Each tile: + steps in by n (a skirt), - stands out by n, 0 neither.
        std::vector<int> step(static_cast<std::size_t>(length), 0);
        std::vector<bool> overWaist(static_cast<std::size_t>(length), false);
        for (int at = 0; at < length; ++at) {
            const int a = edge.a0 + at;
            if (TileBy(here, edge, a, false) != index || TileBy(here, edge, a, true) >= 0) {
                continue;
            }
            for (int s = 0; s < 3; ++s) {
                const bool out = edge.out > 0.0F;
                const int lineOut = out ? edge.line + s : edge.line - 1 - s;
                const int lineIn = out ? edge.line - 1 - s : edge.line + s;
                const int tileOut = edge.alongX ? below.At(a, lineOut) : below.At(lineOut, a);
                const int tileIn = edge.alongX ? below.At(a, lineIn) : below.At(lineIn, a);
                if (TileBy(below, edge, a, true) >= 0) {
                    if (tileOut < 0) {
                        break;
                    }
                    step.at(static_cast<std::size_t>(at)) = s + 1;
                } else if (tileIn >= 0) {
                    step.at(static_cast<std::size_t>(at)) = -s;
                    overWaist.at(static_cast<std::size_t>(at)) = MassOf(tileIn).facade == FacadeKit::Louvres;
                    break;
                }
            }
        }
        for (int at = 0; at < length;) {
            const int n = step.at(static_cast<std::size_t>(at));
            int end = at + 1;
            while (end < length && step.at(static_cast<std::size_t>(end)) == n &&
                   overWaist.at(static_cast<std::size_t>(end)) == overWaist.at(static_cast<std::size_t>(at))) {
                ++end;
            }
            const auto s0 = static_cast<float>(at);
            const auto s1 = static_cast<float>(end);
            if (n > 0) {
                const float rise = waist ? p_.floorHeight - p_.slabThickness : std::min(1.2F, 0.5F * static_cast<float>(n));
                OrnamentAlong(edge, s0, s1, base + p_.slabThickness, base + p_.slabThickness + rise, 0.0F,
                              static_cast<float>(n), Ornament::BevelDown, PieceKind::Slab);
            } else if (n < 0) {
                const auto depth = static_cast<float>(-n);
                const float drop = overWaist.at(static_cast<std::size_t>(at)) ? p_.floorHeight : std::min(p_.floorHeight, depth);
                OrnamentAlong(edge, s0, s1, base - drop, base, -depth, 0.0F, Ornament::BevelUp, PieceKind::Slab);
            }
            at = end;
        }
    }
}

// Beams of light from a tower's roof into the sky, ad panels hung on them.
void Builder::Beams(const Mass& highest) {
    if (!p_.neon) {
        return;
    }
    const float roof = RoofOf(highest);
    floor_ = highest.endFloor - 1;
    const std::uint32_t count = 1U + (Hash(p_.seed, 800U) % 2U);
    for (std::uint32_t beam = 0; beam < count; ++beam) {
        const float x = beam == 0 ? static_cast<float>(highest.x0) + 1.5F : static_cast<float>(highest.x1) - 1.5F;
        const float z = static_cast<float>(highest.z0 + highest.z1) * 0.5F;
        const float height = 40.0F + static_cast<float>(Hash(p_.seed, 801U + beam) % 50U);
        AddOrnament({x - 0.25F, roof, z - 0.25F}, {x + 0.25F, roof + height, z + 0.25F}, Ornament::None,
                    PieceKind::Neon, 0);
        for (const float share : {0.45F, 0.8F}) {
            const float y = roof + (height * share);
            AddOrnament({x - 2.0F, y, z - 0.1F}, {x + 2.0F, y + 5.0F, z + 0.1F}, Ornament::None, PieceKind::Sign, 0);
        }
    }
}

// Office glass: clear, flush with the slab edges, in panes of 3 m or more
// between slim mullions.
void Builder::Panorama(const Edge& edge, const Opening& opening, float s0, float s1) {
    const float y0 = slabTop_ + opening.y0;
    const float y1 = slabTop_ + opening.y1;
    const std::vector<float> cuts =
        PaneCuts(opening, s0, s1, static_cast<int>((s1 - s0) / std::max(3.0F, p_.mullionSpacing)));
    const float length = static_cast<float>(edge.a1 - edge.a0);
    for (std::size_t index = 0; index + 1 < cuts.size(); ++index) {
        const float a = cuts[index];
        const float b = cuts[index + 1];
        const std::size_t before = pieces_.size();
        AddAlong(edge, a, b, y0, y1, -0.06F, -0.03F, PieceKind::Panorama);
        if (pieces_.size() > before) {
            // The glass of the edge's first and last panes turns the corner
            // when the floor does not go on past the edge's end. AddAlong lays
            // s along +x or +z, so the edge's start is the pane's low end.
            pieces_.back().cornerLow = index == 0 && a < 1e-3F && OutsideCorner(edge, false);
            pieces_.back().cornerHigh =
                index + 2 == cuts.size() && b > length - 1e-3F && OutsideCorner(edge, true);
            pieces_.back().outward = edge.out > 0.0F ? 1 : -1;
            MarkDoorway(opening, a, b);
        }
        if (index > 0) {
            AddAlong(edge, a - 0.025F, a + 0.025F, y0, y1, -0.07F, 0.0F, PieceKind::Frame);
        }
    }
}

// A home's window framed. Most buildings have sash windows (six over six,
// two over two or one over one, one kind a building) under a stone lintel
// and over a stone sill, with bars on the lowest floors; some have
// casements, steel panes or French doors with their own sill and hood, and
// a shutter down here and there. A wide opening takes steel panes.
void Builder::WindowFrame(const Edge& edge, const Opening& opening, float s0, float s1) {
    const auto column = static_cast<std::uint32_t>(edge.a0 + static_cast<int>(s0)) + (edge.alongX ? 0U : 5000U) +
                        (edge.out > 0.0F ? 0U : 10000U);
    const std::uint32_t pick = Hash(p_.seed, 900U + (column * 31U) + (floor_ * 7919U));
    const float y0 = slabTop_ + opening.y0;
    const float y1 = slabTop_ + opening.y1;
    if (Sashed(s1 - s0)) {
        const std::uint32_t kind = Hash(p_.seed, 901U) % 8U;
        const Ornament sash = kind < 3U ? Ornament::SashSix : kind < 5U ? Ornament::SashTwo : Ornament::SashOne;
        OrnamentAlong(edge, s0, s1, y0, y1, -kWindowFace, SizeOf(sash).depth - kWindowFace, sash, PieceKind::Rail);
        const float sx = (s1 - s0) / kSashWidth;
        const float sy = (y1 - y0) / kSashHeight;
        const float middle = (s0 + s1) * 0.5F;
        const Modelled stone = SizeOf(Ornament::Surround);
        OrnamentAlong(edge, middle - (stone.width * sx * 0.5F), middle + (stone.width * sx * 0.5F), y0 - (0.1F * sy),
                      y0 + (1.96F * sy), -0.06F, stone.depth - 0.06F, Ornament::Surround, PieceKind::Parapet);
        const bool low = floor_ <= 2U;
        if (pick % 100U < (low ? 55U : 3U)) {
            OrnamentAlong(edge, s0, s1, y0, y1, -0.05F, 0.0F, Ornament::Grille, PieceKind::Rail);
        }
        return;
    }
    Ornament ornament = Ornament::WindowCross;
    switch (Hash(p_.seed, 902U) % 3U) {
        case 1: ornament = Ornament::WindowGrid; break;
        case 2: ornament = Ornament::WindowFrench; break;
        default: break;
    }
    if (s1 - s0 > 2.3F) {
        ornament = Ornament::WindowGrid;
    }
    if (pick % 100U < 12U) {
        ornament = Ornament::WindowShutter;
    }
    const Modelled model = SizeOf(ornament);
    const float sx = (s1 - s0) / kWindowWidth;
    const float sy = (opening.y1 - opening.y0) / kWindowHeight;
    const float middle = (s0 + s1) * 0.5F;
    const float bottom = y0 - (kWindowSill * sy);
    OrnamentAlong(edge, middle - (model.width * sx * 0.5F), middle + (model.width * sx * 0.5F), bottom,
                  bottom + (model.height * sy), -kWindowFace, model.depth - kWindowFace, ornament, PieceKind::Frame);
}

// Air conditioners on a home without a plan: most stand in the bottom of
// a raised sash with folding panels to the sides and a bracket under them,
// a few windows have a box fan instead, and some units hang on the wall
// under a window or beside it, now and then with a drain pipe.
void Builder::AirCons(const Edge& edge, const Mass& mass, const std::vector<Opening>& openings) {
    const auto key = static_cast<std::uint32_t>((edge.line * 131) + (edge.a0 * 7) + (edge.alongX ? 3 : 5) +
                                                (edge.out > 0.0F ? 11 : 0));
    const float out = KitOf(mass) == FacadeKit::Deco ? 0.02F : 0.0F;
    const Modelled unit = SizeOf(Ornament::AirCon);
    std::uint32_t index = 0;
    for (const Opening& opening : openings) {
        ++index;
        const std::uint32_t roll = Hash(p_.seed, key + (floor_ * 977U) + (index * 31U));
        if (opening.y0 < 0.5F || static_cast<float>(roll % 1000U) >= p_.clutter * 800.0F) {
            continue;
        }
        const float wide = opening.s1 - opening.s0;
        const float bottom = slabTop_ + opening.y0;
        const float share = static_cast<float>(roll % 1000U) / (p_.clutter * 800.0F);
        if (share < 0.6F && Sashed(wide) && Framed(KitOf(mass), opening)) {
            const Modelled box = SizeOf(Ornament::WindowUnit);
            OrnamentAlong(edge, opening.s0, opening.s1, bottom - 0.3F, bottom - 0.3F + box.height, -kWindowFace,
                          box.depth - kWindowFace, Ornament::WindowUnit, PieceKind::Clutter);
            continue;
        }
        if (share < 0.7F && Sashed(wide) && Framed(KitOf(mass), opening)) {
            const float middle = (opening.s0 + opening.s1) * 0.5F;
            OrnamentAlong(edge, middle - 0.25F, middle + 0.25F, bottom + 0.08F, bottom + 0.58F, -0.19F, -0.05F,
                          Ornament::BoxFan, PieceKind::Clutter);
            continue;
        }
        const float size = 0.85F + (static_cast<float>((roll >> 10U) % 35U) / 100.0F);
        const float width = unit.width * size;
        const float height = unit.height * size;
        const float shift = (static_cast<float>((roll >> 16U) % 100U) / 100.0F) - 0.5F;
        float middle = ((opening.s0 + opening.s1) * 0.5F) + (shift * std::max(0.0F, wide - width));
        float top = slabTop_ + opening.y0 - 0.25F;
        float d0 = out;
        switch (Modern() ? 0U : (roll >> 8U) % 10U) {
            case 6:
            case 7:
                // In the window: a smaller unit standing out of its bottom.
                top = slabTop_ + opening.y0 + (height * 0.7F) + 0.02F;
                d0 = -0.2F;
                break;
            case 8:
                // Beside the window, up by its head.
                middle = opening.s1 + (width * 0.5F) + 0.1F;
                top = slabTop_ + opening.y1;
                break;
            default: break;
        }
        const float scale = d0 < 0.0F ? 0.7F : 1.0F;
        OrnamentAlong(edge, middle - (width * scale * 0.5F), middle + (width * scale * 0.5F), top - (height * scale), top,
                      d0, d0 + (unit.depth * size), Ornament::AirCon, PieceKind::Clutter);
        if ((roll >> 20U) % 3U == 0U && d0 >= 0.0F) {
            const float drop = 0.4F + (static_cast<float>((roll >> 22U) % 10U) * 0.12F);
            const float x = middle + (width * 0.35F);
            AddAlong(edge, x - 0.02F, x + 0.02F, top - height - drop, top - height, d0 + 0.05F, d0 + 0.09F,
                     PieceKind::Clutter);
        }
    }
}

}  // namespace kit

ModelSize ModelSizeOf(Ornament ornament) {
    const auto& size = kit::kModelled.at(static_cast<std::size_t>(ornament));
    const float lift = ornament == Ornament::Toilet ? 0.25F : ornament == Ornament::Washbasin ? 0.35F : 0.0F;
    return {.width = size.width, .height = size.height, .depth = size.depth, .lift = lift};
}

}  // namespace mechapunk
