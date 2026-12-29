#pragma once

// The special buildings a growing city raises (specs/011-grown-specials): its
// malls, cinemas and theaters by its size, and the kind of its new workplaces.
// Unlike a plain block such a building carries its style from the first night
// and gets all its rooms on the last (`World::FinishSpecialSite`).

#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include "mechapunk/sim/World.hpp"

namespace mechapunk::sim::construction {

// A special building to start: `floors` counts the ground floor.
struct SpecialSite {
    BuildingKind kind{};
    BuildingStyle style{};
    std::uint32_t floors{};
    std::string_view prefix;
};

// Whether a building of this style is a special one: a mall, a cinema, a
// theater, or a workplace of the kinds `kWorkplaceTypes` gives a style.
[[nodiscard]] bool IsSpecial(BuildingStyle style) noexcept;

// The mall, cinema and theater the city is short of, in that order, for the
// first that fits the land to go up: it has fewer than one per
// `city.residentsPerMall` or `city.residentsPerVenue` robots, and of a hall kind
// that is in demand one more. None while one is going up.
// REQ-256 REQ-320
[[nodiscard]] std::vector<SpecialSite> VenueSitesWanted(const WorldState& state, const RoomIndex& rooms);

// The special workplace to raise next, or nothing when a plain one is due: they
// make up the share of the workplaces generation gives them, malls aside. The
// scarcest kind goes up, a draw choosing among equals.
// REQ-320
[[nodiscard]] std::optional<SpecialSite> SpecialWorkplaceWanted(const WorldState& state, Pcg32& random);

}  // namespace mechapunk::sim::construction
