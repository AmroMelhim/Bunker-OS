// Reads the board's supply voltage.
//
// What the T-Display-S3 can tell us: GPIO4 senses the rail that feeds the board. With USB
// connected the rail carries USB power (about 4.7 V); on battery it carries the battery voltage.
// What it can't: the charger's status output only drives the board's red LED and is not wired to
// the ESP32. So the firmware knows that USB is connected, but not whether a battery is attached,
// charging or full, and it can't read the battery level until USB is unplugged.
#pragma once

#include <Arduino.h>

class PowerManager {
public:
    void begin();
    void update(uint32_t now);
    bool usbPresent() const { return _usbPresent; }
    int supplyMv() const { return _supplyMv; }
    int batteryPercent() const;
    bool batteryIsPlaceholder() const;

private:
    void sample();

    uint32_t _sampledAt = 0;
    int _supplyMv = 0;
    bool _usbPresent = false;
};
