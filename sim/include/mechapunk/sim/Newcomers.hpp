#pragma once

// REQ-309
// The robots on their way to the city: chosen at midnight, each with a home
// and perhaps a job kept for it, and in the city from the minute its train
// opens its doors (Newcomers.cpp).

#include <cstdint>
#include <expected>
#include <string>
#include <unordered_set>
#include <vector>

#include "mechapunk/sim/Robot.hpp"

namespace mechapunk::sim {

struct WorldState;
class RoomIndex;

struct Newcomer {
    Robot robot;  // As it will be.
    // What it brings: no money of the city before it is there.
    std::int64_t credits{};
    // Its train: the day, and which of the day's.
    Tick day{};
    std::uint32_t train{};
    // Its car, 0 the one nearest the buffers, and its seat there.
    std::uint32_t car{};
    std::uint32_t place{};
};

// The homes nobody else may have: those lived in, and those kept.
[[nodiscard]] std::unordered_set<std::uint64_t> HomesTaken(const WorldState& state);
// Gives all who are expected a seat, from the first train of `day` on, in the
// order of their ids and spread over each day's trains.
void SeatNewcomers(WorldState& state, Tick day);

// How many more a town could take tonight. REQ-318
struct NewcomerRoom {
    // Dorm rooms nobody lives in or is expected in, those being built left out.
    std::int64_t beds{};
    // Open places on all shifts, the builders' of a site included, less those
    // in the city or on their way to it who have no job. Below 0 when more
    // look for work than there is.
    std::int64_t jobs{};
    // Seats nobody has yet on the trains of a day.
    std::int64_t seats{};

    // The least of the three, never below 0.
    [[nodiscard]] std::int64_t Least() const noexcept;
};
[[nodiscard]] NewcomerRoom RoomForNewcomers(const WorldState& state, const RoomIndex& rooms);

// Every one of them has a free home, a job in a room that has it to give, an
// id of its own and a seat of its own on a train to come.
[[nodiscard]] std::expected<void, std::string> ValidateNewcomers(const WorldState& state);

}  // namespace mechapunk::sim
