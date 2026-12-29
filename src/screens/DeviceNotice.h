// What the Home, Music and Weather screens show and do while they have nothing from the server.
#pragma once

#include "hardware/DisplayManager.h"

// Draws the reason and returns true, or returns false when the values can be shown.
bool deviceNotice(Canvas& c, bool known, bool music);
void weatherNotice(Canvas& c);  // Why there is no weather to show
void retryDevices();
// Sends a command with its sound. Says so when too many are waiting.
struct DeviceCommand;
void sendToDevices(const DeviceCommand& command);
