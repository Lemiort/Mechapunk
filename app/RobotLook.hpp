#pragma once

// Which parts and fits draw a robot, from the designs of the items it wears
// (task T032, REQ-281; specs/004-animated-robots/research.md R13). Pure CPU.

#include <array>
#include <cstddef>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "RobotAssets.hpp"
#include "RobotCrowds.hpp"
#include "mechapunk/sim/Wardrobe.hpp"

namespace mechapunk {

// The slots of a robot's body and head, as `sim::WardrobeSlot` counts them, and
// the four body styles.
inline constexpr std::size_t kRobotSlots = 9;

// A robot put together part by part (specs/006-object-viewer/data-model.md
// "Look"): one design or none in each slot, and any garments. The names are
// those of `sim::Designs()`.
// REQ-293
struct RobotChoice {
    std::array<std::string_view, kRobotSlots> slots{};
    std::vector<std::string_view> garments;

    [[nodiscard]] std::vector<std::string_view> Worn() const;
};

// Why the game has no robot of this look; all false when it has one.
// REQ-293
struct RobotVerdict {
    bool mixedStyles{};
    bool partMissing{};  // Hair may be left off.
    bool noSuit{};
    bool hairHidden{};
    bool notForNewRobots{};

    [[nodiscard]] bool GameHasIt() const {
        return !(mixedStyles || partMissing || noSuit || hairHidden || notForNewRobots);
    }
};

[[nodiscard]] RobotVerdict JudgeRobot(const RobotChoice& choice);

// The body parts of `style` and the garments of `suit`, with the head given.
[[nodiscard]] RobotChoice ChoiceOf(sim::WardrobeStyle style, const sim::Suit& suit, std::string_view face,
                                   std::string_view jaw, std::string_view ears, std::string_view hair);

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

    // The pieces of any choice. For one that is an outfit they are those of
    // `LookOf`; else every design is drawn, a garment in the fit made for the
    // torso's style and most of the other garments, and a piece of the body is
    // left out only when every outfit of its style with one of the garments
    // worn leaves it out (research.md R7 of specs/006-object-viewer).
    // REQ-293
    [[nodiscard]] std::vector<RobotPiece> PiecesOf(const RobotChoice& choice) const;

private:
    [[nodiscard]] std::string FitFor(const std::string& part, std::string_view style,
                                     std::span<const std::string> worn) const;
    [[nodiscard]] bool HiddenBy(const std::string& part, std::string_view style,
                                std::span<const std::string_view> garments) const;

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
