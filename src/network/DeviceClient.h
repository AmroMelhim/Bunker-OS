// The backend's calls for the lights, the AC, the music and the weather. Every call blocks until it is done or
// stop() returns true, so only the device task uses it. No Arduino code, so it can also run on a
// PC against a test server.
#pragma once

#include "network/Http.h"
#include "network/NetworkConfig.h"
#include "services/DeviceState.h"
#include "services/Lyrics.h"
#include "services/Weather.h"

class DeviceClient {
public:
    using Stop = http::Stop;

    bool begin();
    // These change the result only when they return None.
    DeviceError readHome(const NetworkConfig& server, HomeState& home, const Stop& stop);
    DeviceError readMedia(const NetworkConfig& server, MediaState& media, const Stop& stop);
    DeviceError readLyrics(const NetworkConfig& server, Lyrics& lyrics, const Stop& stop);
    DeviceError readWeather(const NetworkConfig& server, Weather& weather, const Stop& stop);
    DeviceError send(const NetworkConfig& server, const DeviceCommand& command, const Stop& stop);

    const char* lastMessage() const { return _message; }  // The server's reason for a refusal

private:
    DeviceError exchange(const NetworkConfig& server, http::Request& request, char* into,
                         size_t size, http::Reply& reply, const Stop& stop);

    char* _body = nullptr;
    char _message[80] = "";
};
