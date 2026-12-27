#include "ui/VoiceOverlay.h"

#include "config/AppConfig.h"
#include "core/System.h"
#include "ui/Ui.h"

void VoiceOverlay::onVoice(bool pressed)
{
    AudioManager& audio = os().audio;
    if (pressed) {
        if (os().voiceCapacity == 0) {
            os().screens.toast("AUDIO UNAVAILABLE");
            return;
        }
        os().assistant.cancel();  // Speaking again replaces the request or reply in progress
        _errorsBefore = audio.snapshot().errorCount;
        _ticket = audio.startRecording(os().voiceBuffer, os().voiceCapacity);
        _phase = Phase::Listening;
    } else if (_phase == Phase::Listening) {
        audio.stopRecording();
    }
}

void VoiceOverlay::onInput(InputEvent event)
{
    switch (event) {
        case InputEvent::BackPressed:
        case InputEvent::BackLongPressed:
            os().assistant.cancel();
            os().audio.cancel();
            close();
            os().sound(Tone::Back);
            break;
        case InputEvent::ActionPressed:
            if (_phase == Phase::Speaking) {
                speak();
            }
            break;
        case InputEvent::EncoderLeft:
        case InputEvent::EncoderRight:
            os().screens.showVolume(event == InputEvent::EncoderRight ? 1 : -1);
            break;
        default:
            break;
    }
}

void VoiceOverlay::close()
{
    _phase = Phase::Closed;
    os().screens.invalidate();
}

void VoiceOverlay::fail(const char* message)
{
    close();
    os().face.react(Expression::Error, 3000);
    os().sound(Tone::Error);
    os().screens.toast(message);
}

bool VoiceOverlay::canReplay() const { return os().assistant.reply().samples > 0; }

void VoiceOverlay::replay()
{
    if (canReplay()) {
        speak();
    }
}

void VoiceOverlay::speak()
{
    const AssistantReply& reply = os().assistant.reply();
    _errorsBefore = os().audio.snapshot().errorCount;
    os().audio.play(reply.audio, reply.samples);
    _phase = Phase::Speaking;
}

void VoiceOverlay::update(uint32_t now)
{
    if (_phase == Phase::Closed) {
        return;
    }
    const AudioSnapshot audio = os().audio.snapshot();
    if (audio.errorCount != _errorsBefore) {
        os().assistant.cancel();
        fail("AUDIO ERROR");
        return;
    }
    switch (_phase) {
        case Phase::Listening:
            // Ends on release, or by itself when the buffer is full.
            if (audio.finishedTicket != _ticket) {
                break;
            }
            if (audio.finishedSamples < config::kMinRecordingMs * config::kSampleRate / 1000) {
                close();
                os().face.react(Expression::Confused, 2000);
                os().screens.toast("HOLD ORANGE TO TALK");
                break;
            }
            os().assistant.submit(os().voiceBuffer, audio.finishedSamples);
            _submittedAt = now;
            _phase = Phase::Thinking;
            break;

        case Phase::Thinking:
            if (os().assistant.state() == RequestState::Success) {
                speak();
            } else if (os().assistant.state() == RequestState::Failure) {
                os().assistant.cancel();
                fail("ASSISTANT ERROR");
            } else if (static_cast<int32_t>(now - _submittedAt) >=
                       static_cast<int32_t>(config::kAssistantTimeoutMs)) {
                os().assistant.cancel();
                fail("NO ANSWER: TIMED OUT");
            }
            break;

        case Phase::Speaking:
            if (audio.activity == AudioActivity::Idle) {
                close();
                os().face.react(Expression::Happy, 1800);
            }
            break;

        case Phase::Closed:
            break;
    }
}

void VoiceOverlay::render(Canvas& c)
{
    using namespace theme;
    const AudioSnapshot audio = os().audio.snapshot();
    if (_phase == Phase::Listening) {
        ui::statusBar(c, "LISTENING");
        os().face.draw(c, 160, 63, 1.0f, kBackground);
        char label[24];
        snprintf(label, sizeof(label), "%.1f/%us",
                 static_cast<float>(audio.positionSamples) / config::kSampleRate,
                 static_cast<unsigned>(os().voiceCapacity / config::kSampleRate));
        ui::text(c, label, 312, 143, ui::Font::Small, kText, ui::Align::Right);
        ui::segmentedBar(c, 8, 131, 236, 12, audio.positionSamples * 100 / os().voiceCapacity, 30,
                         kRed);
        ui::footer(c, "CANCEL", "RELEASE TO SEND", nullptr);
    } else if (_phase == Phase::Thinking) {
        ui::statusBar(c, "THINKING");
        os().face.draw(c, 160, 74, 1.0f, kBackground);
        ui::footer(c, "CANCEL", nullptr, nullptr);
    } else {
        const AssistantReply& reply = os().assistant.reply();
        ui::statusBar(c, reply.simulated ? "SIMULATED REPLY" : "SPEAKING");
        os().face.draw(c, 160, 58, 0.85f, kBackground);
        ui::wrappedText(c, reply.text, 160, 126, 300, 16, 2, ui::Font::Small, kText);
        ui::footer(c, "STOP", nullptr, "REPLAY");
    }
}
