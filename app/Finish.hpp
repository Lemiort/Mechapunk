#pragma once

// How a surface reflects light besides its colour: the finishes the game's
// looks pick from. The renderer makes each a metallic-roughness material of
// NEE (MaterialPalette); the looks only name them, so they stay free of the
// renderer and the tests can read them.

#include <cstdint>

namespace mechapunk {

enum class Finish : std::uint8_t {
    Matte,  // concrete, brick, asphalt, fabric: no sheen
    Satin,  // painted steel and plastic, worn by use
    Gloss,  // fresh paint, lacquer, glass, lit tubes
    Metal,  // bare steel: rails, wheels, poles
};

}  // namespace mechapunk
