#include <Arduino.h>
#include <TFT_eSPI.h>

#include "AudioCapture.h"
#include "Visualizer.h"
#include "pin_config.h"
#include "InputTest.h"

namespace {
constexpr uint32_t kButtonDebounceMs = 35;
constexpr uint32_t kCompleteMessageMs = 1500;
constexpr uint32_t kUiRefreshMs = 33;

TFT_eSPI display;
AudioCapture audioCapture;
Visualizer visualizer;

int lastButtonReading = HIGH;
int stableButtonReading = HIGH;
uint32_t buttonChangedAt = 0;
uint32_t completeShownAt = 0;
uint32_t lastUiRefreshAt = 0;
}

void setup()
{
    // Silence DIN before display initialization and its startup delay.
    AudioCapture::silenceSpeaker();
    Serial.begin(115200);

    pinMode(PIN_POWER_ON, OUTPUT);
    digitalWrite(PIN_POWER_ON, HIGH);
    delay(200);

    pinMode(PIN_LCD_BL, OUTPUT);
    digitalWrite(PIN_LCD_BL, HIGH);
    pinMode(PIN_BUTTON_RECORD, INPUT_PULLUP);
    InputTest::begin();

    display.init();
    display.setRotation(3);
    visualizer.begin(display);

    Serial.println();
    Serial.println("MIC VISUALIZER AND VOICE RECORDER");
    Serial.println("Press Button 2 (GPIO 14) to record 3 seconds and play it back.");

    if (!audioCapture.begin()) {
        Serial.println("Audio capture could not start; see the error above.");
    }
}

void loop()
{
    const uint32_t now = millis();
    const bool testingInputs = InputTest::update(now);
    const int buttonReading = digitalRead(PIN_BUTTON_RECORD);
    if (buttonReading != lastButtonReading) {
        buttonChangedAt = now;
        lastButtonReading = buttonReading;
    }

    if (now - buttonChangedAt >= kButtonDebounceMs &&
        buttonReading != stableButtonReading) {
        stableButtonReading = buttonReading;
        if (stableButtonReading == LOW && !audioCapture.startRecording()) {
            Serial.println("RECORDING: Button press ignored; audio is busy or unavailable.");
        }
    }

    AudioSnapshot snapshot = audioCapture.snapshot();
    if (snapshot.state == AudioState::COMPLETE) {
        if (completeShownAt == 0) {
            completeShownAt = now;
        } else if (now - completeShownAt >= kCompleteMessageMs) {
            audioCapture.finishComplete();
            completeShownAt = 0;
            snapshot = audioCapture.snapshot();
        }
    } else {
        completeShownAt = 0;
    }

    if (now - lastUiRefreshAt >= kUiRefreshMs) {
        lastUiRefreshAt = now;
        if (testingInputs) {
            char encoderDiagnostics[64];
            InputTest::diagnostics(encoderDiagnostics, sizeof(encoderDiagnostics));
            visualizer.showInputTest(InputTest::button.pressed,
                                     InputTest::encoderButton.pressed,
                                     InputTest::value(), encoderDiagnostics);
        } else if (snapshot.state == AudioState::IDLE) {
            visualizer.update(snapshot);
        } else {
            visualizer.showRecorder(snapshot);
        }
    }

    delay(1);
}
