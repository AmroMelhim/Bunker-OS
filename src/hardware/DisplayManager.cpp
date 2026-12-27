#include "hardware/DisplayManager.h"

#include "config/Pins.h"
#include "ui/Theme.h"

namespace {
constexpr int kBacklightSteps = 16;
}

DisplayManager::DisplayManager() : _canvas(&_panel) {}

bool DisplayManager::begin()
{
    pinMode(pins::kPeripheralPower, OUTPUT);
    digitalWrite(pins::kPeripheralPower, HIGH);
    pinMode(pins::kBacklight, OUTPUT);
    digitalWrite(pins::kBacklight, LOW);
    delay(200);  // Panel supply settles before the init sequence

    _panel.init();
    _panel.setRotation(3);
    _panel.fillScreen(theme::kBackground);
    // init() may switch the backlight on; restart from a known state.
    digitalWrite(pins::kBacklight, LOW);
    delay(3);

    _canvas.setColorDepth(16);
    return _canvas.createSprite(theme::kWidth, theme::kHeight) != nullptr;
}

void DisplayManager::present()
{
    _canvas.pushSprite(0, 0);
}

// The AW9364 has 16 levels. It starts at the brightest, and each low pulse moves one step down,
// wrapping back to the brightest after the lowest.
void DisplayManager::setBrightness(int percent)
{
    const int target = constrain((percent * kBacklightSteps + 50) / 100, 1, kBacklightSteps);
    if (_backlightLevel == 0) {
        digitalWrite(pins::kBacklight, HIGH);
        delayMicroseconds(30);
        _backlightLevel = kBacklightSteps;
    }
    const int pulses = (_backlightLevel - target + kBacklightSteps) % kBacklightSteps;
    static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
    portENTER_CRITICAL(&mux);  // A stretched low pulse would switch the driver off
    for (int i = 0; i < pulses; ++i) {
        digitalWrite(pins::kBacklight, LOW);
        delayMicroseconds(1);
        digitalWrite(pins::kBacklight, HIGH);
        delayMicroseconds(1);
    }
    portEXIT_CRITICAL(&mux);
    _backlightLevel = target;
}
