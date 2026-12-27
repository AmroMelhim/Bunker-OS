// Base class for everything that can be on the navigation stack.
#pragma once

#include "core/InputManager.h"
#include "hardware/DisplayManager.h"

class Screen {
public:
    virtual ~Screen() = default;

    virtual void onEnter() {}   // Pushed onto the stack
    virtual void onExit() {}    // About to be removed from the stack
    virtual void onPause() {}   // Covered by another screen
    virtual void onResume() {}  // Visible again; its state was kept

    // Return false for anything not used. The OS then handles Back and plays the sounds.
    virtual bool onInput(InputEvent event) = 0;
    virtual void update(uint32_t now) { (void)now; }
    virtual void render(Canvas& c) = 0;

    // True while the picture changes without input. Otherwise the screen is redrawn on input
    // and twice a second.
    virtual bool animated() const { return false; }

    // True when the large face is visible, which lets the robot fall asleep on this screen.
    virtual bool showsFace() const { return false; }

    // True to receive the orange button instead of the global voice recorder.
    virtual bool handlesVoice() const { return false; }
};
