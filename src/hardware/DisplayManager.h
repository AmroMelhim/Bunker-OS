// Owns the panel, the off-screen canvas and the backlight. Only the UI loop may use it.
#pragma once

#include <TFT_eSPI.h>

using Canvas = TFT_eSprite;

class DisplayManager {
public:
    DisplayManager();
    bool begin();
    Canvas& canvas() { return _canvas; }
    void present();
    void setBrightness(int percent);

private:
    TFT_eSPI _panel;
    Canvas _canvas;
    int _backlightLevel = 0;  // AW9364 step, 0 (off) to 16
};
