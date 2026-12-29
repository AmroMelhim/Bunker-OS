// Today's weather and the faces that go with it. The backend has no weather yet, so the test
// weathers below stand in for it. No hardware access, so it runs in host tests.
#pragma once

#include "face/MoodCycle.h"

struct Weather {
    static constexpr int kParts = 4;  // Morning, noon, evening, night

    const char* name;
    int now;  // Degrees Celsius
    int parts[kParts];
    bool clear, clouds, rain, snow, wind, storm;

    int low() const
    {
        int value = parts[0];
        for (int part : parts) value = part < value ? part : value;
        return value;
    }
    int high() const
    {
        int value = parts[0];
        for (int part : parts) value = part > value ? part : value;
        return value;
    }
};

constexpr Weather kTestWeathers[] = {
    //                                              clear  clouds rain   snow   wind   storm
    {"SUNNY", 24, {17, 24, 22, 16},                 true,  false, false, false, false, false},
    {"HOT", 35, {27, 35, 32, 26},                   true,  false, false, false, false, false},
    {"MILD", 19, {13, 19, 17, 12},                  false, false, false, false, false, false},
    {"CLOUDY", 15, {11, 15, 14, 10},                false, true,  false, false, false, false},
    {"WINDY", 14, {12, 14, 13, 9},                  false, false, false, false, true,  false},
    {"RAIN", 16, {13, 16, 15, 12},                  false, false, true,  false, false, false},
    {"STORM", 18, {17, 18, 16, 13},                 false, false, true,  false, true,  true},
    {"COLD", 5, {1, 5, 3, -1},                      false, false, false, false, false, false},
    {"COLD RAIN", 6, {4, 6, 5, 2},                  false, false, true,  false, false, false},
    {"SNOW", -3, {-6, -3, -4, -8},                  false, false, false, true,  false, false},
};
constexpr int kTestWeatherCount = sizeof(kTestWeathers) / sizeof(kTestWeathers[0]);

constexpr int kColdBelow = 12;
constexpr int kHotFrom = 28;
constexpr int kMostWeatherMoods = 8;

// What falls from the sky shows most of the time. The temperature's own faces come in between.
inline int weatherMoods(const Weather& weather, Mood (&moods)[kMostWeatherMoods])
{
    int count = 0;
    const auto add = [&](Expression face, int weight) {
        moods[count++] = {face, static_cast<uint8_t>(weight)};
    };
    if (weather.storm) add(Expression::Stormy, 6);
    if (weather.rain) add(Expression::Rainy, weather.storm ? 3 : 6);
    if (weather.snow) add(Expression::Snowy, 6);
    if (weather.wind) add(Expression::Windy, weather.storm ? 2 : 5);
    if (weather.clouds) add(Expression::Cloudy, 5);
    if (weather.now < kColdBelow) {
        add(Expression::Cold, 2);
        add(Expression::Cosy, 2);
    } else if (weather.now >= kHotFrom) {
        add(Expression::Sweating, 2);
        add(Expression::Melting, 2);
        if (weather.clear) add(Expression::Sunny, 2);
    } else if (weather.clear) {
        add(Expression::Sunny, 4);
        add(Expression::Happy, 1);
        add(Expression::Relaxed, 1);
    } else if (count == 0) {
        add(Expression::Idle, 3);
        add(Expression::Happy, 1);
        add(Expression::Relaxed, 1);
    } else if (count == 1) {
        add(weather.clouds ? Expression::Idle : Expression::Cloudy, 2);
    }
    return count;
}
