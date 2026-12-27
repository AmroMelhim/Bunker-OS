// Every GPIO the firmware uses. Do not write pin numbers anywhere else.
// The display's data pins are in display_setup.h, because TFT_eSPI needs them there.
// GPIO2 is physically faulty on this board and must never be used.
#pragma once

#include <stdint.h>

namespace pins {

// Board
constexpr uint8_t kPeripheralPower = 15;  // Must be HIGH or the display stays dark on battery
constexpr uint8_t kBacklight = 38;        // AW9364 backlight driver, enable input
constexpr uint8_t kSupplySense = 4;       // Board supply through a 1:2 divider (see PowerManager)

// I2S bus shared by the INMP441 microphone and the MAX98357A amplifier
constexpr uint8_t kI2sBclk = 17;
constexpr uint8_t kI2sWs = 18;
constexpr uint8_t kMicData = 16;
constexpr uint8_t kSpeakerData = 13;

// Controls. All are active-low and use the internal pull-ups.
constexpr uint8_t kEncoderA = 3;  // Strapping pin: only selects the JTAG source, safe after boot
constexpr uint8_t kEncoderB = 1;
constexpr uint8_t kEncoderSwitch = 10;
constexpr uint8_t kOrangeButton = 21;
constexpr uint8_t kGreenButton = 14;  // Board's user button
constexpr uint8_t kRedButton = 0;     // Board's BOOT button: holding it during reset enters flash mode

}  // namespace pins
