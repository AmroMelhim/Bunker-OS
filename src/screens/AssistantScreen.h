// The assistant's own page: how to use it, whether it can answer, and the last question.
#pragma once

#include "core/Screen.h"

class AssistantScreen : public Screen {
public:
    bool onInput(InputEvent event) override;
    void render(Canvas& c) override;
};
