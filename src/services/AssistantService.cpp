#include "services/AssistantService.h"

#include <math.h>

#include "config/AppConfig.h"
#include "esp_heap_caps.h"

namespace {
constexpr uint32_t kReplySamples = config::kSampleRate * 5 / 2;
constexpr uint32_t kThinkMs = 2200;
constexpr uint32_t kSamplesPerUpdate = 1000;  // Small pieces, so the face keeps moving
}  // namespace

bool MockAssistantService::begin()
{
    _audio = static_cast<int16_t*>(heap_caps_malloc(kReplySamples * sizeof(int16_t),
                                                    MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    return _audio != nullptr;
}

void MockAssistantService::submit(const int16_t* recording, uint32_t samples)
{
    (void)recording;
    _state = _audio != nullptr ? RequestState::Pending : RequestState::Failure;
    _submittedAt = millis();
    _made = 0;
    _syllablePosition = _syllableLength = 0;
    _reply = AssistantReply();
    _reply.simulated = true;
    snprintf(_reply.text, sizeof(_reply.text),
             "I recorded %.1f seconds of you. No real assistant is connected yet.",
             static_cast<float>(samples) / config::kSampleRate);
}

void MockAssistantService::update(uint32_t now)
{
    if (_state != RequestState::Pending || _outcome == Outcome::NoAnswer) {
        return;
    }
    if (_made < kReplySamples) {
        babble(min(kSamplesPerUpdate, kReplySamples - _made));
    }
    if (now - _submittedAt < kThinkMs) {
        return;
    }
    if (_outcome == Outcome::Error) {
        _state = RequestState::Failure;
    } else if (_made >= kReplySamples) {
        _reply.audio = _audio;
        _reply.samples = kReplySamples;
        _state = RequestState::Success;
    }
}

// Syllables of a gliding tone with a few harmonics, separated by short gaps.
void MockAssistantService::babble(uint32_t samples)
{
    for (uint32_t i = 0; i < samples; ++i) {
        if (_syllablePosition >= _syllableLength) {
            _syllablePosition = 0;
            _syllableLength = config::kSampleRate * random(90, 210) / 1000;
            _pitch = random(260, 620);
            _glide = random(-220, 260);
        }
        const float t = static_cast<float>(_syllablePosition++) / _syllableLength;
        const float voiced = t < 0.82f ? sinf(t / 0.82f * static_cast<float>(M_PI)) : 0.0f;
        _phase += 2.0f * static_cast<float>(M_PI) * (_pitch + _glide * t) / config::kSampleRate;
        if (_phase > 2.0f * static_cast<float>(M_PI)) {
            _phase -= 2.0f * static_cast<float>(M_PI);
        }
        const float wave = sinf(_phase) + 0.45f * sinf(2.0f * _phase) + 0.25f * sinf(3.0f * _phase);
        _audio[_made++] = static_cast<int16_t>(wave * voiced * 7000.0f);
    }
}
