#pragma once

// How a surface reflects light besides its colour: the finishes the game's
// looks pick from. The renderer makes each a metallic-roughness material of
// NEE (MaterialPalette); the looks only name them, so they stay free of the
// renderer and the tests can read them.

#include <cstddef>
#include <cstdint>

namespace mechapunk {

enum class Finish : std::uint8_t {
    Matte,  // concrete, brick, asphalt, fabric: no sheen
    Satin,  // painted steel and plastic, worn by use
    Gloss,  // fresh paint, lacquer, glass, lit tubes
    Metal,  // bare steel: rails, wheels, poles
    Lacquer,  // a car's doors and mask: semi-gloss paint, no mirror
    CarPaint,  // a car's body: glossy paint that shows the city around it
    Paper,    // cardboard, wrapping paper, print on them
    Wood,     // varnished or painted wood
    Plastic,  // moulded plastic, rubber
    Ceramic,  // glazed: basins, cups
    Count,
};

// What a finish is in NEE's metallic-roughness model.
struct FinishValues {
    float metallic{0.0F};
    float roughness{0.85F};
};
// REQ-204
[[nodiscard]] constexpr FinishValues ValuesOf(Finish finish) {
    switch (finish) {
        case Finish::Matte: return {.metallic = 0.0F, .roughness = 0.85F};
        case Finish::Satin: return {.metallic = 0.0F, .roughness = 0.5F};
        case Finish::Gloss: return {.metallic = 0.0F, .roughness = 0.22F};
        case Finish::Metal: return {.metallic = 1.0F, .roughness = 0.3F};
        case Finish::Lacquer: return {.metallic = 0.0F, .roughness = 0.3F};
        // NEE has no clearcoat: a share of metal stands in for it, lifting
        // the reflection seen head-on from 4% to about a quarter.
        case Finish::CarPaint: return {.metallic = 0.25F, .roughness = 0.2F};
        case Finish::Paper: return {.metallic = 0.0F, .roughness = 0.95F};
        case Finish::Wood: return {.metallic = 0.0F, .roughness = 0.65F};
        case Finish::Plastic: return {.metallic = 0.0F, .roughness = 0.55F};
        case Finish::Ceramic: return {.metallic = 0.0F, .roughness = 0.45F};
        case Finish::Count: break;
    }
    return {};
}

// The screen-space reflections are sharp however rough a surface is, so only
// what is as smooth as glass or polished metal gets them: whole up to the
// first roughness, none from the second. REQ-202
inline constexpr float kMirrorWhole = 0.3F;
inline constexpr float kMirrorNone = 0.45F;

// What a surface is made of, drawn with a scanned texture set (Poly Haven,
// CC0; assets/textures/pbr, see CREDITS.md) at its real size: the look's
// colour stays the surface's colour, the texture adds grain, bumps and
// worn patches. None is a plain colour in its finish: paint, steel, glass,
// inside walls.
enum class Pattern : std::uint8_t {
    None,
    Concrete,      // slabs, parapets, viaducts, piers
    Brick,         // walls
    Roof,          // gravel on flat roofs
    Asphalt,       // roads
    Paving,        // pavements and paths
    Grass,         // parks and verges
    Floor,         // laminate floors inside
    Fabric,        // upholstery: cushions, mattresses, padded seats
    Wood,          // furniture, pallets, benches: the grain along their width
    WoodUpright,   // the same, the grain up: wardrobes, legs, tree trunks
    Cardboard,     // boxes and paper bags, their flutes upright
    Count
};
inline constexpr std::size_t kPatterns = static_cast<std::size_t>(Pattern::Count);

}  // namespace mechapunk
