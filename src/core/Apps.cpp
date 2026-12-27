// The application list, in launcher order.
#include "core/AppRegistry.h"
#include "screens/AssistantScreen.h"
#include "screens/FocusScreens.h"
#include "screens/NotesScreens.h"
#include "screens/SettingsScreen.h"

namespace {

template <typename T>
std::unique_ptr<Screen> make()
{
    return std::unique_ptr<Screen>(new T());
}

}  // namespace

void registerApps(AppRegistry& registry)
{
    using ui::Icon;
    static const AppInfo kApps[] = {
        {"assistant", "ASSISTANT", Icon::Assistant,
         "", 0, make<AssistantScreen>},
        {"smart_home", "HOME", Icon::Home, "Lights, climate, TV and scenes.", 4, nullptr},
        {"spotify", "SPOTIFY", Icon::Music, "Now playing and playback control.", 4, nullptr},
        {"notes", "NOTES", Icon::Notes, "", 0, make<NotesScreen>},
        {"calendar", "CALENDAR", Icon::Calendar, "Today's events and reminders.", 4, nullptr},
        {"weather", "WEATHER", Icon::Weather, "Current weather and forecast.", 4, nullptr},
        {"focus", "FOCUS", Icon::Focus, "", 0, make<FocusScreen>},
        {"homelab", "HOMELAB", Icon::Server, "Server and service status.", 4, nullptr},
        {"tasks", "TASKS", Icon::Tasks, "Your to-do list.", 4, nullptr},
        {"notifications", "ALERTS", Icon::Bell, "Notification history.", 4, nullptr},
        {"settings", "SETTINGS", Icon::Settings, "", 0, make<SettingsScreen>},
    };
    for (const AppInfo& app : kApps) {
        registry.add(app);
    }
}
