// The OS services, reachable from any screen through os().
#pragma once

#include "core/AppRegistry.h"
#include "core/InputManager.h"
#include "core/ScreenManager.h"
#include "core/SettingsManager.h"
#include "face/FaceEngine.h"
#include "hardware/AudioManager.h"
#include "hardware/DisplayManager.h"
#include "hardware/PowerManager.h"

class System {
public:
    void begin();
    void loop();

    // Interface sound. Respects the UI sounds setting; the volume applies in AudioManager.
    void sound(Tone tone);
    // Applies the settings to the hardware and schedules the save.
    void applySettings(const Settings& settings);
    void restart();
    uint32_t frameMs() const { return _frameMs; }  // Time to draw and send the last frame

    DisplayManager display;
    InputManager input;
    AudioManager audio;
    PowerManager power;
    SettingsManager settings;
    AppRegistry apps;
    ScreenManager screens;
    FaceEngine face;

private:
    void drawBootLogo();
    void bootStep(const char* stage, bool ok);
    void updateFace(uint32_t now);

    int _bootStep = 0;
    bool _bootFailed = false;
    bool _dimmed = false;
    uint32_t _frameAt = 0;
    uint32_t _frameMs = 0;
};

System& os();
