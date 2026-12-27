#pragma once

#include "core/Screen.h"
#include "ui/Ui.h"

class SettingsScreen : public Screen {
public:
    bool onInput(InputEvent event) override;
    void render(Canvas& c) override;

private:
    void activate();

    ui::ListState _list;
    bool _editing = false;  // The knob changes brightness instead of moving the selection
};
