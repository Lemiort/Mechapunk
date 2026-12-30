// REQ-281
#include "RobotLook.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <optional>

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

// Whether the choice is exactly an outfit of the game, but for its hair.
std::optional<sim::Outfit> ExactOutfit(const RobotChoice& choice) {
    for (std::size_t slot = 0; slot + 1 < kRobotSlots; ++slot) {
        if (choice.slots[slot].empty()) {
            return std::nullopt;
        }
    }
    const std::vector<std::string_view> worn = choice.Worn();
    const auto outfit = sim::FindOutfit(worn);
    if (!outfit || choice.garments.size() != outfit->suit->garments.size() ||
        !std::ranges::is_permutation(choice.garments, outfit->suit->garments)) {
        return std::nullopt;
    }
    return outfit;
}

// The style of the design in a body slot; empty for none and for the head.
std::string_view StyleOf(std::string_view name) {
    const sim::Design* design = FindDesign(name);
    return design != nullptr && design->style ? kStyles[static_cast<std::size_t>(*design->style)] : std::string_view{};
}

// Whether `word` is the name of a worn part, or of several run together.
bool AllWorn(std::string_view word, std::span<const std::string> worn) {
    if (word.empty()) {
        return true;
    }
    return std::ranges::any_of(worn, [&](const std::string& part) {
        return word.starts_with(part) && AllWorn(word.substr(part.size()), worn);
    });
}

}  // namespace

std::vector<std::string_view> RobotChoice::Worn() const {
    std::vector<std::string_view> worn;
    for (const std::string_view name : slots) {
        if (!name.empty()) {
            worn.push_back(name);
        }
    }
    worn.insert(worn.end(), garments.begin(), garments.end());
    return worn;
}

RobotVerdict JudgeRobot(const RobotChoice& choice) {
    RobotVerdict verdict;
    std::string_view style;
    for (std::size_t slot = 0; slot < kRobotSlots; ++slot) {
        const bool hair = slot == static_cast<std::size_t>(sim::WardrobeSlot::Hair);
        verdict.partMissing = verdict.partMissing || (!hair && choice.slots[slot].empty());
        if (const std::string_view own = StyleOf(choice.slots[slot]); !own.empty()) {
            verdict.mixedStyles = verdict.mixedStyles || (!style.empty() && style != own);
            style = own;
        }
    }
    const auto suit = std::ranges::find_if(sim::Suits(), [&](const sim::Suit& candidate) {
        return candidate.garments.size() == choice.garments.size() &&
               std::ranges::is_permutation(choice.garments, candidate.garments);
    });
    if (suit == sim::Suits().end()) {
        verdict.noSuit = true;
        return verdict;
    }
    // A suit is cut for some styles only.
    verdict.noSuit = !verdict.mixedStyles && std::ranges::none_of(sim::Outfits(), [&](const sim::Outfit& outfit) {
        return outfit.suit == &*suit && kStyles[static_cast<std::size_t>(outfit.style)] == style;
    });
    verdict.hairHidden = !suit->hairAllowed && !choice.slots[static_cast<std::size_t>(sim::WardrobeSlot::Hair)].empty();
    verdict.notForNewRobots = !suit->forNewRobots;
    return verdict;
}

RobotChoice ChoiceOf(sim::WardrobeStyle style, const sim::Suit& suit, std::string_view face, std::string_view jaw,
                     std::string_view ears, std::string_view hair) {
    RobotChoice choice;
    for (const sim::Design& design : sim::Designs()) {
        if (design.slot && design.style == style) {
            choice.slots[static_cast<std::size_t>(*design.slot)] = design.name;
        }
    }
    using enum sim::WardrobeSlot;
    for (const auto& [slot, name] : {std::pair{Face, face}, {Jaw, jaw}, {Ears, ears}, {Hair, hair}}) {
        // The table's own name, which outlives what was passed.
        const sim::Design* design = FindDesign(name);
        choice.slots[static_cast<std::size_t>(slot)] = design == nullptr ? std::string_view{} : design->name;
    }
    choice.garments = suit.garments;
    return choice;
}

