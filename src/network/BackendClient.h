// The backend's HTTP API. Every call blocks until it is done or stop() returns true, so only
// the network task uses it. No Arduino code, so it can also run on a PC against a test server.
#pragma once

#include <functional>
#include <stddef.h>
#include <stdint.h>

#include "network/Http.h"
#include "network/NetworkConfig.h"
#include "services/AssistantError.h"

// What is switched on at the server
struct NetworkFeatures {
    bool known = false;
    bool controls = false;
    bool media = false;
    bool lyrics = false;
    bool weather = false;
    bool homeControl = false;  // Spoken commands go to Home Assistant first
};

struct ServerCheck {
    AssistantError error = AssistantError::ServerDown;
    bool modelLoaded = false;  // False makes the first answer slow
    char version[16] = "";
    NetworkFeatures features;
};

// All texts are plain ASCII, ready to draw.
struct Answer {
    AssistantError error = AssistantError::None;
    char question[200] = "";  // What the server heard
    char text[600] = "";
    bool triedHome = false;   // Home Assistant had the first look at the question
    uint32_t samples = 0;     // 0 when the server could not speak the answer
    uint32_t sendMs = 0;
    uint32_t workMs = 0;      // From accepted to answered
    uint32_t fetchMs = 0;
};

class BackendClient {
public:
    using Stop = http::Stop;
    using Heard = std::function<void(const char* question)>;

    bool begin();
    ServerCheck check(const NetworkConfig& server, const Stop& stop);

    // Sends 16 kHz mono samples and waits for the spoken answer, which is written to audio.
    // heard is called once, as soon as the server knows what was said.
    Answer ask(const NetworkConfig& server, const int16_t* recording, uint32_t samples,
               int16_t* audio, uint32_t capacity, const Stop& stop, const Heard& heard);

private:
    AssistantError exchange(const NetworkConfig& server, http::Request& request, int& status,
                            const Stop& stop);
    AssistantError waitForAnswer(const NetworkConfig& server, const char* id, bool& speech,
                                 Answer& answer, const Stop& stop, const Heard& heard);
    AssistantError fetchAudio(const NetworkConfig& server, const char* id, int16_t* audio,
                              uint32_t capacity, uint32_t& samples, const Stop& stop);
    void cancel(const NetworkConfig& server, const char* id);

    char* _body = nullptr;  // The last JSON reply
};
