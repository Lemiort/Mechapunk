#pragma once

// The settings of the civic centre, part of `SimSettings` (Settings.hpp).

#include <cstdint>

namespace mechapunk::sim {

// The clerks of City Hall (REQ-305).
struct CivicSettings {
    // One clerk for so many robots, at least so many clerks, at most the desks.
    std::int64_t robotsPerClerk{100};
    std::int64_t minClerks{2};
    // Credits a shift, from the next midnight on.
    std::int64_t clerkWage{110};

    bool operator==(const CivicSettings&) const = default;
};

}  // namespace mechapunk::sim
