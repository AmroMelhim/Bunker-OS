// What the OS needs from an assistant. The mock below stands in until the homelab backend
// exists; a network version implements the same interface.
#pragma once

#include <Arduino.h>

enum class RequestState : uint8_t { Idle, Pending, Success, Failure };

struct AssistantReply {
    char text[96] = "";
    const int16_t* audio = nullptr;  // 16 kHz mono, valid until the next submit()
    uint32_t samples = 0;
    bool simulated = false;          // Shown to the user, so a mock never passes for the real thing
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
};

// Pretends to work for a moment, then answers with robot babble.
class MockAssistantService : public IAssistantService {
public:
    enum class Outcome : uint8_t { Normal, Error, NoAnswer, Count };

    bool begin();
    void submit(const int16_t* recording, uint32_t samples) override;
    void cancel() override { _state = RequestState::Idle; }
    void update(uint32_t now) override;
    RequestState state() const override { return _state; }
    const AssistantReply& reply() const override { return _reply; }

    // Lets the assistant screen try out what happens when a real server fails.
    Outcome outcome() const { return _outcome; }
    void setOutcome(Outcome outcome) { _outcome = outcome; }

private:
    void babble(uint32_t samples);

    int16_t* _audio = nullptr;
    AssistantReply _reply;
    RequestState _state = RequestState::Idle;
    Outcome _outcome = Outcome::Normal;
    uint32_t _submittedAt = 0;
    uint32_t _made = 0;  // Reply samples generated so far
    float _phase = 0.0f;
    float _pitch = 0.0f;
    float _glide = 0.0f;
    uint32_t _syllableLength = 0;
    uint32_t _syllablePosition = 0;
};
