#pragma once

// REQ-294
// What the viewer's level switch shows of the thing on screen
// (specs/006-object-viewer/data-model.md "Level choice").

#include <string>
#include <vector>

namespace mechapunk {

struct LevelInfo {
    std::vector<std::string> names;  // None: the thing has one level.
    int drawn{};
    float meters{};  // Of the camera from the thing.
    std::string note;
};

}  // namespace mechapunk
