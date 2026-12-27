// Global speaker volume: a small bar at the top of any screen, including a running recording.
#pragma once

#include "core/InputManager.h"
#include "hardware/DisplayManager.h"

class VolumeOverlay {
public:
    void open(int step);
    void close() { _open = false; }
    bool isOpen() const { return _open; }
    void onInput(InputEvent event);
    bool update(uint32_t now);  // True when it just closed
    void render(Canvas& c);

private:
    void change(int step);

    bool _open = false;
    uint32_t _touchedAt = 0;
};
