#include "core/ScreenManager.h"

#include "config/AppConfig.h"
#include "core/System.h"
#include "ui/Ui.h"

void ScreenManager::begin(std::unique_ptr<Screen> home)
{
    _stack.reserve(8);
    _stack.push_back(std::move(home));
    _stack.back()->onEnter();
}

void ScreenManager::push(std::unique_ptr<Screen> screen)
{
    _stack.back()->onPause();
    _stack.push_back(std::move(screen));
    _stack.back()->onEnter();
    _dirty = true;
}

void ScreenManager::pop()
{
    if (_stack.size() <= 1) {
        return;
    }
    _stack.back()->onExit();
    _removed.push_back(std::move(_stack.back()));
    _stack.pop_back();
    _stack.back()->onResume();
    _dirty = true;
}

void ScreenManager::goHome()
{
    const bool covered = _stack.size() > 1;
    while (_stack.size() > 1) {
        _stack.back()->onExit();
        _removed.push_back(std::move(_stack.back()));
        _stack.pop_back();
    }
    _stack.back()->onHome();
    if (covered) {
        _stack.back()->onResume();
    }
    _dirty = true;
}

bool ScreenManager::openWeather()
{
    if (os().devices.weather() == nullptr) {
        return false;
    }
    if (!_stack.back()->showsWeather()) {
        push(os().apps.find("weather")->open());
    }
    return true;
}

void ScreenManager::showVolume(int step)
{
    _volume.open(step);
    _dirty = true;
}

void ScreenManager::toast(const char* message)
{
    snprintf(_toast, sizeof(_toast), "%s", message);
    _toastUntil = millis() + config::kToastMs;
    _dirty = true;
}

// Order matters: a voice release must reach the recorder even while the volume overlay is open,
// and the long presses are global.
void ScreenManager::handle(InputEvent event)
{
    _dirty = true;
    const bool voiceEvent =
        event == InputEvent::VoicePressed || event == InputEvent::VoiceReleased;

    if (voiceEvent) {
        if (_stack.back()->handlesVoice() && !_voice.isOpen()) {
            _stack.back()->onInput(event);
        } else {
            _voice.onVoice(event == InputEvent::VoicePressed);
        }
    } else if (event == InputEvent::ConfirmLongPressed) {
        if (!_volume.isOpen()) {
            _volume.open(0);
            os().sound(Tone::Select);
        }
    } else if (_volume.isOpen() && event != InputEvent::BackLongPressed) {
        _volume.onInput(event);
    } else if (_voice.isOpen()) {
        _voice.onInput(event);
    } else if (_alert.visible()) {
        _alert.onInput(event);
    } else if (event == InputEvent::BackLongPressed) {
        os().sound(Tone::Back);
        _volume.close();
        goHome();
    } else if (!_stack.back()->onInput(event) && event == InputEvent::BackPressed &&
               _stack.size() > 1) {
        os().sound(Tone::Back);
        pop();
    }
    _removed.clear();
}

void ScreenManager::update(uint32_t now)
{
    _stack.back()->update(now);
    _voice.update(now);
    if (_alert.update(now, _voice.isOpen())) {
        _dirty = true;
    }
    if (_volume.update(now)) {
        _dirty = true;
    }
    if (_toast[0] != '\0' && static_cast<int32_t>(now - _toastUntil) >= 0) {
        _toast[0] = '\0';
        _dirty = true;
    }
    _removed.clear();
}

bool ScreenManager::needsRender(uint32_t now) const
{
    return _dirty || _voice.isOpen() || os().face.moving() || _stack.back()->animated() ||
           now - _renderedAt >= config::kIdleRefreshMs;
}

void ScreenManager::render(Canvas& c, uint32_t now)
{
    _dirty = false;
    _renderedAt = now;
    c.fillSprite(theme::kBackground);
    if (_voice.isOpen() && !_voice.showsScreen()) {
        _voice.render(c);
    } else if (_alert.visible() && !_voice.isOpen()) {
        _alert.render(c);
    } else {
        _stack.back()->render(c);
    }
    if (_volume.isOpen()) {
        _volume.render(c);
    }
    if (_toast[0] != '\0') {
        const int width = ui::textWidth(c, _toast, ui::Font::Body) + 24;
        const int x = (theme::kWidth - width) / 2;
        ui::box(c, x, 128, width, 30, theme::kOrange, theme::kBackground);
        ui::text(c, _toast, theme::kWidth / 2, 147, ui::Font::Body, theme::kBackground,
                 ui::Align::Centre);
    }
}
