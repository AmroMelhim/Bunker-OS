// Debounce and short/long press detection. No hardware access, so it runs in host tests.
#pragma once

#include <stdint.h>

class ButtonLogic {
public:
    enum Event : uint8_t { kNone, kDown, kShortPress, kLongPress, kUp };

    ButtonLogic(uint32_t debounceMs, uint32_t longPressMs)
        : _debounceMs(debounceMs), _longPressMs(longPressMs) {}

    // Call at a steady rate with the raw state. Returns at most one event per call.
    // A release that ends a short press reports kShortPress; after a long press it reports kUp.
    Event update(bool rawDown, uint32_t now)
    {
        if (!_started) {
            // A button already held at power-on is ignored until it is released.
            _started = true;
            _raw = _down = _ignore = rawDown;
            _changedAt = now;
            return kNone;
        }
        if (rawDown != _raw) {
            _raw = rawDown;
            _changedAt = now;
        }
        if (_raw != _down && now - _changedAt >= _debounceMs) {
            _down = _raw;
            if (_down) {
                _downAt = now;
                _longSent = false;
                return kDown;
            }
            if (_ignore) {
                _ignore = false;
                return kNone;
            }
            return _longSent ? kUp : kShortPress;
        }
        if (_down && !_ignore && !_longSent && now - _downAt >= _longPressMs) {
            _longSent = true;
            return kLongPress;
        }
        return kNone;
    }

    bool isDown() const { return _down; }

private:
    uint32_t _debounceMs;
    uint32_t _longPressMs;
    uint32_t _changedAt = 0;
    uint32_t _downAt = 0;
    bool _started = false;
    bool _raw = false;
    bool _down = false;
    bool _ignore = false;
    bool _longSent = false;
};
