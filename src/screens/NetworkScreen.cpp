#include "screens/NetworkScreen.h"

#include "core/System.h"
#include "ui/Ui.h"

using namespace theme;

bool NetworkScreen::onInput(InputEvent event)
{
    if (event != InputEvent::ActionPressed) {
        return false;
    }
    if (os().network.status().problem == AssistantError::NotSetUp) {
        os().sound(Tone::Error);
    } else {
        os().network.retry();
        os().sound(Tone::Select);
        os().screens.toast("CHECKING...");
    }
    return true;
}

void NetworkScreen::render(Canvas& c)
{
    const NetworkStatus status = os().network.status();
    ui::statusBar(c, "NETWORK");
    if (status.problem == AssistantError::NotSetUp) {
        ui::text(c, "NOT SET UP", 160, 52, ui::Font::Title, kOrange, ui::Align::Centre);
        ui::text(c, "Connect the robot to a PC with USB,", 160, 82, ui::Font::Small, kText,
                 ui::Align::Centre);
        ui::text(c, "open the serial monitor and type", 160, 100, ui::Font::Small, kText,
                 ui::Align::Centre);
        ui::text(c, "setup", 160, 124, ui::Font::Title, kOrange, ui::Align::Centre);
        ui::footer(c, "BACK", nullptr, nullptr);
        return;
    }

    const NetworkConfig config = os().network.config();
    int y = 42;
    auto row = [&](const char* label, const char* text, uint16_t colour) {
        ui::text(c, label, 12, y, ui::Font::Small, kTextDim);
        ui::text(c, text, 308, y, ui::Font::Small, colour, ui::Align::Right, 200);
        y += 19;
    };
    char value[72];
    row("Wi-Fi", config.ssid, kText);
    if (status.wifi) {
        snprintf(value, sizeof(value), "%s (%d dBm)",
                 status.signalDbm >= -60   ? "Strong"
                 : status.signalDbm >= -72 ? "Good"
                                           : "Weak",
                 status.signalDbm);
        row("Signal", value, kText);
    } else {
        row("Signal", status.wifiProblem != nullptr ? status.wifiProblem : "Connecting...",
            status.wifiProblem != nullptr ? kRed : kText);
    }
    row("Robot address", status.wifi ? status.address : "-", kText);
    snprintf(value, sizeof(value), "%s:%u", config.host, static_cast<unsigned>(config.port));
    row("Server address", value, kText);
    if (status.problem == AssistantError::None && status.serverChecked) {
        snprintf(value, sizeof(value), "Connected, version %s", status.serverVersion);
        row("Server", value, kOrange);
    } else {
        row("Server", networkStateText(status),
            status.problem == AssistantError::None || status.problem == AssistantError::Connecting
                ? kText
                : kRed);
    }
    const float seconds = os().assistant.lastAnswerSeconds();
    snprintf(value, sizeof(value), seconds > 0.0f ? "%.1f seconds" : "-", seconds);
    row("Last answer took", value, kText);
    ui::footer(c, "BACK", nullptr, "TRY AGAIN");
}
