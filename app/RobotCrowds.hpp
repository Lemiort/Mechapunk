#pragma once

// The robot crowds (task T011, REQ-277): one NEE InstanceGroup for each part
// and fit, so a robot is one instance in each crowd of the pieces it wears.
// All crowds play one BakedClips built on a stand-in body and carry the same
// level errors (RobotAssets.hpp), so NEE picks one level for all parts of a
// robot (research.md R2). The game leaves small parts out by the robot's
// height on screen before filling the crowds (research.md R3). Choosing what
// each crowd draws needs no graphics card; RobotCrowds itself does.

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <glm/ext/vector_float3.hpp>

#include "BakedClips.hpp"
#include "InstanceGroup.hpp"
#include "Material.hpp"
#include "Mesh.hpp"
#include "ModelLoader.hpp"
#include "RenderQueue.hpp"

namespace mechapunk {

// How long a part stays as its robot gets smaller on screen. The chest stays,
// so a robot too small to have a shape is one dot (NEE makes dots under 4
// pixels, below the lowest threshold here).
enum class RobotPartTier : std::uint8_t {
    Chest,      // always drawn
    Body,       // head, legs, arms and main clothes
    Extremity,  // hands and accessories
    Small,      // ears, jaw, brooch, tie, belts
};

// The heights in pixels below which a tier is left out (research.md R3).
inline constexpr float kRobotBodyPixels = 5.0F;
inline constexpr float kRobotExtremityPixels = 20.0F;
inline constexpr float kRobotSmallPixels = 40.0F;
// Below this height a robot wears the shared fit of every piece but its chest
// instead of its own. Fits mostly differ by less than 10 cm and at most by 17,
// one or two pixels here, and every crowd
// is drawn again for each layer of the sun's shadows, so a hundred robots on
// the square would cost three times the crowds.
// REQ-316
inline constexpr float kRobotOwnFitPixels = 25.0F;

// The tier of a design of the simulation's wardrobe (sim/src/Wardrobe.cpp).
// A name that is not listed is Body, the last to go before the chest.
[[nodiscard]] RobotPartTier RobotPartTierOf(std::string_view design);

[[nodiscard]] bool RobotPartDrawn(RobotPartTier tier, float heightPixels);

// What the height on screen is measured with: the camera, the pixels a unit
// covers at a distance of one unit (NEE's LodSettings), and the sphere and
// height the crowds share, in model space.
struct RobotView {
    glm::vec3 cameraPosition{};
    float pixelsPerUnit{};
    glm::vec3 sphereCenter{};
    float sphereRadius{};
    float boundsHeight{};
    // World units per metre: the models are in metres.
    float scale{1.0F};
};

// The height in pixels of a robot standing at `place`, as NEE's culling
// works it out; very large inside its sphere.
[[nodiscard]] float RobotHeightPixels(const RobotView& view,
                                      const glm::vec3& place);

// One piece a robot wears: a part and one of its fits.
struct RobotPiece {
    std::uint16_t part{};
    std::uint16_t fit{};
};

// One robot to draw: its look, place, heading (radians about +Y, 0 faces
// +Z), clip and time in the clip. The look is borrowed for the call.
struct RobotToDraw {
    std::uint64_t id{};
    std::span<const RobotPiece> look;
    glm::vec3 place{};
    float heading{};
    std::uint32_t clip{};
    float clipSeconds{};
    float scale{1.0F};
    // False when neither it nor its shadow can be seen.
    bool needed{true};
};

// What choosing needs to know of a part.
struct RobotPartShape {
    RobotPartTier tier{RobotPartTier::Body};
    std::size_t fitCount{};
    // The fit all small robots wear it in.
    std::size_t sharedFit{};
};

// The fit of `part` that small robots share, by its place in `fits`. The first,
// but for pieces worn one inside the other whose first fits were not cut to go
// together: there the trousers would vanish in the bodysuit.
// REQ-316
[[nodiscard]] std::size_t SharedFitOf(std::string_view part, std::span<const std::string> fits);

// The instances of every crowd for one frame: one list for each part and
// fit, in part order then fit order.
class RobotCrowdLists {
public:
    explicit RobotCrowdLists(std::span<const RobotPartShape> parts);

