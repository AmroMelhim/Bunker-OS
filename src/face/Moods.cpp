#include "face/Moods.h"

#include <Arduino.h>

namespace moods {

namespace {

MoodCycle weatherCycle;

template <int N>
Expression next(MoodCycle& cycle, const Mood (&moods)[N])
{
    return cycle.at(millis(), moods, N, 0, random(1000000));
}

}  // namespace

Expression focusing()
{
    static const Mood kMoods[] = {{Expression::Focused, 3}, {Expression::Reading, 3},
                                  {Expression::Pondering, 2}, {Expression::WorkingOut, 2}};
    static MoodCycle cycle;
    return next(cycle, kMoods);
}

Expression resting()
{
    static const Mood kMoods[] = {{Expression::Coffee, 3}, {Expression::Relaxed, 2},
                                  {Expression::Sleeping, 1}, {Expression::Whistling, 1}};
    static MoodCycle cycle;
    return next(cycle, kMoods);
}

Expression music()
{
    static const Mood kMoods[] = {{Expression::Jamming, 2}, {Expression::Headphones, 3},
                                  {Expression::Singing, 2}, {Expression::Dancing, 2}};
    static MoodCycle cycle;
    return next(cycle, kMoods);
}

Expression weather(const Weather& weather)
{
    Mood moods[kMostWeatherMoods];
    const int count = weatherMoods(weather, moods);
    // Only a change that matters for the faces starts a new one
    uint32_t key = count;
    for (int i = 0; i < count; ++i) {
        key = key * 64 + static_cast<uint32_t>(moods[i].face);
    }
    return weatherCycle.at(millis(), moods, count, key, random(1000000));
}

void nextWeather() { weatherCycle.skip(); }

}  // namespace moods
