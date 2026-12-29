// What the OS needs from an assistant. Screens use only this, never the network.
#pragma once

#include <Arduino.h>

#include "services/AssistantError.h"

enum class RequestState : uint8_t { Idle, Pending, Success, Failure };

struct AssistantReply {
    AssistantError error = AssistantError::None;
    char question[200] = "";         // What was heard. Known before the answer is
    char text[600] = "";
    bool aboutWeather = false;
    const int16_t* audio = nullptr;  // 16 kHz mono, valid until the next submit()
    uint32_t samples = 0;            // 0 when there is only text
};

class IAssistantService {
public:
    virtual ~IAssistantService() = default;

    // Starts a request and returns at once. The recording must stay valid until it ends.
    virtual void submit(const int16_t* recording, uint32_t samples) = 0;
    virtual void cancel() = 0;
    virtual void update(uint32_t now) = 0;
    virtual RequestState state() const = 0;
    virtual const AssistantReply& reply() const = 0;

    // Why a request can't work right now, or None. Lets the robot say so before you speak.
    virtual AssistantError unavailable() const = 0;
    virtual uint32_t timeoutMs() const = 0;
};
