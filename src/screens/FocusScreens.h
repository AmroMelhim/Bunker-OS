// Focus and timers. Focus opens as one large clock that is ready to start. Its settings hold the
// lengths, the timer and the stopwatch.
#pragma once

#include "core/Screen.h"
#include "focus/FocusTimers.h"
#include "ui/Ui.h"

class ClockScreen : public Screen {
public:
    enum class Kind : uint8_t { Session, Timer, Stopwatch };

    explicit ClockScreen(Kind kind) : _kind(kind) {}
    bool onInput(InputEvent event) override;
    void update(uint32_t now) override;
    void render(Canvas& c) override;
    Expression face() const override;

private:
    ClockState state() const;
    uint32_t seconds() const;
    void toggle();
    void adjust(bool up);

    Kind _kind;
    uint32_t _shown = 0;
};

class FocusScreen : public ClockScreen {
public:
    FocusScreen() : ClockScreen(Kind::Session) {}
};

class FocusSettingsScreen : public Screen {
public:
    bool onInput(InputEvent event) override;
    void update(uint32_t now) override;
    void render(Canvas& c) override;

private:
    enum Row { kSessionAction, kFocus, kBreak, kLongBreak, kTimer, kStopwatch, kRowCount };

    static const char* sessionAction();  // nullptr when there is none now
    int rowAt(int place) const;
    static uint8_t* length(FocusLengths& lengths, int row);
    void runSessionAction();

    ui::ListState _list;
    bool _hadAction = false;
    bool _editing = false;  // The knob changes a length instead of moving the selection
    uint32_t _shown = 0;
};
