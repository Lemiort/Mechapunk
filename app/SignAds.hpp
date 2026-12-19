#pragma once

// Which poster a sign wears (task AG): the kit's signs - rooftop billboards,
// the panels on the beacon beams, blade signs, the storefront and factory
// bands - show ads of the Ozon671 universe instead of a plain glow. SignAd
// picks one of kSignAds posters for a building's n-th sign piece, from the
// piece's box and a hash of the building's seed; the posters are
// assets/textures/ads/<SignAdName> (scripts/make_ad_textures.py).

#include <cstdint>

#include <glm/ext/vector_float3.hpp>

namespace mechapunk {

inline constexpr int kSignAds = 16;  // four artworks in four shapes

// The poster of a building's n-th sign: `a` and `b` two corners of its box.
// The same seed and n always give the same poster.
[[nodiscard]] int SignAd(std::uint64_t seed, std::uint32_t n, glm::vec3 a, glm::vec3 b);
// The poster's texture file name, in order of poster index.
[[nodiscard]] const char* SignAdName(int index);

}  // namespace mechapunk
