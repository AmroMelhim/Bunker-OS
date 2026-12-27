#include "screens/DiagnosticsScreens.h"

#include "config/AppConfig.h"
#include "core/System.h"

using namespace theme;

// ---- Menu ----

namespace {
const char* const kTests[] = {"CONTROLS", "MICROPHONE", "SPEAKER", "RECORD + PLAY", "FACE"};
constexpr int kTestCount = 5;
}  // namespace

bool DiagnosticsScreen::onInput(InputEvent event)
{
    switch (event) {
        case InputEvent::EncoderLeft:
        case InputEvent::EncoderRight:
            if (_list.move(event == InputEvent::EncoderRight ? 1 : -1, kTestCount)) {
                os().sound(Tone::Move);
            }
            return true;
        case InputEvent::ConfirmPressed: {
            os().sound(Tone::Select);
            Screen* screen = nullptr;
            switch (_list.selected()) {
                case 0: screen = new ControlsTestScreen(); break;
                case 1: screen = new MicrophoneTestScreen(); break;
                case 2: screen = new SpeakerTestScreen(); break;
                case 3: screen = new RecordingTestScreen(); break;
                default: screen = new FaceTestScreen(); break;
            }
            os().screens.push(std::unique_ptr<Screen>(screen));
            return true;
        }
        default:
            return false;
    }
}

void DiagnosticsScreen::render(Canvas& c)
{
    ui::statusBar(c, "DIAGNOSTICS");
    for (int i = 0; i < kTestCount; ++i) {
        ui::listRow(c, i, i == _list.selected(), kTests[i], ">");
    }
    ui::footer(c, "BACK", "OPEN", nullptr);
}

// ---- Controls ----

bool ControlsTestScreen::onInput(InputEvent event)
{
    switch (event) {
        case InputEvent::EncoderLeft: --_knob; break;
        case InputEvent::EncoderRight: ++_knob; break;
        case InputEvent::ConfirmPressed: ++_presses[static_cast<int>(Control::Encoder)]; break;
        case InputEvent::BackPressed: ++_presses[static_cast<int>(Control::Red)]; break;
        case InputEvent::ActionPressed: ++_presses[static_cast<int>(Control::Green)]; break;
        case InputEvent::VoicePressed: ++_presses[static_cast<int>(Control::Orange)]; break;
        default: return true;
    }
    os().sound(Tone::Move);
    return true;
}

void ControlsTestScreen::render(Canvas& c)
{
    static const struct { Control control; const char* name; uint16_t colour; } kCells[] = {
        {Control::Red, "RED", kRed},
        {Control::Encoder, "KNOB", kText},
        {Control::Orange, "ORANGE", kOrange},
        {Control::Green, "GREEN", kGreen}};
    ui::statusBar(c, "CONTROLS TEST");
    for (int i = 0; i < 4; ++i) {
        const int x = 6 + i * 78;
        const bool down = os().input.isDown(kCells[i].control);
        c.fillRect(x, 28, 74, 62, down ? kCells[i].colour : kPanel);
        c.drawRect(x, 28, 74, 62, kCells[i].colour);
        const uint16_t colour = down ? kDeepBlack : kText;
        ui::text(c, kCells[i].name, x + 37, 45, ui::Font::Small, colour, ui::Align::Centre);
        char count[8];
        snprintf(count, sizeof(count), "%d", _presses[static_cast<int>(kCells[i].control)]);
        ui::text(c, count, x + 37, 76, ui::Font::Title, colour, ui::Align::Centre);
    }
    char knob[16];
    snprintf(knob, sizeof(knob), "%+d", _knob);
    ui::text(c, "KNOB TURN", 12, 125, ui::Font::Body, kTextDim);
    ui::text(c, _knob == 0 ? "0" : knob, 160, 131, ui::Font::Huge, kOrange, ui::Align::Centre);
    ui::text(c, "right +  left -", 308, 125, ui::Font::Small, kTextMuted, ui::Align::Right);
    ui::footer(c, "HOLD TO LEAVE", nullptr, nullptr);
}

// ---- Microphone ----

void MicrophoneTestScreen::onEnter()
{
    _startedAt = millis();
    os().audio.startMonitor();
}

void MicrophoneTestScreen::onExit() { os().audio.cancel(); }

