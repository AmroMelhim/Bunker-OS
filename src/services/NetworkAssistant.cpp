#include "services/NetworkAssistant.h"

#include "config/AppConfig.h"
#include "esp_heap_caps.h"

namespace {
constexpr uint32_t kCapacity = config::kSampleRate * config::kMaxReplySeconds;
}

bool NetworkAssistant::begin()
{
    _lock = xSemaphoreCreateMutex();
    _audio = static_cast<int16_t*>(
        heap_caps_malloc(kCapacity * sizeof(int16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    return _lock != nullptr && _audio != nullptr;
}

uint32_t NetworkAssistant::timeoutMs() const
{
    return _network.status().modelLoaded ? config::kAssistantTimeoutMs
                                         : config::kModelLoadTimeoutMs;
}

void NetworkAssistant::submit(const int16_t* recording, uint32_t samples)
{
    _reply = AssistantReply();
    _recording = recording;
    _samples = samples;
    const uint32_t ticket = _ticket + 1;
    _ticket = ticket;
    const bool started =
        _audio != nullptr && _lock != nullptr &&
        _network.submit(
            [](void* self, uint32_t job) { static_cast<NetworkAssistant*>(self)->run(job); }, this,
            ticket);
    _state = started ? RequestState::Pending : RequestState::Failure;
    _reply.error = started ? AssistantError::None : AssistantError::Other;
}

void NetworkAssistant::cancel()
{
    if (_state == RequestState::Pending) {
        _ticket = _ticket + 1;
    }
    _state = RequestState::Idle;
}

void NetworkAssistant::update(uint32_t)
{
    if (!_incomingNew) {
        return;
    }
    xSemaphoreTake(_lock, portMAX_DELAY);
    _incomingNew = false;
    if (_state == RequestState::Pending && _incomingTicket == _ticket) {
        _reply = _incoming;
        if (_incomingFinished) {
            _state = _reply.error == AssistantError::None ? RequestState::Success
                                                          : RequestState::Failure;
            if (_state == RequestState::Success) {
                _lastAnswerSeconds = _incomingSeconds;
            }
        }
    }
    xSemaphoreGive(_lock);
}

// Network task
void NetworkAssistant::publish(uint32_t ticket, const Answer& answer, bool finished)
{
    xSemaphoreTake(_lock, portMAX_DELAY);
    _incoming.error = answer.error;
    memcpy(_incoming.question, answer.question, sizeof(_incoming.question));
    memcpy(_incoming.text, answer.text, sizeof(_incoming.text));
    // The server asks Home Assistant first about everything except the weather.
    const NetworkFeatures features = _network.status().features;
    _incoming.aboutWeather = finished && answer.error == AssistantError::None &&
                             features.weather && features.homeControl && !answer.triedHome;
    _incoming.audio = _audio;
    _incoming.samples = answer.samples;
    _incomingSeconds = (answer.sendMs + answer.workMs + answer.fetchMs) / 1000.0f;
    _incomingTicket = ticket;
    _incomingFinished = finished;
    _incomingNew = true;
    xSemaphoreGive(_lock);
}

// Network task
void NetworkAssistant::run(uint32_t ticket)
{
    Answer answer;
    if (ticket != _ticket) {
        return;
    }
    if (!_network.online()) {
        answer.error = AssistantError::NoWifi;
        publish(ticket, answer, true);
        return;
    }
    answer = _network.backend().ask(
        _network.activeConfig(), _recording, _samples, _audio, kCapacity,
        [this, ticket] { return ticket != _ticket || !_network.online(); },
        [this, ticket](const char* question) {
            Answer heard;
            snprintf(heard.question, sizeof(heard.question), "%s", question);
            publish(ticket, heard, false);
        });
    if (ticket != _ticket) {
        Serial.println("ASSISTANT: cancelled");
        return;
    }
    if (answer.error == AssistantError::Stopped) {
        answer.error = AssistantError::NoWifi;
    }
    // What was said stays private, so only times and outcomes are printed.
    if (answer.error == AssistantError::None) {
        Serial.printf("ASSISTANT: answered in %.1f s (sending %.1f, server %.1f, fetching %.1f), "
                      "%.1f s of speech\n",
                      (answer.sendMs + answer.workMs + answer.fetchMs) / 1000.0f,
                      answer.sendMs / 1000.0f, answer.workMs / 1000.0f, answer.fetchMs / 1000.0f,
                      static_cast<float>(answer.samples) / config::kSampleRate);
    } else {
        Serial.printf("ASSISTANT: %s\n", assistantErrorText(answer.error));
        _network.reportProblem(answer.error);
    }
    publish(ticket, answer, true);
}
