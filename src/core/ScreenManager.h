// Navigation stack, overlays, toasts and input routing.
#pragma once

#include <memory>
#include <vector>

#include "core/Screen.h"
#include "ui/AlertOverlay.h"
#include "ui/VoiceOverlay.h"
#include "ui/VolumeOverlay.h"

class ScreenManager {
public:
    void begin(std::unique_ptr<Screen> home);

    void push(std::unique_ptr<Screen> screen);
    void pop();     // Does nothing on the home screen
    void goHome();
    bool openWeather();  // False when there is no weather to show
    VoiceOverlay& voice() { return _voice; }
    bool faceVisible() const
    {
        return !_voice.isOpen() && !_alert.visible() && _stack.back()->showsFace();
    }
    // The face that the open screen wants
    Expression mood() const
    {
        return _voice.isOpen() || _alert.visible() ? Expression::Count : _stack.back()->face();
    }
    int depth() const { return static_cast<int>(_stack.size()); }

    void showVolume(int step = 0);
    void toast(const char* message);
    void invalidate() { _dirty = true; }

    void handle(InputEvent event);
    void update(uint32_t now);
    bool needsRender(uint32_t now) const;
    void render(Canvas& c, uint32_t now);

private:
    void applyNavigation();

    std::vector<std::unique_ptr<Screen>> _stack;
    // Screens removed during their own input handler stay alive until the handler returns.
    std::vector<std::unique_ptr<Screen>> _removed;
    VolumeOverlay _volume;
    VoiceOverlay _voice;
    AlertOverlay _alert;
    char _toast[40] = "";
    uint32_t _toastUntil = 0;
    uint32_t _renderedAt = 0;
    bool _dirty = true;
};
