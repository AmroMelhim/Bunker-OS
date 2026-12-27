// What the OS needs to process a finished note. The future backend transcribes, titles and
// stores it; the mock only waits.
#pragma once

#include <Arduino.h>

#include "services/AssistantService.h"

class INotesService {
public:
    virtual ~INotesService() = default;
    virtual void submit(const int16_t* audio, uint32_t samples) = 0;
    virtual void cancel() = 0;
    virtual void update(uint32_t now) = 0;
    virtual RequestState state() const = 0;
};

class MockNotesService : public INotesService {
public:
    void submit(const int16_t*, uint32_t) override
    {
        _state = RequestState::Pending;
        _submittedAt = millis();
    }
    void cancel() override { _state = RequestState::Idle; }
    void update(uint32_t now) override
    {
        if (_state == RequestState::Pending && now - _submittedAt >= 1500) {
            _state = RequestState::Success;
        }
    }
    RequestState state() const override { return _state; }

private:
    RequestState _state = RequestState::Idle;
    uint32_t _submittedAt = 0;
};
