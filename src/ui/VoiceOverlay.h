// Global orange-button recorder. Until the assistant exists it plays the recording back,
// which tests the microphone, the speaker and the button together.
#pragma once

#include "core/InputManager.h"
#include "hardware/DisplayManager.h"

class VoiceOverlay {
public:
    bool isOpen() const { return _phase != Phase::Closed; }
    void onVoice(bool pressed);
    void onInput(InputEvent event);
    void update();
    void render(Canvas& c);

private:
    enum class Phase : uint8_t { Closed, Recording, Playing };

    void close();

    Phase _phase = Phase::Closed;
    uint32_t _errorsBefore = 0;
};
