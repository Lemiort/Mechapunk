// What each apartment class gives: its name, how many robots it sleeps and
// how large it is in square metres. It moved out of City.cpp unchanged to
// keep the generation module small.

#include "mechapunk/sim/City.hpp"

#include <cstdint>
#include <string_view>

namespace mechapunk::sim {

std::string_view ApartmentClassName(ApartmentClass kind) noexcept {
    switch (kind) {
        case ApartmentClass::Dorm: return "dorm room";
        case ApartmentClass::Studio: return "studio";
        case ApartmentClass::OneBedroom: return "one-bedroom flat";
        case ApartmentClass::TwoBedroom: return "two-bedroom flat";
        case ApartmentClass::Penthouse: return "penthouse";
        case ApartmentClass::None: break;
    }
    return "";
}

std::uint32_t Sleeps(ApartmentClass kind) noexcept {
    switch (kind) {
        case ApartmentClass::TwoBedroom: return 2;
        case ApartmentClass::Penthouse: return 3;
        case ApartmentClass::None: return 0;
        default: return 1;
    }
}

std::uint32_t AreaOf(ApartmentClass kind) noexcept {
    switch (kind) {
        case ApartmentClass::Dorm: return 34;
        case ApartmentClass::Studio: return 69;
        case ApartmentClass::OneBedroom: return 103;
        case ApartmentClass::TwoBedroom: return 206;
        case ApartmentClass::Penthouse: return 460;
        case ApartmentClass::None: break;
    }
    return 0;
}

}  // namespace mechapunk::sim