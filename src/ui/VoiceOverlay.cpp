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
        const AssistantError problem = os().assistant.unavailable();
        if (problem != AssistantError::None) {
            os().assistant.cancel();
            audio.cancel();
            os().network.retry();
            fail(problem);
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

void VoiceOverlay::fail(const char* message, Expression expression)
{
    close();
    os().face.react(expression, 3000);
    os().sound(Tone::Error);
    os().screens.toast(message);
}

void VoiceOverlay::fail(AssistantError error)
{
    fail(assistantErrorText(error),
         error == AssistantError::NoSpeech ? Expression::Confused : Expression::Error);
}

// About as long as it takes to read the answer.
uint32_t VoiceOverlay::readingMs() const
{
    return 3000 + strlen(os().assistant.reply().text) * 60;
}

bool VoiceOverlay::canReplay() const { return os().assistant.reply().samples > 0; }

void VoiceOverlay::replay()
{
    if (canReplay()) {
        _aboutWeather = false;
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
            _timeoutMs = os().assistant.timeoutMs();
            _phase = Phase::Thinking;
            break;

        case Phase::Thinking:
            if (os().assistant.state() == RequestState::Success) {
                _aboutWeather = os().assistant.reply().aboutWeather && os().screens.openWeather();
                if (canReplay()) {
                    speak();
                } else {
                    _readingAt = now;
                    _phase = Phase::Reading;
                }
            } else if (os().assistant.state() == RequestState::Failure) {
                os().assistant.cancel();
                fail(os().assistant.reply().error);
            } else if (static_cast<int32_t>(now - _submittedAt) >=
                       static_cast<int32_t>(_timeoutMs)) {
                os().assistant.cancel();
                fail(AssistantError::TimedOut);
            }
            break;

        case Phase::Speaking:
            if (audio.activity == AudioActivity::Idle) {
                close();
                os().face.react(Expression::Happy, 1800);
            }
            break;

        case Phase::Reading:
            if (static_cast<int32_t>(now - _readingAt) >= static_cast<int32_t>(readingMs())) {
                close();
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
        os().face.draw(c, 160, 72, 1.0f, kBackground);
        char label[24];
        snprintf(label, sizeof(label), "%.1f/%us",
                 static_cast<float>(audio.positionSamples) / config::kSampleRate,
                 static_cast<unsigned>(os().voiceCapacity / config::kSampleRate));
        ui::text(c, label, 312, 160, ui::Font::Small, kText, ui::Align::Right);
        ui::segmentedBar(c, 8, 150, 236, 10, audio.positionSamples * 100 / os().voiceCapacity, 30,
                         kRed);
    } else if (_phase == Phase::Thinking) {
        const char* question = os().assistant.reply().question;
        const char* note = question[0] != '\0' ? question
                           : _timeoutMs > config::kAssistantTimeoutMs
                               ? "Loading the AI model. This can take a minute."
                               : "";
        os().face.draw(c, 160, 64, 0.95f, kBackground);
        ui::wrappedText(c, note, 160, 142, 304, 17, 2, ui::Font::Small, kTextDim);
    } else {
        const bool speaking = _phase == Phase::Speaking;
        const float progress =
            !speaking ? static_cast<float>(millis() - _readingAt) / readingMs()
            : audio.lengthSamples > 0
                ? static_cast<float>(audio.positionSamples) / audio.lengthSamples
                : 0.0f;
        os().face.draw(c, 160, 64, 0.95f, kBackground);
        ui::pagedText(c, os().assistant.reply().text, 160, 142, 304, 17, 2, ui::Font::Small, kText,
                      progress);
    }
}
