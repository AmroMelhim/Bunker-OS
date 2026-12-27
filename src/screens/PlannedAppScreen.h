// Shown for registered apps that are not built yet, so nothing looks finished when it isn't.
#pragma once

#include "core/AppRegistry.h"

class PlannedAppScreen : public Screen {
public:
    explicit PlannedAppScreen(const AppInfo& app) : _app(app) {}
    void onEnter() override;
    bool onInput(InputEvent) override { return false; }
    void render(Canvas& c) override;

private:
    AppInfo _app;
};
