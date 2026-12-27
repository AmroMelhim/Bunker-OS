// Turns the five physical controls into semantic events. Nothing else reads input GPIOs.
#pragma once

#include <Arduino.h>

enum class InputEvent : uint8_t {
    EncoderLeft,
    EncoderRight,
    ConfirmPressed,
    ConfirmLongPressed,
    BackPressed,
    BackLongPressed,
    ActionPressed,
    ActionLongPressed,
    VoicePressed,
    VoiceReleased
};

enum class Control : uint8_t { Encoder, Red, Green, Orange, Count };

class InputManager {
public:
    bool begin();
    bool next(InputEvent& event);
    bool isDown(Control control) const { return _down[static_cast<int>(control)]; }

private:
    static void taskEntry(void* self);
    void run();
    void send(InputEvent event);

    QueueHandle_t _queue = nullptr;
    volatile bool _down[static_cast<int>(Control::Count)] = {};
};
