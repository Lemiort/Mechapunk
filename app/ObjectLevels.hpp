#pragma once

// REQ-294
// The levels of detail the viewer's switch offers: "as in the game", which is
// the level the game's own rule gives at the camera's distance, or one level
// held at every distance (specs/006-object-viewer/data-model.md "Level
// choice"). No graphics card is needed.

#include <optional>
#include <string>
#include <vector>

#include "ModelLoader.hpp"

namespace mechapunk {

inline constexpr int kLevelAsInGame = -1;

// The names of the levels; none for a thing with one level. A building going
// up or opened has one, as in the game.
[[nodiscard]] std::vector<std::string> BuildingLevelNames(bool finished, bool hasSimple);
[[nodiscard]] std::vector<std::string> ViaductLevelNames();
// "level 0" to "level count - 1"; none when there is only one.
[[nodiscard]] std::vector<std::string> NumberedLevelNames(int count);

// What the key L goes to: from "as in the game" through the levels and round.
[[nodiscard]] int NextLevel(int held, int count);

// The game's levels `meters` from the thing, or for a robot `heightPixels`
// tall on screen. `before` is the level it had, as the game keeps it.
[[nodiscard]] int BuildingLevelAtDistance(float meters, std::optional<int> before, bool hasSimple);
[[nodiscard]] int ViaductLevelAtDistance(float meters, std::optional<int> before);
[[nodiscard]] int RobotLevelAtHeight(float heightPixels);
// The level of a still mesh when `allowedError`, in its own units, may show.
[[nodiscard]] int MeshLevelAt(const ModelData& model, float allowedError);

// Makes the mesh's level errors allow only `level`, or its last one, so that
// it is drawn at that level from any distance (research.md R5). Call before
// the mesh is made.
void HoldLevel(ModelData& model, int level);
// Whether the model draws anything at `level`.
[[nodiscard]] bool HasTrianglesAt(const ModelData& model, int level);

}  // namespace mechapunk
