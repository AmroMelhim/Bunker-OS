// Announces a finished focus session, break or timer over any screen. It waits while the
// microphone records or the assistant is open.
#pragma once

#include "core/InputManager.h"
#include "focus/FocusTimers.h"
#include "hardware/DisplayManager.h"

class AlertOverlay {
public:
    bool visible() const { return _visible; }
    void onInput(InputEvent event);
    bool update(uint32_t now, bool assistantOpen);  // True when it appeared or disappeared
    void render(Canvas& c);

private:
    void close();

    FocusAlert _alert = FocusAlert::None;
    bool _visible = false;
    uint32_t _shownAt = 0;
    uint32_t _chimeAt = 0;
    int _chimes = 0;  // Played so far
};
