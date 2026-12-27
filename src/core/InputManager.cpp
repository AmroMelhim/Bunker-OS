#include "core/InputManager.h"

#include "config/AppConfig.h"
#include "config/Pins.h"
#include "core/ButtonLogic.h"
#include "core/EncoderDecoder.h"

namespace {

portMUX_TYPE encoderMux = portMUX_INITIALIZER_UNLOCKED;
EncoderDecoder decoder;
volatile int encoderSteps = 0;

void IRAM_ATTR onEncoderChange()
{
    portENTER_CRITICAL_ISR(&encoderMux);
    encoderSteps += decoder.update(digitalRead(pins::kEncoderA), digitalRead(pins::kEncoderB));
    portEXIT_CRITICAL_ISR(&encoderMux);
}

}  // namespace

bool InputManager::begin()
{
    const uint8_t inputs[] = {pins::kEncoderA, pins::kEncoderB, pins::kEncoderSwitch,
                              pins::kOrangeButton, pins::kGreenButton, pins::kRedButton};
    for (uint8_t pin : inputs) {
        pinMode(pin, INPUT_PULLUP);
    }
    delay(2);  // Let the pull-ups settle before the first reading
    decoder.reset(digitalRead(pins::kEncoderA), digitalRead(pins::kEncoderB));

    _queue = xQueueCreate(32, sizeof(InputEvent));
    if (_queue == nullptr) {
        return false;
    }
    attachInterrupt(digitalPinToInterrupt(pins::kEncoderA), onEncoderChange, CHANGE);
    // Polling in its own task keeps presses reliable while the screen is being drawn.
    return xTaskCreatePinnedToCore(taskEntry, "input", 3072, this, 3, nullptr, 1) == pdPASS;
}

bool InputManager::next(InputEvent& event)
{
    return _queue != nullptr && xQueueReceive(_queue, &event, 0) == pdTRUE;
}

void InputManager::send(InputEvent event)
{
    // A lost release would leave a recording running, so that one waits for space.
    xQueueSend(_queue, &event, event == InputEvent::VoiceReleased ? portMAX_DELAY : 0);
}

void InputManager::taskEntry(void* self)
{
    static_cast<InputManager*>(self)->run();
}

void InputManager::run()
{
    struct Mapping {
        Control control;
        uint8_t pin;
        InputEvent shortPress;
        InputEvent longPress;
    };
    static const Mapping kButtons[] = {
        {Control::Encoder, pins::kEncoderSwitch, InputEvent::ConfirmPressed,
         InputEvent::ConfirmLongPressed},
        {Control::Red, pins::kRedButton, InputEvent::BackPressed, InputEvent::BackLongPressed},
        {Control::Green, pins::kGreenButton, InputEvent::ActionPressed,
         InputEvent::ActionLongPressed},
    };
    ButtonLogic logic[] = {{config::kDebounceMs, config::kLongPressMs},
                           {config::kDebounceMs, config::kLongPressMs},
                           {config::kDebounceMs, config::kLongPressMs}};
    ButtonLogic orange(config::kDebounceMs, UINT32_MAX);
    int pendingSteps = 0;

    TickType_t wake = xTaskGetTickCount();
    for (;;) {
        const uint32_t now = millis();
        for (int i = 0; i < 3; ++i) {
            const ButtonLogic::Event event =
                logic[i].update(digitalRead(kButtons[i].pin) == LOW, now);
            _down[static_cast<int>(kButtons[i].control)] = logic[i].isDown();
            if (event == ButtonLogic::kShortPress) {
                send(kButtons[i].shortPress);
            } else if (event == ButtonLogic::kLongPress) {
                send(kButtons[i].longPress);
            }
        }

        const ButtonLogic::Event voice =
            orange.update(digitalRead(pins::kOrangeButton) == LOW, now);
        _down[static_cast<int>(Control::Orange)] = orange.isDown();
        if (voice == ButtonLogic::kDown) {
            send(InputEvent::VoicePressed);
        } else if (voice == ButtonLogic::kShortPress || voice == ButtonLogic::kUp) {
            send(InputEvent::VoiceReleased);
        }

        portENTER_CRITICAL(&encoderMux);
        pendingSteps += encoderSteps;
        encoderSteps = 0;
        portEXIT_CRITICAL(&encoderMux);
        while (abs(pendingSteps) >= config::kEncoderStepsPerEvent) {
            const bool right = (pendingSteps > 0) != config::kEncoderReversed;
            pendingSteps += pendingSteps > 0 ? -config::kEncoderStepsPerEvent
                                             : config::kEncoderStepsPerEvent;
            send(right ? InputEvent::EncoderRight : InputEvent::EncoderLeft);
        }
        vTaskDelayUntil(&wake, pdMS_TO_TICKS(config::kInputPollMs));
    }
}
