// REQ-260

#include "ViewerOptions.hpp"

#include <cstddef>

namespace mechapunk {

std::optional<ViewerOptions> ParseViewerOptions(std::span<const std::string_view> arguments) {
    ViewerOptions options;
    for (std::size_t index = 0; index < arguments.size(); index += 2) {
        if (index + 1 >= arguments.size() || arguments[index + 1].empty()) {
            return std::nullopt;
        }
        if (arguments[index] == "--object") {
            options.object = arguments[index + 1];
        } else if (arguments[index] == "--pictures") {
            options.pictures = arguments[index + 1];
        } else {
            return std::nullopt;
        }
    }
    return options;
}

}  // namespace mechapunk
