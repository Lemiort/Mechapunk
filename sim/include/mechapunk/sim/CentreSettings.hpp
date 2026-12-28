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

// The timetable of the intercity trains (REQ-308).
struct IntercitySettings {
    std::int64_t trainsPerDay{6};
    // When the first comes to a stand, the minutes from one to the next, and
    // how long each stands.
    std::int64_t firstArrivalMinute{420};
    std::int64_t minutesBetween{180};
    std::int64_t standMinutes{20};

    bool operator==(const IntercitySettings&) const = default;
};

// Life on the central square (REQ-311).
struct SquareSettings {
    // What the heaviest rain leaves of what a visit does for a robot; lighter
    // rain leaves more.
    std::int64_t rainPercent{25};
    // On a dry evening between these minutes of the day a visitor may begin to
    // play: the chance every ten minutes, and how long it plays at most.
    // REQ-312
    std::int64_t performFromMinute{1080};
    std::int64_t performToMinute{1320};
    std::int64_t performStartPercent{25};
    std::int64_t performMinutes{60};
    // The fun of listening, of that of a cinema.
    std::int64_t musicFunPercent{50};
    // How many listeners tip as they leave, and the most they give.
    std::int64_t tipPercent{30};
    std::int64_t maxTip{3};

    bool operator==(const SquareSettings&) const = default;
};

}  // namespace mechapunk::sim