// A fit is named by a style and then what it was cut against: "under<part>"
// or "slim<part>".
std::string RobotLookBook::FitFor(const std::string& part, std::string_view style,
                                  std::span<const std::string> worn) const {
    const auto named = numbers_.find(part);
    if (named == numbers_.end()) {
        return {};
    }
    std::string best;
    int bestScore = std::numeric_limits<int>::min();
    for (const std::string& fit : parts_[named->second].fits) {
        int score = 0;
        std::size_t from = 0;
        for (bool first = true; from <= fit.size(); first = false) {
            const std::size_t to = std::min(fit.find('_', from), fit.size());
            std::string_view word = std::string_view{fit}.substr(from, to - from);
            from = to + 1;
            if (first) {
                score += word == style || word == "Any" ? 1000 : 0;
                continue;
            }
            for (const std::string_view against : {"under", "slim"}) {
                if (word.starts_with(against)) {
                    word.remove_prefix(against.size());
                    break;
                }
            }
            // One garment more that is worn counts above any that is not.
            score += AllWorn(word, worn) ? 20 : -1;
        }
        if (score > bestScore) {
            bestScore = score;
            best = fit;
        }
    }
    return best;
}

bool RobotLookBook::HiddenBy(const std::string& part, std::string_view style,
                             std::span<const std::string_view> garments) const {
    return std::ranges::any_of(garments, [&](std::string_view garment) {
        bool any = false;
        for (const sim::Outfit& outfit : sim::Outfits()) {
            if (kStyles[static_cast<std::size_t>(outfit.style)] != style ||
                !std::ranges::contains(outfit.suit->garments, garment)) {
                continue;
            }
            const auto listed = outfits_.find({std::string{style}, std::string{outfit.suit->name}});
            if (listed == outfits_.end()) {
                continue;
            }
            if (std::ranges::contains(listed->second, part, &RobotCataloguePiece::part)) {
                return false;
            }
            any = true;
        }
        return any;
    });
}

std::vector<RobotPiece> RobotLookBook::PiecesOf(const RobotChoice& choice) const {
    if (ExactOutfit(choice)) {
        return LookOf(choice.Worn());
    }
    std::vector<RobotPiece> look;
    const auto partsOf = [this](std::string_view name) -> std::span<const std::string> {
        const auto found = designs_.find(name);
        return found == designs_.end() ? std::span<const std::string>{} : std::span<const std::string>{found->second};
    };
    // The torso's style, else that of another body part worn.
    std::string_view style = StyleOf(choice.slots[static_cast<std::size_t>(sim::WardrobeSlot::Torso)]);
    for (std::size_t slot = 0; slot < kRobotSlots && style.empty(); ++slot) {
        style = StyleOf(choice.slots[slot]);
    }
    if (style.empty()) {
        style = kStyles.front();
    }
    std::vector<std::string> worn;
    for (const std::string_view name : choice.garments) {
        const auto parts = partsOf(name);
        worn.insert(worn.end(), parts.begin(), parts.end());
    }
    // The courier jacket has the hoodie's cut, and so what is under it fits as
    // under the hoodie; no fit is named after the jacket. REQ-328
    std::vector<std::string> cutAs = worn;
    if (std::ranges::contains(worn, "CourierJacket")) {
        cutAs.emplace_back("StreetHoodie");
    }
    for (const std::string_view name : choice.slots) {
        const std::string_view own = StyleOf(name);
        for (const std::string& part : partsOf(name)) {
            if (own.empty() || !HiddenBy(part, own, choice.garments)) {
                // Legs under a narrow skirt have a slimmer fit.
                Wear(part, FitFor(part, style, cutAs), look);
            }
        }
    }
    for (const std::string& part : worn) {
        Wear(part, FitFor(part, style, cutAs), look);
    }
    return look;
}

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
