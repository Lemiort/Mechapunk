#pragma once

// REQ-308
// The intercity line: two tracks of its own, straight and level at 14 m, from
// the buffers in the central station south along the strip kept for them
// (Centre.hpp), with a crossover each way outside the hall so that trains use
// both platforms in turn. The simulation reads whole minutes only; where a
// train is between them is for the view.

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

#include "mechapunk/sim/Guideway.hpp"

namespace mechapunk::sim {

struct City;
struct IntercitySettings;

// Saved with the city, together with the station. The guideway is of the
// metro's type but no part of the metro: nothing plans or times lines on it.
// Its two platforms, east and west, are where the middle of a train stops.
struct IntercityLine {
    Guideway track;
    std::uint32_t platformMeters{80};

    bool operator==(const IntercityLine&) const = default;
};

inline constexpr std::uint32_t kIntercityPlatformMeters = 80;
// The tracks' middles lie this far east and west of the strip's.
inline constexpr std::int32_t kIntercityTrackMeters = 5;
// From the middle of the station's lot north to the buffers, and south to the
// middle of a train at its platform.
inline constexpr std::int32_t kIntercityBufferMeters = 24;
inline constexpr std::int32_t kIntercityStopMeters = 16;
// Its speed out on the line, and how far from the stop it brakes evenly.
inline constexpr std::uint32_t kIntercityMetersPerMinute = 1000;
inline constexpr std::uint32_t kIntercityBrakeMeters = 800;
// No run between the far end and a platform takes longer than this.
inline constexpr std::uint32_t kIntercityRunMinutes = 6;

// The line of a city whose centre has a station's lot.
[[nodiscard]] IntercityLine LayIntercity(const City& city);

// The minutes of the day trains come to a stand, in order. A train that could
// not be gone again by midnight does not run.
[[nodiscard]] std::vector<std::uint32_t> IntercityArrivals(const IntercitySettings& settings);

// REQ-309
// The seats of each car, from the one nearest the buffers: rows of three.
inline constexpr std::array<std::uint32_t, 4> kIntercitySeats{27, 30, 30, 27};
inline constexpr std::uint32_t kIntercityRowSeats = 3;
// Which of a car's two doors one leaves by: 0 the one toward its cab.
[[nodiscard]] std::uint32_t IntercityDoorOf(std::uint32_t car, std::uint32_t place);
// The way from a seat to the floor of the station's hall, in meters: longer for
// those who let the rows nearer the door go first.
[[nodiscard]] std::uint32_t AlightMeters(std::uint32_t car, std::uint32_t place);

// The doors open and close in this many minutes; nobody sets off through them
// before they are open.
inline constexpr double kIntercityDoorMinutes = 0.4;

struct IntercityTrain {
    enum class Phase : std::uint8_t { Arriving, Standing, Leaving };

    std::uint32_t train{};     // Of the day, from 0.
    std::uint32_t platform{};  // 0 east, 1 west: in turn.
    Phase phase{Phase::Arriving};
    // Where its middle is along its way (IntercityWay), and how far its doors
    // are open, 0 to 1.
    double alongMm{};
    double doors{};
};

// The moves of a train to its platform, up to the buffers, or away from them.
[[nodiscard]] std::vector<TrackMove> IntercityWay(std::uint32_t platform, bool leaving);

// The train on the line at a minute of the day; the settings' ranges leave
// room for one at a time.
[[nodiscard]] std::optional<IntercityTrain> IntercityTrainAt(const IntercityLine& line,
                                                             const IntercitySettings& settings,
                                                             double minuteOfDay);

}  // namespace mechapunk::sim
