// REQ-294
#include "ObjectLevels.hpp"

#include <algorithm>
#include <cstddef>
#include <format>

#include "BuildingLevel.hpp"
#include "RobotAssets.hpp"

namespace mechapunk {
namespace {

std::optional<BuildingLevel> Level(std::optional<int> level) {
    return level ? std::optional{static_cast<BuildingLevel>(*level)} : std::nullopt;
}

}  // namespace

std::vector<std::string> BuildingLevelNames(bool finished, bool hasSimple) {
    if (!finished) {
        return {};
    }
    return hasSimple ? std::vector<std::string>{"full", "medium", "simple"}
                     : std::vector<std::string>{"full", "medium"};
}

std::vector<std::string> ViaductLevelNames() { return {"near", "far"}; }

std::vector<std::string> NumberedLevelNames(int count) {
    std::vector<std::string> names;
    for (int level = 0; count > 1 && level < count; ++level) {
        names.push_back(std::format("level {}", level));
    }
    return names;
}

int NextLevel(int held, int count) { return held + 1 < count ? held + 1 : kLevelAsInGame; }

int BuildingLevelAtDistance(float meters, std::optional<int> before, bool hasSimple) {
    return static_cast<int>(LevelAt(meters, Level(before), hasSimple));
}

// A line changes where the buildings beside it do (TrackCells).
int ViaductLevelAtDistance(float meters, std::optional<int> before) {
    const std::optional<int> had = before ? std::optional{*before == 1 ? 2 : 0} : std::nullopt;
    return BuildingLevelAtDistance(meters, had, true) == static_cast<int>(BuildingLevel::Simple) ? 1 : 0;
}

int RobotLevelAtHeight(float heightPixels) {
    return static_cast<int>(std::ranges::count_if(kRobotLevelSwitchPixels,
                                                  [&](float pixels) { return heightPixels < pixels; }));
}

int MeshLevelAt(const ModelData& model, float allowedError) {
    int level = 0;
    for (std::size_t index = 0; index < model.lods.size(); ++index) {
        if (model.lods[index].error <= allowedError) {
            level = static_cast<int>(index) + 1;
        }
    }
    return level;
}

void HoldLevel(ModelData& model, int level) {
    for (std::size_t index = 0; index < model.lods.size(); ++index) {
        // Level index + 1: always good enough up to the held one, never past it.
        model.lods[index].error = static_cast<int>(index) < level ? 0.0F : 1e30F;
    }
}

bool HasTrianglesAt(const ModelData& model, int level) {
    if (level <= 0 || model.lods.empty()) {
        return true;
    }
    const std::size_t at = std::min(static_cast<std::size_t>(level), model.lods.size()) - 1;
    return std::ranges::any_of(model.lods[at].parts, [](const IndexRange& range) { return range.indexCount > 0; });
}

}  // namespace mechapunk
