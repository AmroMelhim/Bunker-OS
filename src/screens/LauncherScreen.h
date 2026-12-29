#pragma once

#include "core/Screen.h"

class LauncherScreen : public Screen {
public:
    void onEnter() override;
    bool onInput(InputEvent event) override;
    void render(Canvas& c) override;
    bool animated() const override { return true; }

private:
    int _selected = 0;
};
