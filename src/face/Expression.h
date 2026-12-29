// Every face the robot can make.
#pragma once

#include <stdint.h>

enum class Expression : uint8_t {
    // What the robot is doing
    Idle, Listening, Thinking, Speaking, Jamming, Sleeping, Waking, Happy, Confused, Annoyed,
    Surprised, Error, Tired, LowBattery, Focused,
    // Antics while it waits
    CrossEyed, Wink, Pondering, Derp, Whistling, Dizzy, EyeRoll, Love, Suspicious, Glitch,
    Bubblegum,
    // Weather
    Cold, Cosy, Rainy, Snowy, Sweating, Melting, Sunny, Cloudy, Windy, Stormy,
    Moonlit,
    // Focus and breaks
    Reading, WorkingOut, Coffee, Relaxed,
    // Music
    Headphones, Singing, Dancing,
    // Calendar and notes
    Planning, Writing,
    Count
};

const char* expressionName(Expression expression);
