#pragma once

#include <Arduino.h>
#include "pin_config.h"

// Switches and encoder common connect to GND; all inputs use pull-ups.
namespace InputTest {
struct Button {
    explicit Button(uint8_t inputPin) : pin(inputPin) {}
    uint8_t pin;
    bool reading = false;
    bool pressed = false;
    uint32_t changedAt = 0;

    bool update(uint32_t now) {
        const bool next = digitalRead(pin) == LOW;
        if (next != reading) {
            reading = next;
            changedAt = now;
        }
        if (now - changedAt >= 35 && pressed != reading) {
            pressed = reading;
            return true;
        }
        return false;
    }
};

static Button button{PIN_BUTTON_TEST};
static Button encoderButton{PIN_ENCODER_SW};
static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
static volatile int position = 50;
static volatile uint32_t movement = 0;
static volatile uint32_t edgesA = 0;
static volatile uint32_t edgesB = 0;
static uint8_t previousAB = 0;
static uint32_t lastStepUs = 0;
static bool haveStep = false;
static uint32_t lastMovement = 0;
static uint32_t lastEdgesA = 0;
static uint32_t lastEdgesB = 0;
static uint32_t activeAt = 0;
static bool visible = false;

static void IRAM_ATTR onEncoderChange() {
    portENTER_CRITICAL_ISR(&mux);
    const uint8_t ab = (digitalRead(PIN_ENCODER_A) << 1) |
                       digitalRead(PIN_ENCODER_B);
    if ((previousAB ^ ab) & 2) ++edgesA;
    if ((previousAB ^ ab) & 1) ++edgesB;
    // Count A falling edges instead of requiring four uninterrupted
    // transitions. B's phase at that edge determines the direction.
    if ((previousAB & 2) && !(ab & 2)) {
        const uint32_t nowUs = micros();
        if (!haveStep || nowUs - lastStepUs >= 2000) {
            position += (ab & 1) ? 5 : -5;
            if (position < 0) position = 0;
            if (position > 100) position = 100;
            lastStepUs = nowUs;
            haveStep = true;
            ++movement;
        }
    }
    previousAB = ab;
    portEXIT_CRITICAL_ISR(&mux);
}

static void begin() {
    pinMode(PIN_BUTTON_TEST, INPUT_PULLUP);
    pinMode(PIN_ENCODER_SW, INPUT_PULLUP);
    pinMode(PIN_ENCODER_A, INPUT_PULLUP);
    pinMode(PIN_ENCODER_B, INPUT_PULLUP);
    previousAB = (digitalRead(PIN_ENCODER_A) << 1) | digitalRead(PIN_ENCODER_B);
    attachInterrupt(digitalPinToInterrupt(PIN_ENCODER_A), onEncoderChange, CHANGE);
    attachInterrupt(digitalPinToInterrupt(PIN_ENCODER_B), onEncoderChange, CHANGE);
}

static bool update(uint32_t now) {
    const bool buttonChanged = button.update(now);
    const bool encoderChanged = encoderButton.update(now);
    portENTER_CRITICAL(&mux);
    const uint32_t currentMovement = movement;
    const uint32_t currentEdgesA = edgesA;
    const uint32_t currentEdgesB = edgesB;
    portEXIT_CRITICAL(&mux);
    if (buttonChanged || encoderChanged || currentMovement != lastMovement ||
        currentEdgesA != lastEdgesA || currentEdgesB != lastEdgesB ||
        button.pressed || encoderButton.pressed) {
        activeAt = now;
        visible = true;
    }
    lastMovement = currentMovement;
    lastEdgesA = currentEdgesA;
    lastEdgesB = currentEdgesB;
    if (visible && now - activeAt >= 5000) visible = false;
    return visible;
}

static int value() {
    portENTER_CRITICAL(&mux);
    const int result = position;
    portEXIT_CRITICAL(&mux);
    return result;
}

static void diagnostics(char* text, size_t size) {
    portENTER_CRITICAL(&mux);
    const uint32_t a = edgesA;
    const uint32_t b = edgesB;
    portEXIT_CRITICAL(&mux);
    snprintf(text, size, "A:%d B:%d edges:%lu/%lu",
             digitalRead(PIN_ENCODER_A), digitalRead(PIN_ENCODER_B),
             static_cast<unsigned long>(a), static_cast<unsigned long>(b));
}
} // namespace InputTest
