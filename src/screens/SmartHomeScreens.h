// The lights and the AC on the home server.
#pragma once

#include "core/Screen.h"
#include "services/DeviceState.h"

class SmartHomeScreen : public Screen {
public:
    void onEnter() override;
    void onExit() override;
    void onPause() override { _editing = false; }
    void onResume() override { onEnter(); }
    bool onInput(InputEvent event) override;
    void render(Canvas& c) override;

private:
    enum Row { kLamp, kBulb, kBrightness, kWarmth, kAc, kRowCount };

    static bool shown(int row);
    void move(int step);
    void press();

    int _row = kLamp;
    bool _editing = false;
    int _choice = 0;
};

class AcScreen : public Screen {
public:
    void onEnter() override;
    bool onInput(InputEvent event) override;
    void render(Canvas& c) override;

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
