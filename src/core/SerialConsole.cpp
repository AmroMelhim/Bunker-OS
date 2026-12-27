#include "core/SerialConsole.h"

void SerialConsole::print(const char* text)
{
    const size_t length = min(strlen(text), sizeof(_out) - _held);
    memcpy(_out + _held, text, length);
    _held += length;
}

void SerialConsole::update()
{
    if (Serial.available() > 0) {
        NetworkConfig saved = _network.config();
        while (Serial.available() > 0) {
            switch (_dialog.feed(static_cast<char>(Serial.read()), saved)) {
                case SetupDialog::Action::Save:
                    _network.configure(_dialog.result());
                    saved = _dialog.result();
                    print("Saved. Connecting...\r\n");
                    break;
                case SetupDialog::Action::Forget:
                    _network.forget();
                    saved = NetworkConfig();
                    print("The Wi-Fi and server details are erased.\r\n");
                    break;
                case SetupDialog::Action::Status:
                    showStatus();
                    break;
                case SetupDialog::Action::None:
                    break;
            }
        }
    }
    const size_t room = _held > 0 ? min<size_t>(Serial.availableForWrite(), _held) : 0;
    if (room > 0) {
        Serial.write(_out, room);
        _held -= room;
        memmove(_out, _out + room, _held);
    }
}

void SerialConsole::showStatus()
{
    const NetworkConfig config = _network.config();
    const NetworkStatus status = _network.status();
    char line[200];
    snprintf(line, sizeof(line), "Wi-Fi:  %s%s%s\r\n",
             config.ssid[0] != '\0' ? config.ssid : "not set up",
             status.wifi ? ", connected as " : status.wifiProblem != nullptr ? ": " : "",
             status.wifi                     ? status.address
             : status.wifiProblem != nullptr ? status.wifiProblem
                                             : "");
    print(line);
    if (config.host[0] != '\0') {
        snprintf(line, sizeof(line), "Server: %s:%u, %s %s\r\n", config.host, config.port,
                 networkStateText(status), status.serverVersion);
        print(line);
    }
}
