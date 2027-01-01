#pragma once

// The CPU half of the boot's asset loads (task AH): every file the game
// needs before its first frame that reads as pure CPU work, image decodes
// and model imports, is enqueued on NEE's AsyncAssetLoader and held here by
// role until the main thread consumes it: the renderer builds its textures
// and primitives from these payloads, the city's views build their meshes
// from the models, and the boot loop polls the loader under the loading
// screen. The GL work, the texture uploads and the buffer setup, stays on
// the main thread; nothing here holds a GL handle. The file paths live here
// too, so the boot and the consumers name the same files.

#include <array>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "AsyncAssetLoader.hpp"
#include "FacadeLook.hpp"
#include "ModelLoader.hpp"
#include "Texture.hpp"

namespace mechapunk {

class RobotStore;

// The seven surface textures, by path: the ground, the streets, the
// habitats, the workplaces, the towers, the robots and the highlight.
// Required - the boot ends without one, as the renderer's LoadTexture
// throw does today.
inline constexpr std::array<const char*, 7> kSurfaceTextures{
    "textures/mp_ground.png",
    "textures/mp_street.png",
    "textures/mp_habitat.png",
    "textures/mp_workplace.png",
    "textures/mp_tower.png",
    "textures/mp_robot.png",
    "textures/mp_highlight.png",
};

// The flat normal map every surface leans on. Required like the surfaces.
inline constexpr const char* kFlatNormal = "textures/normal_up.jpg";

// The stems of the ten pattern sets (assets/textures/pbr, scans from Poly
// Haven, CC0): each set's maps are "<stem>_diff.jpg" (sRGB colour),
// "<stem>_nor_gl.jpg" (GL normal) and "<stem>_arm.jpg" (packed occlusion,
// roughness and metallic), as the renderer loads them today. Optional per
// map: a set with a missing map leaves its pattern plain. The meters each
// set covers and how much of its hue shows stay with the renderer's
// pattern table.
inline constexpr std::array<const char*, 10> kPatternStems{
    "concrete", "brick", "roof", "asphalt", "paving", "grass", "floor",
    "fabric", "wood", "cardboard",
};

// The directory of the sixteen posters, joined with SignAdName's file
// names (SignAds.hpp). Optional per file: a missing poster leaves its
// signs' glow.
inline constexpr const char* kPosterDirectory = "textures/ads/";

// The interiors atlas the window panes read their rooms from. Optional: a
// missing atlas leaves the panes plain glass, as today's catch does.
inline constexpr const char* kInteriorsAtlas = "textures/interiors.png";
// The tall halls behind some glass (HallGlass.hpp). Optional too.
inline constexpr const char* kHallsAtlas = "textures/halls.png";

// The facade tiles of simple buildings (FacadeTiles.hpp). Optional: with any
// of the files missing, buildings keep their pieces at any distance.
inline constexpr const char* kFacadeDirectory = "textures/facades/";

// The three primitive models the renderer's first meshes are built from.
// Required - the city cannot be drawn without them.
inline constexpr std::array<const char*, 3> kPrimitiveModels{
    "models/cube.obj",
    "models/normal_plane.obj",
    "models/normal_geosphere.obj",
};

// The path a model in `folder` lives at, relative to the working directory:
// models/<folder>/<name>.obj. The boot enqueues the city's models by it
// (BootAssets.cpp) and the consumers ask the store by it (ModelSet.hpp,
// CityTrains.cpp), so both name the same file.
[[nodiscard]] inline std::string ModelPath(const std::string& folder,
                                           const std::string& name) {
    return std::string("models/") + folder + "/" + name + ".obj";
}

// One pattern set's decoded maps, by file, mirroring the renderer's
// PatternTextures minus the meters and the hue. A set is worn whole or left
// plain: the consumer builds its pattern when all three decoded, and one
// missing map leaves its pattern plain, where today's single try/catch
// would switch every pattern off.
struct PatternImages {
    std::optional<DecodedImage> base;    // <stem>_diff.jpg, sRGB
    std::optional<DecodedImage> normal;  // <stem>_nor_gl.jpg, GL normal
    std::optional<DecodedImage> arm;     // <stem>_arm.jpg, packed arm
};

// One asset that did not load: the file, why, and whether its loss ends the
// boot. The required files (the surfaces, the flat normal and the
// primitives) end it as today's throw does; every other file degrades with
// the warning its failure already drew.
struct BootFailure {
    std::string path;
    std::string reason;
    bool required{};
};

// What the boot prepared: the decoded images by role and the primitives'
// ModelData by path, filled by EnqueueBootAssets as the loader delivers
// them. Declare it before the AsyncAssetLoader that fills it, so the
// workers are joined before the payloads they write are destroyed (the
// loader's rule).
struct BootAssets {
    // The seven surface textures, by path (kSurfaceTextures): required.
    std::map<std::string, DecodedImage> surfaces;
    // The flat normal map (kFlatNormal): required.
    std::optional<DecodedImage> flatNormal;
    // The ten pattern sets, by stem (kPatternStems): optional per map.
    std::map<std::string, PatternImages> patterns;
    // The sixteen posters, by poster index: optional, each the file
    // kPosterDirectory joined with SignAdName(index).
    std::map<int, DecodedImage> posters;
    // The interiors atlas (kInteriorsAtlas): optional.
    std::optional<DecodedImage> interiors;
    std::optional<DecodedImage> halls;  // kHallsAtlas: optional.
    // The facade tiles (kFacadeDirectory): optional.
    FacadeFiles facades;
    // The models by path, relative to the working directory: the three
    // primitives (kPrimitiveModels), required, and the city's - the kit
    // ornaments with their _accent and _soft variants, the robot parts, the
    // metro infrastructure and the train pieces - optional per file, each a
    // file EnqueueBootAssets enqueued (task AH4) that a consumer asks by
    // ModelPath.
    std::map<std::string, ModelData> models;
    // The robot parts, clips and pictures (REQ-281); null when their
    // catalogue cannot be read.
    std::shared_ptr<RobotStore> robots;
    // What failed, in the order the failures landed: every entry names the
    // file and the reason, for the log. The optional ones already drew
    // their warning when they landed.
    std::vector<BootFailure> failures;

