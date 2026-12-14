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
};

// What a surface is made of, drawn with a scanned texture set (Poly Haven,
// CC0; assets/textures/pbr, see CREDITS.md) at its real size: the look's
// colour stays the surface's colour, the texture adds grain, bumps and
// worn patches. None is a plain colour: painted steel and train bodies are
// smooth paint, their finish alone.
enum class Pattern : std::uint8_t {
    None,
    Concrete,      // slabs, parapets, viaducts, piers
    Brick,         // walls
    Roof,          // gravel on flat roofs
    Asphalt,       // roads
    Paving,        // pavements and paths
    Grass,         // parks and verges
    BareMetal,     // rails, wheels, running gear, track steel
    Plaster,       // inside walls
    Floor,         // laminate floors inside
    Count
};
inline constexpr std::size_t kPatterns = static_cast<std::size_t>(Pattern::Count);

}  // namespace mechapunk
