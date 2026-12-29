// Which faces go with what a screen shows. Call these every frame: they change the face by
// themselves every few seconds.
#pragma once

#include "face/Expression.h"
#include "services/Weather.h"

namespace moods {

Expression focusing();
Expression resting();
Expression music();
Expression weather(const Weather& weather);
void nextWeather();  // Changes the weather face now

}  // namespace moods
