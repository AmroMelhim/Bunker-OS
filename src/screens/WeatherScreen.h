// Today's weather with a face to match. The knob changes the face.
#pragma once

#include "core/Screen.h"

class WeatherScreen : public Screen {
public:
    void onEnter() override;
    void onExit() override;
    bool onInput(InputEvent event) override;
    void render(Canvas& c) override { draw(c); }
    bool showsWeather() const override { return true; }
    Expression face() const override { return mood(); }

    // The same page is a slide of the home screen.
    static void draw(Canvas& c);
    static Expression mood();
};
