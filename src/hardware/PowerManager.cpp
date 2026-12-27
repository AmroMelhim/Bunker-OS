#include "hardware/PowerManager.h"

#include "config/AppConfig.h"
#include "config/Pins.h"

void PowerManager::begin()
{
    analogReadResolution(12);
    analogSetPinAttenuation(pins::kSupplySense, ADC_11db);
    sample();
}

void PowerManager::update(uint32_t now)
{
    if (now - _sampledAt >= 500) {
        _sampledAt = now;
        sample();
    }
}

void PowerManager::sample()
{
    uint32_t total = 0;
    for (int i = 0; i < 8; ++i) {
        total += analogReadMilliVolts(pins::kSupplySense);
    }
    _supplyMv = static_cast<int>(total / 8) * 2;  // 100k/100k divider
    if (_supplyMv >= config::kUsbPresentMv) {
        _usbPresent = true;
    } else if (_supplyMv <= config::kUsbAbsentMv) {
        _usbPresent = false;
    }
}

bool PowerManager::batteryIsPlaceholder() const
{
    return !config::kBatteryFitted || _usbPresent;
}

int PowerManager::batteryPercent() const
{
    if (batteryIsPlaceholder()) {
        return config::kBatteryPlaceholderPercent;
    }
    // Typical resting curve of a single LiPo cell.
    static const struct { int mv; int percent; } kCurve[] = {
        {3300, 0}, {3600, 10}, {3700, 25}, {3800, 50}, {3900, 65}, {4000, 80}, {4150, 100}};
    if (_supplyMv <= kCurve[0].mv) {
        return 0;
    }
    for (size_t i = 1; i < sizeof(kCurve) / sizeof(kCurve[0]); ++i) {
        if (_supplyMv <= kCurve[i].mv) {
            return map(_supplyMv, kCurve[i - 1].mv, kCurve[i].mv, kCurve[i - 1].percent,
                       kCurve[i].percent);
        }
    }
    return 100;
}
