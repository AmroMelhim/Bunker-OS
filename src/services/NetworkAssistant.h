// The assistant on the home server. The waiting happens in the network task.
#pragma once

#include "network/NetworkManager.h"
#include "services/AssistantService.h"

class NetworkAssistant : public IAssistantService {
public:
    explicit NetworkAssistant(NetworkManager& network) : _network(network) {}

    bool begin();
    void submit(const int16_t* recording, uint32_t samples) override;
    void cancel() override;
    void update(uint32_t now) override;
    RequestState state() const override { return _state; }
    const AssistantReply& reply() const override { return _reply; }
    AssistantError unavailable() const override { return _network.status().problem; }
    uint32_t timeoutMs() const override;

    float lastAnswerSeconds() const { return _lastAnswerSeconds; }  // 0 before the first one

private:
    void run(uint32_t ticket);
    void publish(uint32_t ticket, const Answer& answer, bool finished);

    NetworkManager& _network;
    int16_t* _audio = nullptr;
    AssistantReply _reply;
    RequestState _state = RequestState::Idle;
    float _lastAnswerSeconds = 0.0f;
    const int16_t* _recording = nullptr;
    uint32_t _samples = 0;
    volatile uint32_t _ticket = 0;  // Counts up. A job with an older ticket stops

    // From the network task to update(), guarded by _lock
    SemaphoreHandle_t _lock = nullptr;
    AssistantReply _incoming;
    uint32_t _incomingTicket = 0;
    float _incomingSeconds = 0.0f;
    bool _incomingFinished = false;
    volatile bool _incomingNew = false;
};
