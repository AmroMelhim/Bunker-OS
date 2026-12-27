// Focus and timers: the list, and one large clock for the focus session, timer and stopwatch.
#pragma once

#include "core/Screen.h"
#include "focus/FocusTimers.h"
#include "ui/Ui.h"

class FocusScreen : public Screen {
public:
    bool onInput(InputEvent event) override;
    void update(uint32_t now) override;
    void render(Canvas& c) override;

private:
    ui::ListState _list;
    bool _editing = false;  // The knob changes a break length instead of moving the selection
    uint32_t _shown = 0;
};

class ClockScreen : public Screen {
public:
    enum class Kind : uint8_t { Session, Timer, Stopwatch };

    explicit ClockScreen(Kind kind) : _kind(kind) {}
    bool onInput(InputEvent event) override;
    void update(uint32_t now) override;
    void render(Canvas& c) override;

private:
    ClockState state() const;
    uint32_t seconds() const;
    void toggle();
    const char* greenLabel() const;  // nullptr when green does nothing
    void green();
    void adjust(bool up);

    Kind _kind;
    uint32_t _shown = 0;
};
