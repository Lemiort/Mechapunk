#pragma once

// The full-size pictures of robots seen up close (tasks T043, T044; REQ-283;
// specs/004-animated-robots/research.md R5). Every part always has its
// half-size pictures. The parts of tall robots on screen get the full-size
// ones, read on worker threads and put into the parts' materials one a frame,
// and lose them again when no such robot wears them. Choosing needs no graphics
// card; RobotPictures itself does.

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include <glm/ext/matrix_float4x4.hpp>

#include "AsyncAssetLoader.hpp"
#include "ColorSpace.hpp"
#include "Material.hpp"
#include "RobotCrowds.hpp"
#include "Texture.hpp"

namespace mechapunk {

// The height in pixels from which a robot's parts want full size, and the one
// below which they no longer do; apart, so a robot near them does not make its
// parts go back and forth.
inline constexpr float kRobotFullPixels = 300.0F;
inline constexpr float kRobotHalfPixels = 250.0F;

// The graphics memory full-size pictures may take, by their size; the driver
// takes about a sixth more. Without them the robots take about 700 MiB, so they
// stay under the 1 GB of SC-004 (measured with mechapunk-robot-trial).
inline constexpr std::size_t kRobotFullBudget = std::size_t{224} << 20U;

// Raises each part's entry in `heights` to the height in pixels of the
// tallest robot that wears it and is inside the view volume.
void TallestWearers(std::span<const RobotToDraw> robots, const RobotView& view,
                    const glm::mat4& viewProjection, std::span<float> heights);

// Which parts have full-size pictures, by their height on screen.
class RobotPictureChoice {
public:
    // `bytes` is what each part's full-size pictures take.
    RobotPictureChoice(std::vector<std::size_t> bytes, std::size_t budget);

    // The tallest first, as long as they fit the budget. A chosen part gives
    // way only to a clearly taller one.
    void Choose(std::span<const float> heights);

    [[nodiscard]] bool Has(std::size_t part) const { return chosen_.at(part); }
    // The chosen parts, in the order they were chosen.
    [[nodiscard]] const std::vector<std::size_t>& Order() const noexcept {
        return order_;
    }

private:
    std::vector<std::size_t> bytes_;
    std::size_t budget_;
    std::vector<bool> chosen_;
    std::vector<std::size_t> order_;
};

// A part's pictures: base colour, normal, ORM, emissive.
struct RobotPictureKind {
    const char* suffix;
    ColorSpace space;
};
inline constexpr std::array<RobotPictureKind, 4> kRobotPictures{
    RobotPictureKind{"_BaseColor.jpg", ColorSpace::Srgb},
    RobotPictureKind{"_Normal.jpg", ColorSpace::Linear},
    RobotPictureKind{"_ORM.jpg", ColorSpace::Linear},
    RobotPictureKind{"_Emissive.jpg", ColorSpace::Srgb}};
using RobotTextures =
    std::array<std::shared_ptr<Texture2D>, kRobotPictures.size()>;

// Puts `texture` where `material` takes the picture `kind`.
void SetRobotPicture(Material& material, std::size_t kind,
                     const std::shared_ptr<Texture2D>& texture);

// One part as the pictures take it.
struct RobotPicturePart {
    std::string name;
    std::shared_ptr<Material> material;
    // The selected robot's; it glows all over, so it has no emissive picture.
    std::shared_ptr<Material> highlight;
    // The half-size pictures; null where the part has none.
    RobotTextures half;
    std::size_t fullBytes{};
};

// Create, update and destroy while the OpenGL context is current.
class RobotPictures {
public:
    // `directory` holds the full-size pictures; `parts` are in catalogue
    // order.
    RobotPictures(std::filesystem::path directory,
                  std::vector<RobotPicturePart> parts,
                  std::size_t budget = kRobotFullBudget);

    // Once a frame, before drawing: `heights` has each part's height on
    // screen, 0 for a part nobody in view wears.
    void Update(std::span<const float> heights);

    // Whether every chosen part has its pictures, or cannot have them.
    [[nodiscard]] bool Settled() const;
    // How many parts have at least one full-size picture.
    [[nodiscard]] std::size_t FullParts() const;
    [[nodiscard]] std::size_t PartCount() const noexcept {
        return parts_.size();
    }

private:
    enum class State : std::uint8_t { Half, Loading, Full, Failed };

    void Put(std::size_t part, std::size_t kind,
             const std::shared_ptr<Texture2D>& texture);
    void Load(std::size_t part, std::size_t kind);

    std::filesystem::path directory_;
    std::vector<RobotPicturePart> parts_;
    RobotPictureChoice choice_;
    std::vector<std::array<State, kRobotPictures.size()>> states_;
    std::size_t loading_{};
    // Last, so its workers end before what their results go to.
    AsyncAssetLoader loader_;
};

}  // namespace mechapunk