    // The first failure of a required file, or nullptr when every required
    // file loaded: the one failure the boot ends on, rethrown as today's
    // LoadTexture throw does.
    [[nodiscard]] const BootFailure* FirstRequiredFailure() const;
    // Throws that failure, naming the file, for main to log and exit on.
    // REQ-220
    void RequireAll() const;
};

// One model from what the boot prepared: nullptr when nothing was prepared
// or the store lacks the path. A consumer builds its mesh from the ModelData
// it finds and falls back to the synchronous import for the one it does not
// (ModelSet.hpp): a failure of the boot's task already drew its warning
// when it landed, so the consumer's fallback draws none.
[[nodiscard]] inline const ModelData* PreparedModel(const BootAssets* prepared,
                                                    const std::string& path) {
    if (prepared == nullptr) {
        return nullptr;
    }
    const auto found = prepared->models.find(path);
    return found == prepared->models.end() ? nullptr : &found->second;
}

// Enqueues every CPU-loadable boot asset on `loader`: one texture task per
// image through DecodeImage, throwing when the file cannot be decoded so
// the failure reaches onDone like any other, and one model task per model -
// the primitives and the city's (ornaments, robot parts, metro pieces,
// trains) - through LoadModelData. Each onDone stores the payload or notes
// the failure, and warns for an optional file; a required file's failure
// reaches the boot as one (FirstRequiredFailure). Call from the main
// thread; the loader's Poll delivers the payloads from there.
void EnqueueBootAssets(AsyncAssetLoader& loader, BootAssets& assets);

}  // namespace mechapunk
