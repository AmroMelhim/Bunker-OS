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
        _values.lyrics = store.getBool("lyrics", _values.lyrics);
        store.getString("acmode", _values.acMode, sizeof(_values.acMode));
        using namespace focus_steps;
        FocusLengths& focus = _values.focus;
        focus.focusMinutes =
            constrain(store.getUChar("focus", focus.focusMinutes), 1, kFocusMinutes.maximum);
        focus.breakMinutes =
            constrain(store.getUChar("break", focus.breakMinutes), 1, kBreakMinutes.maximum);
        focus.longBreakMinutes =
            constrain(store.getUChar("longbreak", focus.longBreakMinutes), 1, kBreakMinutes.maximum);
        focus.timerSeconds = constrain(store.getUShort("timer", focus.timerSeconds),
                                       kTimerSeconds.fineStep, kTimerSeconds.maximum);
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
    if (_values.lyrics != _saved.lyrics) store.putBool("lyrics", _values.lyrics);
    if (strcmp(_values.acMode, _saved.acMode) != 0) store.putString("acmode", _values.acMode);
    const FocusLengths& focus = _values.focus;
    const FocusLengths& saved = _saved.focus;
    if (focus.focusMinutes != saved.focusMinutes) store.putUChar("focus", focus.focusMinutes);
    if (focus.breakMinutes != saved.breakMinutes) store.putUChar("break", focus.breakMinutes);
    if (focus.longBreakMinutes != saved.longBreakMinutes) {
        store.putUChar("longbreak", focus.longBreakMinutes);
    }
    if (focus.timerSeconds != saved.timerSeconds) store.putUShort("timer", focus.timerSeconds);
    _saved = _values;
}
