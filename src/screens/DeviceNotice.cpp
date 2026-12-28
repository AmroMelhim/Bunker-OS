#include "screens/DeviceNotice.h"

#include "core/System.h"

namespace {

struct Reason {
    const char* headline;
    const char* detail;
};

constexpr char kRetrying[] = "Trying again every few seconds.";

Reason reasonFor(AssistantError network, DeviceError problem, bool music)
{
    switch (network) {
        case AssistantError::NotSetUp: return {"WI-FI IS NOT SET UP", "See Settings > Network."};
        case AssistantError::Connecting: return {"CONNECTING TO WI-FI", "One moment."};
        case AssistantError::NoWifi: return {"NO WI-FI CONNECTION", kRetrying};
        default: break;
    }
    switch (problem) {
        case DeviceError::None: return {"LOADING...", ""};
        case DeviceError::NoServer: return {"SERVER NOT REACHED", kRetrying};
        case DeviceError::NoAnswer: return {"SERVER TOO SLOW", kRetrying};
        case DeviceError::BadToken:
            return {"THE TOKEN IS WRONG", "Type setup in the serial monitor to enter it again."};
        case DeviceError::NotConfigured:
            return {"NOT SET UP", music ? "The server has no speaker set up."
                                        : "Home control is off on the server."};
        case DeviceError::Unavailable:
            return {music ? "SPEAKER NOT READY" : "DEVICES NOT READY",
                    "Home Assistant can't read them. Trying again every few seconds."};
        default: return {"UNEXPECTED REPLY", kRetrying};
    }
}

}  // namespace

bool deviceNotice(Canvas& c, const char* title, bool known, bool music)
{
    const NetworkStatus status = os().network.status();
    const bool noWifi = !status.wifi;
    if (known && !noWifi) {
        return false;
    }
    ui::statusBar(c, title);
    const Reason reason =
        reasonFor(noWifi ? status.problem : AssistantError::None, os().devices.problem(), music);
    ui::notice(c, reason.headline, reason.detail);
    ui::footer(c, "BACK", nullptr, "TRY AGAIN");
    return true;
}

void retryDevices()
{
    os().network.retry();
    os().devices.refresh();
    os().sound(Tone::Select);
}

void sendToDevices(const DeviceCommand& command)
{
    if (os().devices.send(command)) {
        os().sound(Tone::Select);
    } else {
        os().screens.toast("STILL BUSY: TRY AGAIN");
        os().sound(Tone::Error);
    }
}
