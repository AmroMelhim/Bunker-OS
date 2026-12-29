// The application list, in launcher order.
#include "core/AppRegistry.h"
#include "core/System.h"
#include "screens/AssistantScreen.h"
#include "screens/FocusScreens.h"
#include "screens/MusicScreen.h"
#include "screens/NotesScreens.h"
#include "screens/PlannedAppScreen.h"
#include "screens/SettingsScreen.h"
#include "screens/SmartHomeScreens.h"
#include "screens/WeatherScreen.h"

namespace {

template <typename T>
std::unique_ptr<Screen> make()
{
    return std::unique_ptr<Screen>(new T());
}

bool homeHidden()
{
    const NetworkFeatures features = os().network.status().features;
    return features.known && !features.controls;
}

bool musicHidden()
{
    const NetworkFeatures features = os().network.status().features;
    return features.known && !features.media;
}

bool weatherHidden()
{
    const NetworkFeatures features = os().network.status().features;
    return features.known &&
           (!features.weather || os().devices.weatherProblem() == DeviceError::NotConfigured);
}

}  // namespace

void registerApps(AppRegistry& registry)
{
    using ui::Icon;
    static const AppInfo kApps[] = {
        {"focus", "FOCUS", Icon::Focus, "", 0, make<FocusScreen>, nullptr},
        {"smart_home", "HOME", Icon::Home, "", 0, make<SmartHomeScreen>, homeHidden},
        {"music", "MUSIC", Icon::Music, "", 0, make<MusicScreen>, musicHidden},
        {"notes", "NOTES", Icon::Notes, "", 0, make<NotesScreen>, nullptr},
        {"calendar", "CALENDAR", Icon::Calendar, "Today's events and reminders.", 4, nullptr, nullptr},
        {"weather", "WEATHER", Icon::Weather, "", 0, make<WeatherScreen>, weatherHidden},
        {"assistant", "ASSISTANT", Icon::Assistant, "", 0, make<AssistantScreen>, nullptr},
        {"homelab", "HOMELAB", Icon::Server, "Server and service status.", 4, nullptr, nullptr},
        {"tasks", "TASKS", Icon::Tasks, "Your to-do list.", 4, nullptr, nullptr},
        {"notifications", "ALERTS", Icon::Bell, "Notification history.", 4, nullptr, nullptr},
        {"settings", "SETTINGS", Icon::Settings, "", 0, make<SettingsScreen>, nullptr},
    };
    for (const AppInfo& app : kApps) {
        registry.add(app);
    }
}

const AppInfo* AppRegistry::find(const char* id) const
{
    for (const AppInfo& app : _apps) {
        if (strcmp(app.id, id) == 0) {
            return &app;
        }
    }
    return nullptr;
}

std::unique_ptr<Screen> AppInfo::open() const
{
    return available() ? create() : std::unique_ptr<Screen>(new PlannedAppScreen(*this));
}
