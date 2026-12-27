#include "screens/FocusScreens.h"

#include "core/System.h"

using namespace theme;

namespace {

enum Row { kSession, kTimer, kStopwatch, kBreak, kLongBreak, kRowCount };
const char* const kLabels[kRowCount] = {"FOCUS", "TIMER", "STOPWATCH", "BREAK", "LONG BREAK"};

const char* phaseName(FocusPhase phase)
{
    return phase == FocusPhase::Focus ? "FOCUS" : phase == FocusPhase::Break ? "BREAK" : "LONG BREAK";
}

// "PAUSED 12:34", "12:34" while running, or idle when the clock hasn't started
void clockValue(char* out, size_t size, ClockState state, uint32_t seconds, const char* idle)
{
    if (state == ClockState::Ready) {
        snprintf(out, size, "%s", idle);
        return;
    }
    snprintf(out, size, "%s%u:%02u", state == ClockState::Paused ? "PAUSED " : "",
             static_cast<unsigned>(seconds / 60), static_cast<unsigned>(seconds % 60));
}

}  // namespace

// ---- List ----

bool FocusScreen::onInput(InputEvent event)
{
    const bool turn = event == InputEvent::EncoderLeft || event == InputEvent::EncoderRight;
    if (_editing) {
        if (turn) {
            Settings values = os().settings.get();
            uint8_t& minutes = _list.selected() == kBreak ? values.focus.breakMinutes
                                                          : values.focus.longBreakMinutes;
            minutes = focus_steps::next(focus_steps::kBreakMinutes, minutes,
                                        event == InputEvent::EncoderRight);
            os().applySettings(values);
            os().sound(Tone::Move);
            return true;
        }
        if (event == InputEvent::ConfirmPressed || event == InputEvent::BackPressed) {
            _editing = false;
            os().sound(event == InputEvent::BackPressed ? Tone::Back : Tone::Select);
            return true;
        }
        return false;
    }
    if (turn) {
        if (_list.move(event == InputEvent::EncoderRight ? 1 : -1, kRowCount)) {
            os().sound(Tone::Move);
        }
        return true;
    }
    if (event != InputEvent::ConfirmPressed) {
        return false;
    }
    os().sound(Tone::Select);
    if (_list.selected() >= kBreak) {
        _editing = true;
    } else {
        os().screens.push(std::unique_ptr<Screen>(
            new ClockScreen(static_cast<ClockScreen::Kind>(_list.selected()))));
    }
    return true;
}

void FocusScreen::update(uint32_t)
{
    // Redraw as soon as any of the clocks shows a new second. Clocks can tick at the same moment.
    const FocusTimers& timers = os().timers;
    const uint32_t shown = timers.session().shownSeconds() * 31 +
                           timers.timer().shownSeconds() * 1009 +
                           timers.stopwatch().elapsed() / 1000 * 50021;
    if (shown != _shown) {
        _shown = shown;
        os().screens.invalidate();
    }
}

void FocusScreen::render(Canvas& c)
{
    const FocusTimers& timers = os().timers;
    const FocusLengths& lengths = os().settings.get().focus;
    ui::statusBar(c, "FOCUS");
    for (int row = 0; row < kRowCount; ++row) {
        const bool selected = row == _list.selected();
        const char* label = kLabels[row];
        char value[20] = "";
        char idle[12];
        switch (row) {
            case kSession:
                label = phaseName(timers.phase());
                snprintf(idle, sizeof(idle), "%u MIN",
                         static_cast<unsigned>(timers.session().length() / 60000));
                clockValue(value, sizeof(value), timers.session().state(),
                           timers.session().shownSeconds(), idle);
                break;
            case kTimer:
                snprintf(idle, sizeof(idle), "%u:%02u", lengths.timerSeconds / 60u,
                         lengths.timerSeconds % 60u);
                clockValue(value, sizeof(value), timers.timer().state(),
                           timers.timer().shownSeconds(), idle);
                break;
            case kStopwatch:
                clockValue(value, sizeof(value), timers.stopwatch().state(),
                           timers.stopwatch().elapsed() / 1000, "0:00");
                break;
            default:
                label = row == kBreak ? "BREAK LENGTH" : "LONG BREAK";
                snprintf(value, sizeof(value), selected && _editing ? "< %u MIN >" : "%u MIN",
                         row == kBreak ? lengths.breakMinutes : lengths.longBreakMinutes);
                break;
        }
        ui::listRow(c, row, selected, label, value);
    }
    ui::footer(c, "BACK",
               _editing                       ? "TURN, THEN PRESS"
               : _list.selected() >= kBreak ? "CHANGE"
                                            : "OPEN",
               nullptr);
}

// ---- Clock ----

ClockState ClockScreen::state() const
{
    const FocusTimers& timers = os().timers;
    return _kind == Kind::Session ? timers.session().state()
           : _kind == Kind::Timer ? timers.timer().state()
                                  : timers.stopwatch().state();
}

uint32_t ClockScreen::seconds() const
{
    const FocusTimers& timers = os().timers;
    return _kind == Kind::Session ? timers.session().shownSeconds()
           : _kind == Kind::Timer ? timers.timer().shownSeconds()
                                  : timers.stopwatch().elapsed() / 1000;
}

void ClockScreen::toggle()
{
    FocusTimers& timers = os().timers;
    switch (_kind) {
        case Kind::Session: timers.toggleSession(); break;
        case Kind::Timer: timers.toggleTimer(); break;
        case Kind::Stopwatch: timers.toggleStopwatch(); break;
    }
}

