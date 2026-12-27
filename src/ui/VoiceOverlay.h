// The global voice assistant. Holding orange opens it over any screen, and closing it returns
// to exactly that screen.
#pragma once

#include "core/InputManager.h"
#include "hardware/DisplayManager.h"

class VoiceOverlay {
public:
    bool isOpen() const { return _phase != Phase::Closed; }
    void onVoice(bool pressed);
    void onInput(InputEvent event);
    void update(uint32_t now);
    void render(Canvas& c);

    bool canReplay() const;
    void replay();  // Speaks the last reply again

private:
    enum class Phase : uint8_t { Closed, Listening, Thinking, Speaking };

    void close();
    void fail(const char* message);
    void speak();

    Phase _phase = Phase::Closed;
    uint32_t _ticket = 0;
    uint32_t _errorsBefore = 0;
    uint32_t _submittedAt = 0;
};
