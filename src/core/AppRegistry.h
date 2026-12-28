// The list of applications shown in the launcher. Add an entry in Apps.cpp to add an app.
#pragma once

#include <memory>
#include <vector>

#include "core/Screen.h"
#include "ui/Ui.h"

struct AppInfo {
    const char* id;
    const char* name;       // Up to 9 characters fit the launcher tile
    ui::Icon icon;
    const char* summary;    // Shown while the app is not built yet
    int plannedPhase;       // 0 when the app is available
    std::unique_ptr<Screen> (*create)();  // nullptr while the app is not built yet
    bool (*hidden)();       // True while the server has it switched off. nullptr never hides it

    bool available() const { return create != nullptr; }
};

class AppRegistry {
public:
    void add(const AppInfo& app) { _apps.push_back(app); }
    int count() const { return static_cast<int>(_apps.size()); }
    const AppInfo& at(int index) const { return _apps[index]; }

private:
    std::vector<AppInfo> _apps;
};

void registerApps(AppRegistry& registry);
