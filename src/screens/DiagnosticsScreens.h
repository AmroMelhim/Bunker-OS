// Checks that need no server: controls, microphone, speaker, face and system values.
#pragma once

#include "core/Screen.h"
#include "face/FaceEngine.h"
#include "ui/Ui.h"

class DiagnosticsScreen : public Screen {
public:
    bool onInput(InputEvent event) override;
    void render(Canvas& c) override;

private:
    ui::ListState _list;
};

class ControlsTestScreen : public Screen {
public:
    bool onInput(InputEvent event) override;
    void render(Canvas& c) override;
    bool animated() const override { return true; }
    bool handlesVoice() const override { return true; }

private:
    int _knob = 0;
    int _presses[static_cast<int>(Control::Count)] = {};
};

class MicrophoneTestScreen : public Screen {
public:
    void onEnter() override;
    void onExit() override;
    bool onInput(InputEvent) override { return false; }
    void update(uint32_t now) override;
    void render(Canvas& c) override;
    bool animated() const override { return true; }

private:
    static constexpr int kHistory = 74;
    uint8_t _history[kHistory] = {};
    int _next = 0;
    uint32_t _startedAt = 0;
};

class SpeakerTestScreen : public Screen {
public:
    void onExit() override;
    bool onInput(InputEvent event) override;
    void render(Canvas& c) override;
    bool animated() const override { return true; }
};

// Hold orange to record, release to hear it: microphone, speaker and button in one test.
class RecordingTestScreen : public Screen {
public:
    void onExit() override;
    bool onInput(InputEvent event) override;
    void update(uint32_t now) override;
    void render(Canvas& c) override;
    bool animated() const override { return true; }
    bool handlesVoice() const override { return true; }

private:
    void playBack();

    uint32_t _ticket = 0;  // Recording in progress
    uint32_t _errorsBefore = 0;
    uint32_t _samples = 0;
};

// Steps through every expression, also the ones no feature triggers yet.
class FaceTestScreen : public Screen {
public:
    void onEnter() override;
    void onExit() override;
    bool onInput(InputEvent event) override;
    void render(Canvas& c) override;

private:
    int _index = 0;
    bool _small = false;
};

class SystemInfoScreen : public Screen {
public:
    bool onInput(InputEvent) override { return false; }
    void render(Canvas& c) override;
};