void MicrophoneTestScreen::update(uint32_t now)
{
    // Restart after the orange-button recorder used the microphone, or after an error.
    if (os().audio.snapshot().activity == AudioActivity::Idle && now - _startedAt >= 1000) {
        _startedAt = now;
        os().audio.startMonitor();
    }
}

void MicrophoneTestScreen::render(Canvas& c)
{
    const AudioSnapshot audio = os().audio.snapshot();
    _history[_next] = audio.level.levelPercent;
    _next = (_next + 1) % kHistory;

    ui::statusBar(c, "MICROPHONE TEST");
    char label[32];
    snprintf(label, sizeof(label), "LEVEL %d%%", audio.level.levelPercent);
    ui::text(c, label, 12, 42, ui::Font::Body, kText);
    snprintf(label, sizeof(label), "PEAK %d%%", audio.level.peakPercent);
    ui::text(c, label, 308, 42, ui::Font::Body, kTextDim, ui::Align::Right);
    ui::segmentedBar(c, 12, 50, 298, 16, audio.level.levelPercent, 30);
    c.fillRect(10, 74, 300, 68, kDeepBlack);
    c.drawRect(10, 74, 300, 68, kBorder);
    for (int i = 0; i < kHistory; ++i) {
        const int height = 2 + _history[(_next + i) % kHistory] * 60 / 100;
        c.fillRect(12 + i * 4, 108 - height / 2, 3, height, kOrange);
    }
    if (audio.activity == AudioActivity::Idle && audio.lastError != nullptr) {
        ui::text(c, audio.lastError, 160, 112, ui::Font::Body, kRed, ui::Align::Centre);
    }
    ui::footer(c, "BACK", nullptr, nullptr);
}

// ---- Speaker ----

void SpeakerTestScreen::onExit() { os().audio.cancel(); }

bool SpeakerTestScreen::onInput(InputEvent event)
{
    AudioManager& audio = os().audio;
    switch (event) {
        case InputEvent::ConfirmPressed:
            audio.cancel();
            audio.playTone(Tone::Test);
            return true;
        case InputEvent::EncoderLeft:
        case InputEvent::EncoderRight:
            os().screens.showVolume(event == InputEvent::EncoderRight ? 1 : -1);
            return true;
        default:
            return false;
    }
}

void SpeakerTestScreen::render(Canvas& c)
{
    ui::statusBar(c, "SPEAKER TEST");
    ui::text(c, "VOLUME", 12, 66, ui::Font::Body, kTextDim);
    ui::volumeBar(c, 110, 54, 200, 16);
    ui::text(c, "Test tone: 440 Hz, 1 kHz, 2 kHz", 160, 110, ui::Font::Small, kTextDim,
             ui::Align::Centre);
    ui::footer(c, "BACK", "PLAY TONE", nullptr);
}

// ---- Record and play ----

void RecordingTestScreen::onExit() { os().audio.cancel(); }

void RecordingTestScreen::playBack()
{
    if (_samples > 0) {
        os().audio.play(os().voiceBuffer, _samples);
    }
}

bool RecordingTestScreen::onInput(InputEvent event)
{
    switch (event) {
        case InputEvent::VoicePressed:
            if (os().voiceCapacity > 0) {
                _samples = 0;
                _errorsBefore = os().audio.snapshot().errorCount;
                _ticket = os().audio.startRecording(os().voiceBuffer, os().voiceCapacity);
            }
            return true;
        case InputEvent::VoiceReleased:
            if (_ticket != 0) {
                os().audio.stopRecording();
            }
            return true;
        case InputEvent::ActionPressed:
            if (_ticket == 0) {
                playBack();
            }
            return true;
        case InputEvent::EncoderLeft:
        case InputEvent::EncoderRight:
            os().screens.showVolume(event == InputEvent::EncoderRight ? 1 : -1);
            return true;
        default:
            return false;
    }
}

void RecordingTestScreen::update(uint32_t)
{
    const AudioSnapshot audio = os().audio.snapshot();
    if (_ticket != 0 && audio.finishedTicket == _ticket) {
        _ticket = 0;
        if (audio.errorCount != _errorsBefore) {
            os().screens.toast("AUDIO ERROR");
        } else if (audio.finishedSamples < config::kMinRecordingMs * config::kSampleRate / 1000) {
            os().screens.toast("HOLD ORANGE LONGER");
        } else {
            _samples = audio.finishedSamples;
            playBack();
        }
    }
}

