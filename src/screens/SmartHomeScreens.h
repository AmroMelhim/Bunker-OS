// The lights and the AC on the home server.
#pragma once

#include "core/Screen.h"
#include "services/DeviceState.h"

class SmartHomeScreen : public Screen {
public:
    void onEnter() override;
    void onExit() override;
    void onResume() override { onEnter(); }
    bool onInput(InputEvent event) override;
    void render(Canvas& c) override;
    bool animated() const override { return true; }

    // The same page without a selection (-1) is a slide of the home screen.
    static void draw(Canvas& c, int selected);

private:
    enum Box { kLamp, kBulb, kAc, kBoxCount };

    static bool shown(int box);
    void press();
    void openOptions();

    int _box = kLamp;
};

// Brightness and warmth
class BulbScreen : public Screen {
public:
    bool onInput(InputEvent event) override;
    void render(Canvas& c) override;
    bool animated() const override { return true; }

private:
    enum Item { kBrightness, kWarmth, kItemCount };

    int _item = kBrightness;
    bool _holding = false;  // The knob changes the value. Nothing is sent before the next press
    int _choice = 0;
};

class AcScreen : public Screen {
public:
    void onEnter() override;
    bool onInput(InputEvent event) override;
    void render(Canvas& c) override;
    bool animated() const override { return true; }

private:
    enum Item { kTemperature, kMode, kFan, kTimer, kItemCount };

    static bool shown(int item);
    void move(int step);
    void press();
    void cancelTimers();

    int _item = kTemperature;
    // While a value is held, the readings from the server don't change it.
    bool _holding = false;
    float _temperature = 0.0f;
    int _choice = 0;
};

class AcTimerScreen : public Screen {
public:
    void onEnter() override;
    bool onInput(InputEvent event) override;
    void render(Canvas& c) override;

private:
    bool _switchOn = false;
    int _minutes = 30;
};
