// Today's weather from the server and the faces that go with it. No hardware access, so it runs
// in host tests.
#pragma once

#include <stdint.h>

#include "config/AppConfig.h"
#include "face/MoodCycle.h"

constexpr int kColdBelow = 12;  // Degrees Celsius
constexpr int kHotFrom = 28;

struct Weather {
    static constexpr int kParts = 4;  // Morning, noon, evening, night

    int now = 0;  // Degrees Celsius
    int high = 0;
    int low = 0;
    int parts[kParts] = {};
    // The sky right now. Several can be true, or none
    bool clear = false;
    bool clouds = false;
    bool rain = false;
    bool snow = false;
    bool wind = false;
    bool storm = false;
    bool isDay = true;

    int64_t updated = 0;   // When the server got it. This and the next in seconds since 1970, UTC
    int64_t received = 0;  // When the robot got it, by the server's clock
    uint32_t at = 0;       // The same moment by the robot's own clock, in milliseconds

    int64_t time(uint32_t clock) const { return received + (clock - at) / 1000; }
    int64_t age(uint32_t clock) const
    {
        const int64_t age = time(clock) - updated;
        return age < 0 ? 0 : age;
    }
    // False once it is too old or from an earlier day. The server only sends today's weather, so
    // the day it arrived counts.
    bool usable(uint32_t clock) const
    {
        if (received == 0 || age(clock) >= config::kWeatherKeepSeconds) {
            return false;
        }
        for (int hours : config::kUtcOffsets) {
            if ((received + hours * 3600) / 86400 != (time(clock) + hours * 3600) / 86400) {
                return false;
            }
        }
        return true;
    }

    const char* name() const
    {
        if (storm) return "STORM";
        if (snow) return "SNOW";
        if (rain) return "RAIN";
        if (wind) return "WINDY";
        if (clouds) return "CLOUDY";
        if (clear) return isDay ? "SUNNY" : "CLEAR";
        return now < kColdBelow ? "COLD" : now >= kHotFrom ? "HOT" : "MILD";
    }
};

constexpr int kMostWeatherMoods = 9;

// The first of storm, snow, rain, wind, clouds and clear shows most of the time. The others and
// the temperature's own faces come in between.
inline int weatherMoods(const Weather& weather, Mood (&moods)[kMostWeatherMoods])
{
    int count = 0;
    const auto add = [&](Expression face, int weight) {
        moods[count++] = {face, static_cast<uint8_t>(weight)};
    };
    const auto addSky = [&](Expression face, int alone) { add(face, count == 0 ? alone : 2); };
    if (weather.storm) addSky(Expression::Stormy, 6);
    if (weather.snow) addSky(Expression::Snowy, 6);
    if (weather.rain) addSky(Expression::Rainy, 6);
    if (weather.wind) addSky(Expression::Windy, 5);
    if (weather.clouds) addSky(Expression::Cloudy, 5);
    if (weather.clear) addSky(weather.isDay ? Expression::Sunny : Expression::Moonlit, 5);
    const bool plain = count == 0;
    if (weather.now < kColdBelow) {
        add(Expression::Cold, 2);
        add(Expression::Cosy, 2);
    } else if (weather.now >= kHotFrom) {
        add(Expression::Sweating, 2);
        add(Expression::Melting, 2);
    } else if (plain || weather.clear) {
        add(Expression::Idle, plain ? 3 : 1);
        add(Expression::Happy, 1);
        add(Expression::Relaxed, 1);
    } else if (count == 1) {
        add(weather.clouds ? Expression::Idle : Expression::Cloudy, 2);
    }
    return count;
}
