#pragma once

#include "core/Screen.h"

class HomeScreen : public Screen {
public:
    bool onInput(InputEvent event) override;
    void render(Canvas& c) override;
    bool showsFace() const override { return !_showStatus; }

private:
    void renderStatus(Canvas& c);

    bool _showStatus = false;
    int _pokes = 0;
    uint32_t _pokedAt = 0;
};
