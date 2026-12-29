// Persistent settings. Changes are written to flash after a short quiet period, so turning the
// knob does not wear the flash.
#pragma once

#include <Arduino.h>

#include "focus/FocusTimers.h"

struct Settings {
    uint8_t volume = 60;
    bool muted = false;
    bool uiSounds = true;
    uint8_t brightness = 100;
    bool idleMotion = true;      // Glances and yawns on the home screen
    uint8_t sleepMinutes = 2;    // 0 never sleeps
    FocusLengths focus;
    bool lyrics = false;         // In Music: the lyrics instead of the face
    char acMode[21] = "";        // The AC's last mode other than off
};

class SettingsManager {
public:
    bool begin();
    const Settings& get() const { return _values; }
    void set(const Settings& values);
    void update(uint32_t now);
    void flush();

private:
    Settings _values;
    Settings _saved;
    uint32_t _changedAt = 0;
    bool _ready = false;
    bool _dirty = false;
};
