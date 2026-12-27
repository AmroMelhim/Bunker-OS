// Wi-Fi and server state. The details are entered over USB, so nothing is typed with the knob.
#pragma once

#include "core/Screen.h"

class NetworkScreen : public Screen {
public:
    bool onInput(InputEvent event) override;
    void render(Canvas& c) override;
};
