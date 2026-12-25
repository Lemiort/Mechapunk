// REQ-281
#include "RobotLook.hpp"

#include <algorithm>
#include <array>
#include <cstdint>

#include "mechapunk/sim/Wardrobe.hpp"

namespace mechapunk {
namespace {

// The catalogue's style names, in `sim::WardrobeStyle` order.
constexpr std::array<std::string_view, 4> kStyles{"Standard", "Heavy", "Light",
                                                  "Feminine"};
// The head parts, of which any number of the same prefix is one sort.
constexpr std::array<std::string_view, 4> kHeadSorts{"Body_Face", "Body_Jaw",
                                                     "Body_Ears", "Body_Hair"};

bool IsHead(const sim::Design& design) {
    using enum sim::WardrobeSlot;
    return design.slot == Face || design.slot == Jaw || design.slot == Ears ||
           design.slot == Hair;
}

const sim::Design* FindDesign(std::string_view name) {
    const auto found =
        std::ranges::find(sim::Designs(), name, &sim::Design::name);
    return found == sim::Designs().end() ? nullptr : &*found;
}

// A body part's name without its style or head number; empty for a garment,
// which has no other of its sort.
std::string SortOf(std::string_view part) {
    for (const std::string_view head : kHeadSorts) {
        if (part.starts_with(head)) {
            return std::string{head};
        }
    }
    if (!part.starts_with("Body_")) {
        return {};
    }
    std::string sort{part};
    for (const std::string_view style : kStyles) {
        if (const std::size_t at = sort.find(style); at != std::string::npos) {
            sort.erase(at, style.size());
        }
    }
    return sort;
}

}  // namespace

RobotLookBook::RobotLookBook(const RobotCatalogue& catalogue,
                             std::vector<bool> loaded)
    : parts_(catalogue.parts), loaded_(std::move(loaded)) {
    loaded_.resize(parts_.size());
    for (std::size_t part = 0; part < parts_.size(); ++part) {
        numbers_[parts_[part].name] = part;
    }
    if (catalogue.outfits) {
        for (const RobotCatalogueOutfit& outfit : *catalogue.outfits) {
            outfits_[{outfit.style, outfit.suit}] = outfit.parts;
        }
    }
    if (catalogue.designs) {
        designs_.insert(catalogue.designs->begin(), catalogue.designs->end());
    }
}

void RobotLookBook::Wear(const std::string& part, const std::string& fit,
                         std::vector<RobotPiece>& look) const {
    const auto named = numbers_.find(part);
    std::size_t number =
        named == numbers_.end() ? parts_.size() : named->second;
    if (number == parts_.size() || !loaded_[number]) {
        const std::string sort = SortOf(part);
        number = 0;
        while (number < parts_.size() &&
               (sort.empty() || !loaded_[number] ||
                SortOf(parts_[number].name) != sort)) {
            ++number;
        }
        if (number == parts_.size()) {
            return;
        }
    }
    const std::vector<std::string>& fits = parts_[number].fits;
    const auto found = std::ranges::find(fits, fit);
    const RobotPiece piece{
        static_cast<std::uint16_t>(number),
        static_cast<std::uint16_t>(
            found == fits.end() ? 0 : found - fits.begin())};
    // A stand-in may be a part the robot wears already.
    if (std::ranges::none_of(look, [&](const RobotPiece& worn) {
            return worn.part == piece.part;
        })) {
        look.push_back(piece);
    }
}

std::vector<RobotPiece> RobotLookBook::LookOf(
    std::span<const std::string_view> designs) const {
    std::vector<RobotPiece> look;
    const auto outfit = sim::FindOutfit(designs);
    if (!outfit) {
        return look;
    }
    const auto listed = outfits_.find(
        {std::string{kStyles[static_cast<std::size_t>(outfit->style)]},
         std::string{outfit->suit->name}});
    if (listed == outfits_.end()) {
        return look;
    }
    // The catalogue's outfit lists the head of the one character it was taken
    // from; the robot has its own.
    for (const RobotCataloguePiece& piece : listed->second) {
        const sim::Design* head = FindDesign(piece.part);
        if (head == nullptr || !IsHead(*head)) {
            Wear(piece.part, piece.fit, look);
        }
    }
    for (const std::string_view name : designs) {
        const sim::Design* design = FindDesign(name);
        const auto parts = designs_.find(name);
        if (design != nullptr && IsHead(*design) && parts != designs_.end()) {
            for (const std::string& part : parts->second) {
                Wear(part, "Any", look);
            }
        }
    }
    return look;
}

}  // namespace mechapunk
