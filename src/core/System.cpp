#include "core/System.h"

#include "config/AppConfig.h"
#include "esp_heap_caps.h"
#include "screens/SlideshowScreen.h"
#include "ui/Ui.h"

System& os()
{
    static System instance;
    return instance;
}

void System::begin()
{
    AudioManager::silenceSpeaker();
    Serial.begin(115200);
    Serial.setTxTimeoutMs(0);  // Never wait for a serial monitor that isn't there

    const bool displayOk = display.begin();
    drawBootLogo();
    const bool settingsOk = settings.begin();
    display.setBrightness(settings.get().brightness);
    timers.configure(settings.get().focus);
    bootStep("DISPLAY", displayOk);
    bootStep("SETTINGS", settingsOk);
    bootStep("MEMORY", psramFound());
    bootStep("CONTROLS", input.begin());
    power.begin();
    audio.setVolume(settings.get().volume, settings.get().muted);
    bootStep("AUDIO", audio.begin());
    registerApps(apps);
    bootStep("VOICE", beginVoice());
    bootStep("NETWORK", network.begin() && devices.begin());
    sound(Tone::Startup);

    Serial.printf("Bunker OS %s: PSRAM %u KB, free heap %u KB, supply %d mV\n", config::kVersion,
                  static_cast<unsigned>(ESP.getPsramSize() / 1024),
                  static_cast<unsigned>(ESP.getFreeHeap() / 1024), power.supplyMv());
    delay(_bootFailed ? 3000 : 350);  // A failure stays up long enough to read

    screens.begin(std::unique_ptr<Screen>(new SlideshowScreen()));
    face.begin(millis());  // Home appears with closed eyes, which then open
}

bool System::beginVoice()
{
    voiceCapacity = config::kSampleRate * config::kMaxRecordingSeconds;
    voiceBuffer = static_cast<int16_t*>(heap_caps_malloc(voiceCapacity * sizeof(int16_t),
                                                         MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (voiceBuffer == nullptr) {
        voiceCapacity = 0;
    }
    const bool assistantOk = assistant.begin();
    const bool notesOk = notes.begin();
    return voiceBuffer != nullptr && assistantOk && notesOk;
}

void System::drawBootLogo()
{
    Canvas& c = display.canvas();
    if (!c.created()) {
        return;
    }
    c.fillSprite(theme::kBackground);
    ui::text(c, "3-BD", 160, 52, ui::Font::Huge, theme::kOrange, ui::Align::Centre);
    ui::text(c, "BUNKER DROID", 160, 74, ui::Font::Body, theme::kText, ui::Align::Centre);
    char version[24];
    snprintf(version, sizeof(version), "BUNKER OS %s", config::kVersion);
    ui::text(c, version, 160, 90, ui::Font::Small, theme::kTextMuted, ui::Align::Centre);
    display.present();
}

// Shows the real result of one startup step. A failed step stays listed in red.
void System::bootStep(const char* stage, bool ok)
{
    constexpr int kSteps = 7;
    ++_bootStep;
    Serial.printf("BOOT %s: %s\n", stage, ok ? "OK" : "FAILED");
    Canvas& c = display.canvas();
    if (!c.created()) {
        return;
    }
    const int column = (_bootStep - 1) % 3;
    const int x = 20 + column * 97;
    const int y = 107 + (_bootStep - 1) / 3 * 15;
    ui::text(c, stage, x, y, ui::Font::Small, theme::kTextDim);
    ui::text(c, ok ? "OK" : "FAIL", x + 86, y, ui::Font::Small, ok ? theme::kOrange : theme::kRed,
             ui::Align::Right);
    ui::segmentedBar(c, 20, 146, 282, 8, _bootStep * 100 / kSteps, 24);
    display.present();
    _bootFailed = _bootFailed || !ok;
    delay(110);  // Keeps each step visible
}

void System::loop()
{
    InputEvent event;
    bool active = false;
    while (input.next(event)) {
        screens.handle(event);
        active = true;
    }
    // Read after the input handlers, which store millis() themselves: an older value would make
    // their unsigned time differences wrap around.
    const uint32_t now = millis();
    power.update(now);
    settings.update(now);
    console.update();
    assistant.update(now);
    if (devices.update()) {
        screens.invalidate();
        rememberAcMode();
    }
    const DeviceError failure = devices.takeFailure();
    if (failure != DeviceError::None) {
        screens.toast(deviceErrorText(failure));
        sound(Tone::Error);
    }
    notes.update(now);
    timers.update(now);
    screens.update(now);
    if (active) {
        face.noteActivity(now);
    }
    if (now - _frameAt >= config::kFrameMs) {
        _frameAt = now;
        updateFace(now);
        if (screens.needsRender(now)) {
            screens.render(display.canvas(), now);
            display.present();
            _frameMs = millis() - now;
        }
    }
    delay(2);
}

// So the AC can be switched on again the way it was, also after a restart.
void System::rememberAcMode()
{
    const AcState& ac = devices.home().ac;
    if (!devices.homeKnown() || ac.mode[0] == '\0' || ac.off() || ac.modes.find(ac.mode) < 0 ||
        strcmp(ac.mode, settings.get().acMode) == 0) {
        return;
    }
    Settings values = settings.get();
    snprintf(values.acMode, sizeof(values.acMode), "%s", ac.mode);
    settings.set(values);
}

void System::updateFace(uint32_t now)
{
    const AudioSnapshot sound = audio.snapshot();
    const Settings& values = settings.get();
    FaceInputs inputs;
    inputs.listening = sound.activity == AudioActivity::Recording;
    inputs.speaking = sound.activity == AudioActivity::Playing;
    inputs.thinking = assistant.state() == RequestState::Pending;
    if (inputs.listening || inputs.speaking || inputs.thinking) {
        face.noteActivity(now);
    }
    inputs.mood = screens.mood();
    inputs.levelPercent = sound.level.levelPercent;
    inputs.lowBattery =
        !power.batteryIsPlaceholder() && power.batteryPercent() <= config::kLowBatteryPercent;
    inputs.maySleep = screens.faceVisible();
    inputs.sleepAfterMs = values.sleepMinutes * 60000u;
    inputs.idleMotion = values.idleMotion;
    inputs.antics = screens.faceVisible();
    face.update(now, inputs);

    const bool dim = face.expression() == Expression::Sleeping && screens.faceVisible();
    if (dim != _dimmed) {
        _dimmed = dim;
        display.setBrightness(dim ? min<int>(config::kSleepBrightness, values.brightness)
                                  : values.brightness);
    }
}

void System::sound(Tone tone)
{
    if (settings.get().uiSounds) {
        audio.playTone(tone);
    }
}

void System::applySettings(const Settings& values)
{
    settings.set(values);
    audio.setVolume(values.volume, values.muted);
    display.setBrightness(values.brightness);
    timers.configure(values.focus);
}

void System::restart()
{
    settings.flush();
    ESP.restart();
}
