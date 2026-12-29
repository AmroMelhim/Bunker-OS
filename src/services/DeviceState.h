// What the server says about the lights, the AC and the music, and what a command changes in it.
// No hardware access, so it runs in host tests. Times are in milliseconds since the start.
#pragma once

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum class DeviceError : uint8_t {
    None, NoServer, NoAnswer, BadToken, NotConfigured, NoSong, NoLyrics, Unavailable, Refused,
    Stopped, Other
};

// Low, medium and high. Unknown until the robot has sent one, as the bulb can't be read.
enum class Level : uint8_t { Low, Medium, High, Unknown };
constexpr int kLevelCount = 3;

inline const char* levelId(Level level)
{
    return level == Level::Low ? "low" : level == Level::Medium ? "medium" : "high";
}

// A list of modes or fan speeds, in the server's order.
struct NameList {
    static constexpr int kMost = 12;
    static constexpr int kNameSize = 21;  // The server accepts at most 20 characters
    char names[kMost][kNameSize] = {};
    int count = 0;

    void add(const char* name)
    {
        if (count < kMost && name[0] != '\0' && strlen(name) < kNameSize) {
            snprintf(names[count++], kNameSize, "%s", name);
        }
    }
    int find(const char* name) const
    {
        for (int i = 0; i < count; ++i) {
            if (strcmp(names[i], name) == 0) {
                return i;
            }
        }
        return -1;
    }
};

struct SwitchTime {
    bool running = false;
    uint32_t at = 0;

    // Rounded up, so "1" is the last minute. 0 when it isn't running.
    int minutesLeft(uint32_t now) const
    {
        const int32_t left = static_cast<int32_t>(at - now);
        return !running || left <= 0 ? 0 : (left + 59999) / 60000;
    }
    void start(uint32_t now, int64_t ms)
    {
        running = ms > 0;
        at = now + static_cast<uint32_t>(ms);
    }
};

struct AcState {
    char mode[NameList::kNameSize] = "";
    char fan[NameList::kNameSize] = "";
    NameList modes;
    NameList fans;
    // NAN when the server has no value, which is normal in some modes
    float temperature = NAN;
    float room = NAN;
    float lowest = NAN;
    float highest = NAN;
    float step = NAN;
    SwitchTime onTimer;
    SwitchTime offTimer;

    bool off() const { return strcmp(mode, "off") == 0; }
    // False while the server can't reach the AC, which gives a mode like "unavailable"
    bool known() const { return modes.find(mode) >= 0; }
    bool adjustable() const
    {
        return !isnan(temperature) && !isnan(lowest) && !isnan(highest) && highest > lowest &&
               step > 0.0f;
    }
    // The next temperature on the server's scale, within its range.
    float stepped(float from, bool up) const
    {
        const float position = (from - lowest) / step;
        const float next = up ? floorf(position + 1.01f) : ceilf(position - 1.01f);
        const float value = lowest + next * step;
        return value < lowest ? lowest : value > highest ? highest : value;
    }
};

struct HomeState {
    bool hasLamp = false;
    bool lampOn = false;
    bool hasBulb = false;
    bool bulbOn = false;
    bool hasAc = false;
    AcState ac;
    // The last ones the robot sent
    Level brightness = Level::Unknown;
    Level warmth = Level::Unknown;
};

struct MediaState {
    bool playing = false;
    uint64_t song = 0;  // Identifies title and artist. 0 when there is no song
    char title[96] = "";
    char artist[128] = "";
    float position = NAN;  // Seconds, at the moment "at"
    float duration = NAN;
    uint32_t at = 0;
    int volume = -1;  // Of the speaker, 0 to 100. -1 until the server or the robot has set one

    float positionAt(uint32_t now) const
    {
        const float moved = playing ? static_cast<int32_t>(now - at) / 1000.0f : 0.0f;
        const float value = position + moved;
        return !isnan(duration) && value > duration ? duration : value;
    }
    void stopAt(uint32_t now)
    {
        position = positionAt(now);
        at = now;
        playing = false;
    }
    // Replies arrive with a varying delay. Small differences are followed gently, so the lyrics
    // don't jump back and forth between two lines.
    void follow(const MediaState& before)
    {
        if (volume < 0) {
            volume = before.volume;  // The server doesn't tell it
        }
        if (song != before.song || !playing || !before.playing) {
            return;
        }
        const float expected = before.positionAt(at);
        const float difference = position - expected;
        if (fabsf(difference) < 0.8f) {
            position = expected + difference * 0.3f;
        }
    }
};

// FNV-1a over title and artist, so songs can be compared in any script.
inline uint64_t songId(const char* title, const char* artist)
{
    if (title[0] == '\0' && artist[0] == '\0') {
        return 0;
    }
    uint64_t hash = 14695981039346656037ULL;
    for (const char* text : {title, "\n", artist}) {
        for (; *text != '\0'; ++text) {
            hash = (hash ^ static_cast<uint8_t>(*text)) * 1099511628211ULL;
        }
    }
    return hash == 0 ? 1 : hash;
}

struct DeviceCommand {
    enum class Kind : uint8_t {
        Lamp, Bulb, Brightness, Warmth, Mode, Temperature, Fan, TimerOn, TimerOff, TimerCancel,
        Playback, Next, Previous, Volume
    };
    Kind kind = Kind::Lamp;
    bool on = false;  // Also: resume rather than pause
    Level level = Level::Unknown;
    float temperature = 0.0f;
    int minutes = 0;
    int volume = 0;
    char name[NameList::kNameSize] = "";
    uint32_t at = 0;  // When the button was pressed

    bool music() const { return kind >= Kind::Playback; }

    // A newer command of the same kind makes this one pointless, except for skipping songs.
    bool replaces(const DeviceCommand& other) const
    {
        return kind == other.kind && kind != Kind::Next && kind != Kind::Previous;
    }

    void applyTo(HomeState& home) const
    {
        switch (kind) {
            case Kind::Lamp: home.lampOn = on; break;
            case Kind::Bulb: home.bulbOn = on; break;
            case Kind::Brightness:
                home.brightness = level;
                home.bulbOn = true;
                break;
            case Kind::Warmth:
                home.warmth = level;
                home.bulbOn = true;
                break;
            case Kind::Mode: snprintf(home.ac.mode, sizeof(home.ac.mode), "%s", name); break;
            case Kind::Temperature: home.ac.temperature = temperature; break;
            case Kind::Fan: snprintf(home.ac.fan, sizeof(home.ac.fan), "%s", name); break;
            case Kind::TimerOn: home.ac.onTimer.start(at, minutes * 60000LL); break;
            case Kind::TimerOff: home.ac.offTimer.start(at, minutes * 60000LL); break;
            case Kind::TimerCancel:
                home.ac.onTimer.running = false;
                home.ac.offTimer.running = false;
                break;
            default: break;
        }
    }

    void applyTo(MediaState& media) const
    {
        if (kind == Kind::Playback && on != media.playing) {
            media.stopAt(at);
            media.playing = on;
        }
        if (kind == Kind::Volume) {
            media.volume = volume;
        }
    }
};