// Resetting needs a pause first, so one stray press can't throw away a running session.
const char* ClockScreen::greenLabel() const
{
    const FocusTimers& timers = os().timers;
    if (_kind == Kind::Session && timers.phase() != FocusPhase::Focus) {
        return "SKIP BREAK";
    }
    if (state() == ClockState::Paused) {
        return "RESET";
    }
    if (_kind == Kind::Session && state() == ClockState::Ready && timers.completed() > 0) {
        return "SESSION 1";
    }
    return nullptr;
}

void ClockScreen::green()
{
    FocusTimers& timers = os().timers;
    if (_kind == Kind::Timer) {
        timers.resetTimer();
    } else if (_kind == Kind::Stopwatch) {
        timers.resetStopwatch();
    } else if (timers.phase() != FocusPhase::Focus) {
        timers.skipBreak();
    } else if (state() == ClockState::Paused) {
        timers.resetSession();
    } else {
        timers.restartRound();
    }
}

void ClockScreen::adjust(bool up)
{
    using namespace focus_steps;
    Settings values = os().settings.get();
    FocusLengths& lengths = values.focus;
    if (_kind == Kind::Timer) {
        lengths.timerSeconds = next(kTimerSeconds, lengths.timerSeconds, up);
    } else {
        const FocusPhase phase = os().timers.phase();
        uint8_t& minutes = phase == FocusPhase::Focus   ? lengths.focusMinutes
                           : phase == FocusPhase::Break ? lengths.breakMinutes
                                                        : lengths.longBreakMinutes;
        minutes = next(phase == FocusPhase::Focus ? kFocusMinutes : kBreakMinutes, minutes, up);
    }
    os().applySettings(values);
}

bool ClockScreen::onInput(InputEvent event)
{
    switch (event) {
        case InputEvent::EncoderLeft:
        case InputEvent::EncoderRight:
            if (_kind != Kind::Stopwatch && state() == ClockState::Ready) {
                adjust(event == InputEvent::EncoderRight);
                os().sound(Tone::Move);
            }
            return true;
        case InputEvent::ConfirmPressed:
            toggle();
            os().sound(Tone::Select);
            return true;
        case InputEvent::ActionPressed:
            if (greenLabel() != nullptr) {
                green();
                os().sound(Tone::Back);
            }
            return true;
        default:
            return false;
    }
}

void ClockScreen::update(uint32_t)
{
    // The stopwatch also shows tenths
    const uint32_t shown =
        _kind == Kind::Stopwatch ? os().timers.stopwatch().elapsed() / 100 : seconds();
    if (shown != _shown) {
        _shown = shown;
        os().screens.invalidate();
    }
}

void ClockScreen::render(Canvas& c)
{
    const FocusTimers& timers = os().timers;
    const ClockState now = state();
    constexpr int kCentre = 221;  // Of the column beside the ring

    ui::statusBar(c, _kind == Kind::Session ? phaseName(timers.phase())
                     : _kind == Kind::Timer ? "TIMER"
                                            : "STOPWATCH");

    float from = 0.0f;
    float to = 1.0f;
    if (_kind == Kind::Stopwatch) {
        to = timers.stopwatch().elapsed() % 60000 / 60000.0f;
    } else {
        const Countdown& countdown = _kind == Kind::Session ? timers.session() : timers.timer();
        from = 1.0f - static_cast<float>(countdown.remaining()) / countdown.length();
    }
    ui::ring(c, 64, 85, 56, 8, from, to, now == ClockState::Paused ? kTextMuted : kOrange);
    os().face.draw(c, 64, 78, 0.42f, kBackground);

    ui::text(c, now == ClockState::Running  ? "RUNNING"
                : now == ClockState::Paused ? "PAUSED"
                                            : "READY",
             kCentre, 46, ui::Font::Body, now == ClockState::Running ? kOrange : kTextDim,
             ui::Align::Centre);

    char value[24];
    const unsigned shown = seconds();
    snprintf(value, sizeof(value), "%u:%02u", shown / 60, shown % 60);
    const uint16_t colour = now == ClockState::Paused ? kTextDim : kText;
    if (_kind == Kind::Stopwatch && shown < 6000) {
        const int width = ui::textWidth(c, value, ui::Font::Clock);
        const int left = kCentre - 11 - width / 2;
        ui::text(c, value, left, 105, ui::Font::Clock, colour);
        snprintf(value, sizeof(value), ".%u",
                 static_cast<unsigned>(timers.stopwatch().elapsed() / 100 % 10));
        ui::text(c, value, left + width + 1, 104, ui::Font::Body, kTextDim);
    } else {
        ui::text(c, value, kCentre, 105, ui::Font::Clock, colour, ui::Align::Centre);
    }

    if (_kind == Kind::Session) {
        if (timers.phase() == FocusPhase::Focus) {
            snprintf(value, sizeof(value), "Session %d of %d", timers.sessionNumber(),
                     FocusTimers::kSessionsPerRound);
        } else {
            snprintf(value, sizeof(value), "%d session%s done", timers.completed(),
                     timers.completed() == 1 ? "" : "s");
        }
        ui::text(c, value, kCentre, 125, ui::Font::Small, kTextDim, ui::Align::Centre);
    }
    if (_kind != Kind::Stopwatch && now == ClockState::Ready) {
        ui::text(c, "Turn to change the time", kCentre, 141, ui::Font::Small, kTextMuted,
                 ui::Align::Centre);
    }
    ui::footer(c, "BACK",
               now == ClockState::Running  ? "PAUSE"
               : now == ClockState::Paused ? "RESUME"
                                           : "START",
               greenLabel());
}