void RecordingTestScreen::render(Canvas& c)
{
    const AudioSnapshot audio = os().audio.snapshot();
    const bool recording = _ticket != 0;
    const bool playing = audio.activity == AudioActivity::Playing;
    ui::statusBar(c, recording ? "RECORDING" : playing ? "PLAYING BACK" : "RECORD + PLAY");
    os().face.draw(c, 160, 63, 1.0f, kBackground);
    if (recording || playing) {
        char label[24];
        snprintf(label, sizeof(label), "%.1f/%.1fs",
                 static_cast<float>(audio.positionSamples) / config::kSampleRate,
                 static_cast<float>(audio.lengthSamples) / config::kSampleRate);
        ui::text(c, label, 312, 143, ui::Font::Small, kText, ui::Align::Right);
        ui::segmentedBar(c, 8, 131, 230, 12,
                         audio.lengthSamples == 0
                             ? 0
                             : audio.positionSamples * 100 / audio.lengthSamples,
                         30, recording ? kRed : kOrange);
    } else {
        ui::text(c, "Hold orange, talk, then release.", 160, 141, ui::Font::Small, kTextDim,
                 ui::Align::Centre);
    }
    ui::footer(c, "BACK", nullptr, _samples > 0 && !recording ? "REPLAY" : nullptr);
}

// ---- Face ----

void FaceTestScreen::onEnter() { os().face.force(static_cast<Expression>(_index)); }
void FaceTestScreen::onExit() { os().face.force(Expression::Count); }

bool FaceTestScreen::onInput(InputEvent event)
{
    constexpr int kCount = static_cast<int>(Expression::Count);
    switch (event) {
        case InputEvent::EncoderLeft:
        case InputEvent::EncoderRight:
            _index = (_index + (event == InputEvent::EncoderRight ? 1 : kCount - 1)) % kCount;
            os().face.force(static_cast<Expression>(_index));
            os().sound(Tone::Move);
            return true;
        case InputEvent::ActionPressed:
            _small = !_small;
            os().sound(Tone::Select);
            return true;
        default:
            return false;
    }
}

void FaceTestScreen::render(Canvas& c)
{
    ui::statusBar(c, expressionName(static_cast<Expression>(_index)));
    os().face.draw(c, 160, _small ? 76 : 72, _small ? 0.5f : 1.0f, kBackground);
    ui::footer(c, "BACK", "TURN TO CHANGE", _small ? "LARGE" : "SMALL");
}

// ---- System info ----

void SystemInfoScreen::render(Canvas& c)
{
    const PowerManager& power = os().power;
    char value[32];
    ui::statusBar(c, "SYSTEM INFO");

    int y = 40;
    auto row = [&](const char* label, const char* text, uint16_t colour) {
        ui::text(c, label, 12, y, ui::Font::Small, kTextDim);
        ui::text(c, text, 308, y, ui::Font::Small, colour, ui::Align::Right);
        y += 17;
    };
    row("Firmware", config::kVersion, kText);
    snprintf(value, sizeof(value), "%u ms", static_cast<unsigned>(os().frameMs()));
    row("Frame time", value, kText);
    snprintf(value, sizeof(value), "%u KB, PSRAM %u KB",
             static_cast<unsigned>(ESP.getFreeHeap() / 1024),
             static_cast<unsigned>(ESP.getFreePsram() / 1024));
    row("Free memory", value, kText);
    row("USB power", power.usbPresent() ? "Connected" : "Not connected",
        power.usbPresent() ? kOrange : kText);
    snprintf(value, sizeof(value), "%d.%02d V", power.supplyMv() / 1000,
             power.supplyMv() % 1000 / 10);
    row("Supply voltage", value, kText);
    snprintf(value, sizeof(value), "%d%%%s", power.batteryPercent(),
             power.batteryIsPlaceholder() ? " (placeholder)" : "");
    row("Battery", value, power.batteryIsPlaceholder() ? kTextMuted : kText);
    row("Charging", "See the board's red LED", kTextMuted);
    ui::footer(c, "BACK", nullptr, nullptr);
}
