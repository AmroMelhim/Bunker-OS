#include "core/SettingsManager.h"

#include <Preferences.h>

#include "config/AppConfig.h"

namespace {
Preferences store;
}

bool SettingsManager::begin()
{
    _ready = store.begin("bunkeros", false);
    if (_ready) {
        // Versions up to 0.2.1 saved finer steps; round those to the current ones.
        const int volume = store.getUChar("volume", _values.volume) + config::kVolumeStep / 2;
        _values.volume = constrain(volume / config::kVolumeStep * config::kVolumeStep, 0, 100);
        _values.muted = store.getBool("muted", _values.muted);
        _values.uiSounds = store.getBool("sounds", _values.uiSounds);
        _values.brightness =
            constrain(store.getUChar("bright", _values.brightness), config::kMinBrightness, 100);
        _values.idleMotion = store.getBool("motion", _values.idleMotion);
        _values.sleepMinutes = store.getUChar("sleep", _values.sleepMinutes);
    }
    _saved = _values;
    return _ready;
}

void SettingsManager::set(const Settings& values)
{
    _values = values;
    _dirty = true;
    _changedAt = millis();
}

void SettingsManager::update(uint32_t now)
{
    if (_dirty && now - _changedAt >= config::kSaveDelayMs) {
        flush();
    }
}

void SettingsManager::flush()
{
    _dirty = false;
    if (!_ready) {
        return;
    }
    if (_values.volume != _saved.volume) store.putUChar("volume", _values.volume);
    if (_values.muted != _saved.muted) store.putBool("muted", _values.muted);
    if (_values.uiSounds != _saved.uiSounds) store.putBool("sounds", _values.uiSounds);
    if (_values.brightness != _saved.brightness) store.putUChar("bright", _values.brightness);
    if (_values.idleMotion != _saved.idleMotion) store.putBool("motion", _values.idleMotion);
    if (_values.sleepMinutes != _saved.sleepMinutes) store.putUChar("sleep", _values.sleepMinutes);
    _saved = _values;
}
