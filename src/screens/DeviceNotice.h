// What the Home and Music screens show and do while they have nothing from the server.
#pragma once

#include "hardware/DisplayManager.h"

// Draws the reason and returns true, or returns false when the values can be shown.
bool deviceNotice(Canvas& c, const char* title, bool known, bool music);
void retryDevices();
// Sends a command with its sound. Says so when too many are waiting.
struct DeviceCommand;
void sendToDevices(const DeviceCommand& command);
