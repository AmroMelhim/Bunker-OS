// The commands in the USB serial monitor: network setup and status.
#pragma once

#include <Arduino.h>

#include "network/NetworkManager.h"
#include "network/SetupDialog.h"

class SerialConsole {
public:
    explicit SerialConsole(NetworkManager& network)
        : _network(network), _dialog([this](const char* text) { print(text); })
    {
    }
    void update();

private:
    void print(const char* text);
    void showStatus();

    NetworkManager& _network;
    SetupDialog _dialog;
    // Waiting text. The USB port drops what doesn't fit its small buffer, so it goes out in parts.
    char _out[1024];
    size_t _held = 0;
};
