#pragma once

// REQ-260
// The command line of the viewer
// (specs/006-object-viewer/contracts/viewer-program.md).

#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace mechapunk {

struct ViewerOptions {
    std::string object;              // `--object`; empty: open with a building.
    std::filesystem::path pictures;  // `--pictures`; empty: show a window.
};

inline constexpr const char* kViewerUsage = "usage: mechapunk-buildings [--object <name>] [--pictures <folder>]";

// The arguments after the program's name; none when they are not these.
[[nodiscard]] std::optional<ViewerOptions> ParseViewerOptions(std::span<const std::string_view> arguments);

}  // namespace mechapunk
