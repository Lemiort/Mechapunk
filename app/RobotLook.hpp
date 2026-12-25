#pragma once

// Which parts and fits draw a robot, from the designs of the items it wears
// (task T032, REQ-281; specs/004-animated-robots/research.md R13). Pure CPU.

#include <cstddef>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "RobotAssets.hpp"
#include "RobotCrowds.hpp"

namespace mechapunk {

class RobotLookBook {
public:
    // `loaded` says, part by part in catalogue order, which parts can be
    // drawn. A piece's part number is its place in the catalogue.
    RobotLookBook(const RobotCatalogue& catalogue, std::vector<bool> loaded);

    // The pieces of a robot wearing `designs`: the outfit's body and garments
    // with its own face, jaw, ears and hair. A body part that cannot be drawn
    // gives way to another of the same sort, a garment is left out (FR-029).
    // Empty when the designs make no outfit.
    [[nodiscard]] std::vector<RobotPiece> LookOf(
        std::span<const std::string_view> designs) const;

private:
    void Wear(const std::string& part, const std::string& fit,
              std::vector<RobotPiece>& look) const;

    std::vector<RobotCataloguePart> parts_;
    std::vector<bool> loaded_;
    std::map<std::string, std::size_t, std::less<>> numbers_;
    std::map<std::pair<std::string, std::string>,
             std::vector<RobotCataloguePiece>>
        outfits_;
    std::map<std::string, std::vector<std::string>, std::less<>> designs_;
};

}  // namespace mechapunk
