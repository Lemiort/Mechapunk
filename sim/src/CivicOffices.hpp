// The clerks of City Hall: how many places its offices have open.
// REQ-305
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "mechapunk/sim/City.hpp"
#include "mechapunk/sim/Settings.hpp"

namespace mechapunk::sim {

struct ClerkOffice {
    const Room* room{};
    std::uint32_t places{};
};

// Every office of City Hall, in the order of the rooms, with the places open in
// it: one for so many robots, never fewer than the least number nor more than
// the desks, filled office by office. None in a city without a centre. Worked
// out when asked, so nothing of it is saved. The rooms are the city's own.
[[nodiscard]] std::vector<ClerkOffice> ClerkOffices(const City& city, const CivicSettings& settings,
                                                    std::size_t population);

// The hours and the pay of the clerks, kept as City Hall's shift. True when
// that changed it.
bool SetClerkShift(City& city, const CivicSettings& settings);

}  // namespace mechapunk::sim
