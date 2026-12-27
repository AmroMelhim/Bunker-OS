// The focus session, the countdown timer and the stopwatch. They run independently of each other
// and of the screens. No hardware access, so it runs in host tests.
#pragma once

#include <stdint.h>

enum class ClockState : uint8_t { Ready, Running, Paused };

class Countdown {
public:
    void set(uint32_t ms)
    {
        _length = _remaining = ms;
        _state = ClockState::Ready;
    }
    void start() { _state = ClockState::Running; }
    void toggle() { _state = _state == ClockState::Running ? ClockState::Paused : ClockState::Running; }

    // Returns true at the moment it reaches zero. The owner then sets the next length.
    bool advance(uint32_t ms)
    {
        if (_state != ClockState::Running) {
            return false;
        }
        _remaining -= ms < _remaining ? ms : _remaining;
        return _remaining == 0;
    }

    ClockState state() const { return _state; }
    uint32_t length() const { return _length; }
    uint32_t remaining() const { return _remaining; }
    // Rounded up, so a new countdown shows its full length and zero means finished.
    uint32_t shownSeconds() const { return (_remaining + 999) / 1000; }

private:
    ClockState _state = ClockState::Ready;
    uint32_t _length = 0;
    uint32_t _remaining = 0;
};

class Stopwatch {
public:
    static constexpr uint32_t kLimitMs = 999u * 60000u + 59000u;  // 999:59, the most the screen fits

    void toggle() { _state = _state == ClockState::Running ? ClockState::Paused : ClockState::Running; }
    void reset()
    {
        _state = ClockState::Ready;
        _elapsed = 0;
    }
    void advance(uint32_t ms)
    {
        if (_state != ClockState::Running) {
            return;
        }
        _elapsed += ms;
        if (_elapsed >= kLimitMs) {
            _elapsed = kLimitMs;
            _state = ClockState::Paused;
        }
    }
    ClockState state() const { return _state; }
    uint32_t elapsed() const { return _elapsed; }

private:
    ClockState _state = ClockState::Ready;
    uint32_t _elapsed = 0;
};

struct FocusLengths {
    uint8_t focusMinutes = 25;
    uint8_t breakMinutes = 5;
    uint8_t longBreakMinutes = 15;
    uint16_t timerSeconds = 600;
};

enum class FocusPhase : uint8_t { Focus, Break, LongBreak };
enum class FocusAlert : uint8_t { None, FocusDone, BreakDone, TimerDone };

class FocusTimers {
public:
    static constexpr int kSessionsPerRound = 4;  // The long break follows the last one

    FocusTimers() { configure(FocusLengths()); }

    // New lengths apply at once to clocks that haven't started, and to the others next time.
    void configure(const FocusLengths& lengths)
    {
        _lengths = lengths;
        if (_session.state() == ClockState::Ready) {
            resetSession();
        }
        if (_timer.state() == ClockState::Ready) {
            resetTimer();
        }
    }

    void update(uint32_t now)
    {
        const uint32_t passed = _started ? now - _updatedAt : 0;
        _started = true;
        _updatedAt = now;
        _stopwatch.advance(passed);
        if (_session.advance(passed)) {
            const bool focused = _phase == FocusPhase::Focus;
            if (focused) {
                ++_completed;
            }
            _sessionAlert = focused ? FocusAlert::FocusDone : FocusAlert::BreakDone;
            enter(!focused                                ? FocusPhase::Focus
                  : _completed % kSessionsPerRound == 0 ? FocusPhase::LongBreak
                                                        : FocusPhase::Break);
        }
        if (_timer.advance(passed)) {
            _timerDone = true;
            resetTimer();
        }
    }

    // The next finished clock to announce. Each one is reported once.
    FocusAlert takeAlert()
    {
        FocusAlert alert = _sessionAlert;
        if (alert != FocusAlert::None) {
            _sessionAlert = FocusAlert::None;
        } else if (_timerDone) {
            _timerDone = false;
            alert = FocusAlert::TimerDone;
        }
        return alert;
    }

    // Focus session
    const Countdown& session() const { return _session; }
    FocusPhase phase() const { return _phase; }
    int completed() const { return _completed; }  // Since the last restart of the count
    int sessionNumber() const { return _completed % kSessionsPerRound + 1; }
    bool focusing() const
    {
        return _phase == FocusPhase::Focus && _session.state() == ClockState::Running;
    }
    void toggleSession() { _session.toggle(); }
    void resetSession() { enter(_phase); }  // Back to the start of this focus or break
    void skipBreak()
    {
        if (_phase != FocusPhase::Focus) {
            enter(FocusPhase::Focus);
        }
    }
    void restartRound()
    {
        _completed = 0;
        enter(FocusPhase::Focus);
    }

    // Timer
    const Countdown& timer() const { return _timer; }
    void toggleTimer() { _timer.toggle(); }
    void resetTimer() { _timer.set(_lengths.timerSeconds * 1000u); }
    void addMinute()  // After it finished, without changing the chosen length
    {
        _timer.set(60000);
        _timer.start();
    }

    // Stopwatch
    const Stopwatch& stopwatch() const { return _stopwatch; }
    void toggleStopwatch() { _stopwatch.toggle(); }
    void resetStopwatch() { _stopwatch.reset(); }

private:
    void enter(FocusPhase phase)
    {
        _phase = phase;
        const uint32_t minutes = phase == FocusPhase::Focus   ? _lengths.focusMinutes
                                 : phase == FocusPhase::Break ? _lengths.breakMinutes
                                                              : _lengths.longBreakMinutes;
        _session.set(minutes * 60000u);
    }

    FocusLengths _lengths;
    Countdown _session;
    Countdown _timer;
    Stopwatch _stopwatch;
    FocusPhase _phase = FocusPhase::Focus;
    FocusAlert _sessionAlert = FocusAlert::None;
    bool _timerDone = false;
    int _completed = 0;
    bool _started = false;
    uint32_t _updatedAt = 0;
};

// The lengths the knob steps through: fine steps for short times, coarse ones for long times.
namespace focus_steps {

struct Range {
    int fineStep;
    int coarseFrom;
    int coarseStep;
    int maximum;  // The minimum is one fine step
};

constexpr Range kFocusMinutes = {1, 10, 5, 120};
constexpr Range kBreakMinutes = {1, 10, 5, 60};
constexpr Range kTimerSeconds = {30, 600, 300, 10800};

inline int next(const Range& range, int value, bool up)
{
    // At the boundary the step depends on the direction.
    const bool coarse = up ? value >= range.coarseFrom : value > range.coarseFrom;
    const int step = coarse ? range.coarseStep : range.fineStep;
    value = up ? (value / step + 1) * step : (value - 1) / step * step;
    return value < range.fineStep ? range.fineStep : value > range.maximum ? range.maximum : value;
}

}  // namespace focus_steps
