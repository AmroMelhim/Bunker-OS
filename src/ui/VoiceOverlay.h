// The global voice assistant. Holding orange opens it over any screen, and closing it returns
// to exactly that screen.
#pragma once

#include "core/InputManager.h"
#include "face/FaceEngine.h"
#include "hardware/DisplayManager.h"
#include "services/AssistantError.h"

class VoiceOverlay {
public:
    bool isOpen() const { return _phase != Phase::Closed; }
    void onVoice(bool pressed);
    void onInput(InputEvent event);
    void update(uint32_t now);
    void render(Canvas& c);
    // The answer is about the weather, so its page is shown while the robot speaks
    bool showsScreen() const { return _aboutWeather && _phase == Phase::Speaking; }

    bool canReplay() const;
    void replay();  // Speaks the last reply again

private:
    enum class Phase : uint8_t { Closed, Listening, Thinking, Speaking, Reading };

    void close();
    void fail(const char* message, Expression expression = Expression::Error);
    void fail(AssistantError error);
    uint32_t readingMs() const;
    void speak();

    Phase _phase = Phase::Closed;
    bool _aboutWeather = false;
    uint32_t _ticket = 0;
    uint32_t _errorsBefore = 0;
    uint32_t _submittedAt = 0;
    uint32_t _timeoutMs = 0;
    uint32_t _readingAt = 0;  // For an answer without sound
};
