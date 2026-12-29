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

bool deviceNotice(Canvas& c, bool known, bool music)
{
    const NetworkStatus status = os().network.status();
    const bool noWifi = !status.wifi;
    if (known && !noWifi) {
        return false;
    }
    const Reason reason =
        reasonFor(noWifi ? status.problem : AssistantError::None, os().devices.problem(), music);
    ui::notice(c, reason.headline, reason.detail);
    return true;
}

void weatherNotice(Canvas& c)
{
    const NetworkStatus status = os().network.status();
    const DeviceError problem = os().devices.weatherProblem();
    Reason reason = reasonFor(status.wifi ? AssistantError::None : status.problem, problem, false);
    if (status.wifi) {
        if (problem == DeviceError::NotConfigured) {
            reason.detail = "Weather is off on the server.";
        } else if (problem == DeviceError::Unavailable) {
            reason = {"NO WEATHER RIGHT NOW", "Trying again every minute."};
        } else if (problem == DeviceError::None && !status.features.known &&
                   status.problem != AssistantError::None &&
                   status.problem != AssistantError::Connecting) {
            // The server has to say first that it has weather
            reason = {assistantErrorText(status.problem), kRetrying};
        } else if (reason.detail == kRetrying) {
            reason.detail = "Trying again every minute.";
        }
    }
    ui::notice(c, reason.headline, reason.detail);
}

void retryDevices()
{
    os().network.retry();
    os().devices.refresh();
    os().devices.refreshWeather();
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
