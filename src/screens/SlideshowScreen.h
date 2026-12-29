// The home screen: slides that the knob turns through in a circle. The face is in the middle, with
// Home to its right and Music to its left.
#pragma once

#include "core/Screen.h"
#include "screens/FocusScreens.h"

class SlideshowScreen : public Screen {
public:
    void onResume() override;
    void onHome() override;
    bool onInput(InputEvent event) override;
    void update(uint32_t now) override;
    void render(Canvas& c) override;
    bool animated() const override;
    bool showsFace() const override { return _slide == kAssistant && !_showStatus; }
    bool showsWeather() const override { return _slide == kWeather; }
    Expression face() const override;

private:
    enum Slide { kAssistant, kHome, kWeather, kCalendar, kNotes, kFocus, kMusic, kSlideCount };

    static bool shown(int slide);
    static int next(int slide, int step);
    static int leftmost(int& count);
    void backToFace();
    void watch() const;
    void turn(int step);
    void slideTo(int slide, int direction);
    void poke();
    void openStatus();
    void renderSlide(Canvas& c);
    void renderStatus(Canvas& c);
    void renderDots(Canvas& c) const;

    FocusScreen _focus;  // Its slide shows what the app shows
    int _slide = kAssistant;
    bool _showStatus = false;
    uint32_t _statusSince = 0;   // Older news about the server doesn't count
    uint32_t _statusAskedAt = 0;
    int _pokes = 0;
    uint32_t _pokedAt = 0;

    // The picture that slides out
    uint16_t* _before = nullptr;
    int _direction = 0;  // 0 when nothing is moving
    uint32_t _turnedAt = 0;
    bool _turned = false;  // The dots show where we are for a moment
};
