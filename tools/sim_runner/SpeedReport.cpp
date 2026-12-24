#include "SpeedReport.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <string>
#include <string_view>

#ifdef _WIN32
// windows.h first: psapi.h needs its types.
#include <windows.h>

#include <psapi.h>
#else
#include <sys/resource.h>
#endif

namespace mechapunk {

namespace {
constexpr std::array<std::string_view, 4> kLabels{"ordinary", "talks", "half hours", "midnight"};
constexpr sim::Tick kTalkMinutes = 10;
constexpr sim::Tick kHalfHour = 30;
}  // namespace

// REQ-270
MinuteKind MinuteKindOf(sim::Tick tick) noexcept {
    const auto minute = sim::MinuteOfDay(tick);
    if (minute == 0) {
        return MinuteKind::Midnight;
    }
    if (minute % kHalfHour == 0) {
        return MinuteKind::HalfHour;
    }
    return minute % kTalkMinutes == 0 ? MinuteKind::Talks : MinuteKind::Ordinary;
}

void SpeedReport::Add(sim::Tick tick, Duration time) noexcept {
    Line& line = lines_[static_cast<std::size_t>(MinuteKindOf(tick))];
    ++line.minutes;
    line.total += time;
    line.worst = std::max(line.worst, time);
}

std::string SpeedReport::Text(const City& city) const {
    std::uint64_t minutes = 0;
    Duration total{};
    for (const Line& line : lines_) {
        minutes += line.minutes;
        total += line.total;
    }
    const auto rate = [](double amount, double by) { return by > 0.0 ? amount / by : 0.0; };
    std::string text = std::format(
        "speed: {} robots, {} buildings, {} stations; {} minutes in {:.3f} s = {:.0f} minutes/s\n",
        city.robots, city.buildings, city.stations, minutes, total.count(),
        rate(static_cast<double>(minutes), total.count()));
    for (std::size_t kind = 0; kind != lines_.size(); ++kind) {
        const Line& line = lines_[kind];
        if (line.minutes == 0) {
            continue;
        }
        text += std::format(
            "  {:<10} {:>7} minutes, mean {:.3f} ms, worst {:.3f} ms, {:.1f}% of the time\n",
            kLabels[kind], line.minutes,
            1000.0 * line.total.count() / static_cast<double>(line.minutes),
            1000.0 * line.worst.count(), 100.0 * rate(line.total.count(), total.count()));
    }
    text += std::format("  made or loaded in {:.3f} s; peak memory {} MB\n", city.made.count(),
                        PeakMemoryBytes() / (1024 * 1024));
    return text;
}

std::uint64_t PeakMemoryBytes() noexcept {
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS counters{};
    if (GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof(counters)) == 0) {
        return 0;
    }
    return counters.PeakWorkingSetSize;
#else
    rusage usage{};
    if (getrusage(RUSAGE_SELF, &usage) != 0) {
        return 0;
    }
#ifdef __APPLE__
    return static_cast<std::uint64_t>(usage.ru_maxrss);  // Bytes there, KB elsewhere.
#else
    return static_cast<std::uint64_t>(usage.ru_maxrss) * 1024;
#endif
#endif
}

}  // namespace mechapunk
