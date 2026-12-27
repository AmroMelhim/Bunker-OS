// The assistant's own page: how to use it, the last reply, and the simulator's test options.
#pragma once

#include "core/Screen.h"

class AssistantScreen : public Screen {
public:
    bool onInput(InputEvent event) override;
    void render(Canvas& c) override;
};
