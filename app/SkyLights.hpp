#pragma once

// REQ-260
// The city's sun and sky light at a time of day, as the game and the viewer
// both set them (CitySky.cpp).

#include "Light.hpp"

namespace mechapunk {

// Points `sun` the way the sun shines and colors it and the sky's fill;
// `overcast` from 0 to 1.
void LightBySky(DirectionalLight& sun, DirectionalLight& skyFill, double minuteOfDay, float overcast);

}  // namespace mechapunk
