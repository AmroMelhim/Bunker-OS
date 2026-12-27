#include "ui/AlertOverlay.h"

#include "config/AppConfig.h"
#include "core/System.h"
#include "ui/Ui.h"

bool AlertOverlay::update(uint32_t now, bool assistantOpen)
{
    if (_alert == FocusAlert::None) {
        _alert = os().timers.takeAlert();
        _chimes = 0;
    }
    const AudioActivity activity = os().audio.snapshot().activity;
    const bool wasVisible = _visible;
    _visible = _alert != FocusAlert::None && !assistantOpen && activity != AudioActivity::Recording;
    if (_visible && !wasVisible) {
        _shownAt = _chimeAt = now;
        os().face.noteActivity(now);  // Wakes a sleeping robot and its backlight
    }
    // Rings even with the interface sounds off, because the user asked for this one. Mute still
    // silences it.
    if (_visible && _chimes < config::kAlertChimes && activity == AudioActivity::Idle &&
        static_cast<int32_t>(now - _chimeAt) >= 0) {
        ++_chimes;
        _chimeAt = now + config::kAlertChimeEveryMs;
        os().audio.playTone(Tone::Chime);
        os().face.react(_alert == FocusAlert::FocusDone ? Expression::Happy : Expression::Surprised,
                        config::kAlertChimeEveryMs * 2 / 3);
    }
    return _visible != wasVisible;
}

void AlertOverlay::close()
{
    _alert = FocusAlert::None;
    _visible = false;
}

void AlertOverlay::onInput(InputEvent event)
{
    if (event == InputEvent::EncoderLeft || event == InputEvent::EncoderRight) {
        os().screens.showVolume(event == InputEvent::EncoderRight ? 1 : -1);
        return;
    }
    // A press meant for the screen underneath must not answer an alert that just appeared.
    if (millis() - _shownAt < config::kAlertGuardMs) {
        return;
    }
    FocusTimers& timers = os().timers;
    const FocusAlert alert = _alert;
    switch (event) {
        case InputEvent::BackPressed:
        case InputEvent::BackLongPressed:
            close();
            os().sound(Tone::Back);
            break;
        case InputEvent::ConfirmPressed:
            close();
            os().sound(Tone::Select);
            if (alert != FocusAlert::TimerDone) {
                timers.toggleSession();
                os().screens.toast(alert == FocusAlert::FocusDone ? "BREAK STARTED"
                                                                  : "FOCUS STARTED");
            }
            break;
        case InputEvent::ActionPressed:
            if (alert == FocusAlert::BreakDone) {
                break;
            }
            close();
            os().sound(Tone::Select);
            if (alert == FocusAlert::TimerDone) {
                timers.addMinute();
                os().screens.toast("1 MORE MINUTE");
            } else {
                timers.skipBreak();
                timers.toggleSession();
                os().screens.toast("FOCUS STARTED");
            }
            break;
        default:
            break;
    }
}

void AlertOverlay::render(Canvas& c)
{
    using namespace theme;
    const FocusTimers& timers = os().timers;
    const unsigned minutes = timers.session().length() / 60000;
    char detail[48];
    const char* title = "";
    if (_alert == FocusAlert::FocusDone) {
        title = "FOCUS DONE";
        snprintf(detail, sizeof(detail), "Time for a %u minute break.", minutes);
        ui::footer(c, "LATER", "BREAK", "SKIP BREAK");
    } else if (_alert == FocusAlert::BreakDone) {
        title = "BREAK OVER";
        snprintf(detail, sizeof(detail), "Ready for session %d of %d, %u min?",
                 timers.sessionNumber(), FocusTimers::kSessionsPerRound, minutes);
        ui::footer(c, "LATER", "START FOCUS", nullptr);
    } else {
        title = "TIME'S UP";
        snprintf(detail, sizeof(detail), "Your timer has finished.");
        ui::footer(c, "STOP", nullptr, "+1 MIN");
    }
    os().face.draw(c, 160, 50, 0.8f, kBackground);
    ui::text(c, title, 160, 120, ui::Font::Title, kOrange, ui::Align::Centre);
    ui::text(c, detail, 160, 139, ui::Font::Small, kText, ui::Align::Centre);
    ui::battery(c);
}
