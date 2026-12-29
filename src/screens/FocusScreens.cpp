#include "screens/FocusScreens.h"

#include "core/System.h"
#include "face/Moods.h"

using namespace theme;

namespace {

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
            if (_kind == Kind::Session) {
                os().sound(Tone::Select);
                os().screens.push(std::unique_ptr<Screen>(new FocusSettingsScreen()));
            } else if (state() == ClockState::Paused) {
                // Resetting needs a pause first, so a stray press can't throw away a running clock.
                if (_kind == Kind::Timer) {
                    os().timers.resetTimer();
                } else {
                    os().timers.resetStopwatch();
                }
                os().sound(Tone::Back);
            }
            return true;
        default:
            return false;
    }
}

Expression ClockScreen::face() const
{
    // The session also shows them while it waits to be started.
    const ClockState now = state();
    if (now == ClockState::Paused || (now == ClockState::Ready && _kind != Kind::Session)) {
        return Expression::Count;
    }
    const bool rest = _kind == Kind::Session && os().timers.phase() != FocusPhase::Focus;
    return rest ? moods::resting() : moods::focusing();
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
    constexpr int kCentre = 228;  // Of the column beside the ring

    float from = 0.0f;
    float to = 1.0f;
    if (_kind == Kind::Stopwatch) {
        to = timers.stopwatch().elapsed() % 60000 / 60000.0f;
    } else {
        const Countdown& countdown = _kind == Kind::Session ? timers.session() : timers.timer();
        from = 1.0f - static_cast<float>(countdown.remaining()) / countdown.length();
    }
    ui::ring(c, 68, 85, 66, 9, from, to, now == ClockState::Paused ? kTextMuted : kOrange);
    os().face.draw(c, 68, 83, 0.38f, kBackground);  // What it holds stays inside the ring

    const char* title = _kind == Kind::Session ? phaseName(timers.phase())
                        : _kind == Kind::Timer ? "TIMER"
                                               : "STOPWATCH";
    ui::text(c, now == ClockState::Paused ? "PAUSED" : title, kCentre, 38, ui::Font::Body,
             now == ClockState::Running ? kOrange : kTextDim, ui::Align::Centre);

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
        ui::text(c, value, kCentre, 130, ui::Font::Small, kTextDim, ui::Align::Centre);
    }
}

// ---- Settings ----

// Resetting needs a pause first, so one stray press can't throw away a running session.
const char* FocusSettingsScreen::sessionAction()
{
    const FocusTimers& timers = os().timers;
    if (timers.phase() != FocusPhase::Focus) {
        return "SKIP BREAK";
    }
    if (timers.session().state() == ClockState::Paused) {
        return "RESET SESSION";
    }
    if (timers.session().state() == ClockState::Ready && timers.completed() > 0) {
        return "BACK TO SESSION 1";
    }
    return nullptr;
}

void FocusSettingsScreen::runSessionAction()
{
    FocusTimers& timers = os().timers;
    if (timers.phase() != FocusPhase::Focus) {
        timers.skipBreak();
    } else if (timers.session().state() == ClockState::Paused) {
        timers.resetSession();
    } else {
        timers.restartRound();
    }
}

// The action comes first when there is one.
int FocusSettingsScreen::rowAt(int place) const { return _hadAction ? place : place + 1; }

uint8_t* FocusSettingsScreen::length(FocusLengths& lengths, int row)
{
    return row == kFocus       ? &lengths.focusMinutes
           : row == kBreak     ? &lengths.breakMinutes
           : row == kLongBreak ? &lengths.longBreakMinutes
                               : nullptr;
}

bool FocusSettingsScreen::onInput(InputEvent event)
{
    const bool turn = event == InputEvent::EncoderLeft || event == InputEvent::EncoderRight;
    const bool right = event == InputEvent::EncoderRight;
    const int row = rowAt(_list.selected());
    if (_editing) {
        if (turn) {
            Settings values = os().settings.get();
            uint8_t& minutes = *length(values.focus, row);
            minutes = focus_steps::next(
                row == kFocus ? focus_steps::kFocusMinutes : focus_steps::kBreakMinutes, minutes, right);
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
        if (_list.move(right ? 1 : -1, _hadAction ? kRowCount : kRowCount - 1)) {
            os().sound(Tone::Move);
        }
        return true;
    }
    if (event != InputEvent::ConfirmPressed) {
        return false;
    }
    os().sound(Tone::Select);
    if (row == kSessionAction) {
        if (sessionAction() != nullptr) {
            runSessionAction();
        }
        os().screens.pop();
    } else if (row == kTimer || row == kStopwatch) {
        os().screens.push(std::unique_ptr<Screen>(new ClockScreen(
            row == kTimer ? ClockScreen::Kind::Timer : ClockScreen::Kind::Stopwatch)));
    } else {
        _editing = true;
    }
    return true;
}

void FocusSettingsScreen::update(uint32_t)
{
    // The first row can come and go when a clock finishes. The selection stays on its row.
    const bool action = sessionAction() != nullptr;
    if (action != _hadAction) {
        const int row = rowAt(_list.selected());
        _hadAction = action;
        const int place = max(0, action ? row : row - 1);
        while (_list.selected() != place && _list.move(place > _list.selected() ? 1 : -1, kRowCount)) {
        }
        os().screens.invalidate();
    }
    // Redraw as soon as a clock shows a new second. Clocks can tick at the same moment.
    const FocusTimers& timers = os().timers;
    const uint32_t shown = timers.timer().shownSeconds() * 1009 +
                           timers.stopwatch().elapsed() / 1000 * 50021;
    if (shown != _shown) {
        _shown = shown;
        os().screens.invalidate();
    }
}

void FocusSettingsScreen::render(Canvas& c)
{
    const FocusTimers& timers = os().timers;
    FocusLengths lengths = os().settings.get().focus;
    static const char* const kLabels[kRowCount] = {"",           "FOCUS TIME", "BREAK",
                                                   "LONG BREAK", "TIMER",      "STOPWATCH"};
    const int rows = _hadAction ? kRowCount : kRowCount - 1;
    for (int place = 0; place < rows; ++place) {
        const int row = rowAt(place);
        const bool selected = place == _list.selected();
        const char* label = kLabels[row];
        char value[20] = "";
        char idle[12];
        if (row == kSessionAction) {
            const char* action = sessionAction();
            label = action != nullptr ? action : "";
        } else if (row == kTimer) {
            snprintf(idle, sizeof(idle), "%u:%02u", lengths.timerSeconds / 60u,
                     lengths.timerSeconds % 60u);
            clockValue(value, sizeof(value), timers.timer().state(), timers.timer().shownSeconds(),
                       idle);
        } else if (row == kStopwatch) {
            clockValue(value, sizeof(value), timers.stopwatch().state(),
                       timers.stopwatch().elapsed() / 1000, "0:00");
        } else {
            snprintf(value, sizeof(value), selected && _editing ? "< %u MIN >" : "%u MIN",
                     *length(lengths, row));
        }
        ui::listRow(c, ui::kFullList, place, selected, label, value);
    }
}
