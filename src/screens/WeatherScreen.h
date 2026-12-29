// Today's weather with a face to match. The backend has no weather yet, so the knob goes through
// test weathers and a press changes the face.
#pragma once

#include "core/Screen.h"

class WeatherScreen : public Screen {
public:
    bool onInput(InputEvent event) override;
    void render(Canvas& c) override { draw(c); }
    Expression face() const override { return mood(); }

    // The same page is a slide of the home screen.
    static void draw(Canvas& c);
    static Expression mood();
};