    // Replaces the lists, robots in the order of their ids so an instance
    // keeps its index, and with it its dot, from frame to frame. Pieces too
    // small to draw are left out, and so are robots not needed - but for their
    // chests, which become the dots, as long as anyone in the crowd is. Small
    // robots wear the shared fit of every part but the chest. Throws std::out_of_range for a part or fit
    // there is none of.
    void Fill(std::span<const RobotToDraw> robots, const RobotView& view);

    [[nodiscard]] std::size_t Size() const noexcept { return lists_.size(); }
    [[nodiscard]] std::span<const GroupInstance> List(
        std::size_t crowd) const {
        return lists_.at(crowd);
    }
    // The crowd of `piece`. Throws std::out_of_range.
    [[nodiscard]] std::size_t CrowdOf(const RobotPiece& piece) const;

private:
    std::vector<RobotPartShape> parts_;
    std::vector<std::size_t> firstCrowd_;
    std::vector<std::vector<GroupInstance>> lists_;
    std::vector<std::size_t> order_;
    // By crowd: whether anyone in it is needed.
    std::vector<bool> needed_;
};

// One part as the crowds take it: its models, one per fit, its tier and the
// material all its fits are drawn with.
struct RobotCrowdPart {
    std::vector<ModelData> fits;
    RobotPartTier tier{RobotPartTier::Body};
    std::shared_ptr<Material> material;
    std::size_t sharedFit{};
};

// The crowds on the GPU. Create, update and destroy while the OpenGL context
// is current.
class RobotCrowds {
public:
    // `standIn` is the body as large as a dressed robot that the clips are
    // baked on; it gives every crowd the same bounds. It is never drawn, so
    // any material does.
    RobotCrowds(std::shared_ptr<Material> material, ModelData standIn,
                const AnimationSet& animations);

    // Makes the crowds of the next part, one per fit; a part without fits
    // only takes its number.
    void Add(RobotCrowdPart part);

    // Refills the crowds for one frame's view.
    void Update(std::span<const RobotToDraw> robots,
                const glm::vec3& cameraPosition, float pixelsPerUnit,
                float scale = 1.0F);
    // The same for the robots with an outline. They have crowds of their own
    // besides those they are drawn in (research.md R9).
    void UpdateOutlined(std::span<const RobotToDraw> robots,
                        const glm::vec3& cameraPosition, float pixelsPerUnit,
                        float scale = 1.0F);
    // Submits the crowds that have instances.
    void Submit(RenderQueue& queue) const;
    // The crowds to draw an outline round (SelectionOutline.hpp).
    [[nodiscard]] std::vector<InstanceGroupCommand> Outlined() const;

    // What the crowds' robots are measured with. There must be a crowd.
    [[nodiscard]] RobotView ViewFrom(const glm::vec3& cameraPosition,
                                     float pixelsPerUnit,
                                     float scale = 1.0F) const;

    [[nodiscard]] std::size_t CrowdCount() const noexcept {
        return groups_.size();
    }

private:
    // The groups borrow the meshes and the clips, so they are declared last
    // and destroyed first.
    std::vector<std::unique_ptr<Mesh>> meshes_;
    std::unique_ptr<Mesh> standIn_;
    std::shared_ptr<const Material> material_;  // The outlined crowds', never seen.
    std::unique_ptr<BakedClips> clips_;
    std::vector<InstanceGroup> groups_;
    std::vector<RobotPartShape> shapes_;
    std::unique_ptr<RobotCrowdLists> lists_;
    // The outlined crowds by crowd, each made when it is first needed.
    std::map<std::size_t, InstanceGroup> outlined_;
    std::unique_ptr<RobotCrowdLists> outlinedLists_;
};

}  // namespace mechapunk
