#include "ui/VoiceOverlay.h"

#include "config/AppConfig.h"
#include "core/System.h"
#include "ui/Ui.h"

void VoiceOverlay::onVoice(bool pressed)
{
    AudioManager& audio = os().audio;
    if (pressed) {
        const AudioSnapshot now = audio.snapshot();
        if (now.capacitySamples == 0) {
            os().screens.toast("AUDIO UNAVAILABLE");
            return;
        }
        _errorsBefore = now.errorCount;
        audio.startRecording();
        _phase = Phase::Recording;
    } else if (_phase == Phase::Recording) {
        audio.stopRecording();
    }
}

void VoiceOverlay::onInput(InputEvent event)
{
    if (event == InputEvent::BackPressed || event == InputEvent::BackLongPressed) {
        os().audio.cancel();
        close();
        os().sound(Tone::Back);
    } else if (_phase == Phase::Playing && event == InputEvent::EncoderLeft) {
        os().screens.showVolume(-1);
    } else if (_phase == Phase::Playing && event == InputEvent::EncoderRight) {
        os().screens.showVolume(1);
    }
}

void VoiceOverlay::close()
{
    _phase = Phase::Closed;
    os().screens.invalidate();
}

void VoiceOverlay::update()
{
    if (_phase == Phase::Closed) {
        return;
    }
    const AudioSnapshot audio = os().audio.snapshot();
    if (audio.activity != AudioActivity::Idle) {
        return;
    }
    // The audio task finished this phase, because of a release, a full buffer or an error.
    if (audio.errorCount != _errorsBefore) {
        close();
        os().face.react(Expression::Error, 3000);
        os().screens.toast("AUDIO ERROR");
    } else if (_phase == Phase::Playing) {
        close();
        os().face.react(Expression::Happy, 1800);
    } else if (audio.recordedSamples < config::kMinRecordingMs * config::kSampleRate / 1000) {
        close();
        os().face.react(Expression::Confused, 2000);
        os().screens.toast("HOLD ORANGE TO TALK");
    } else {
        os().audio.playRecording();
        _phase = Phase::Playing;
    }
}

void VoiceOverlay::render(Canvas& c)
{
    using namespace theme;
    const AudioSnapshot audio = os().audio.snapshot();
    const bool recording = _phase == Phase::Recording;
    const uint32_t position = recording ? audio.recordedSamples : audio.playedSamples;
    const uint32_t length = recording ? audio.capacitySamples : audio.recordedSamples;

    ui::statusBar(c, recording ? "RECORDING" : "PLAYING BACK");
    os().face.draw(c, 160, 63, 1.0f, kBackground);

    char label[24];
    snprintf(label, sizeof(label), "%.1f/%.1fs", static_cast<float>(position) / config::kSampleRate,
             static_cast<float>(length) / config::kSampleRate);
    ui::text(c, label, 312, 143, ui::Font::Small, kText, ui::Align::Right);
    ui::segmentedBar(c, 8, 131, 230, 12, length == 0 ? 0 : position * 100 / length, 30,
                     recording ? kRed : kOrange);
    ui::footer(c, "CANCEL", recording ? "RELEASE TO PLAY" : "VOLUME", nullptr);
}
