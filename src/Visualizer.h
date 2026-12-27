#pragma once

#include <stdint.h>
#include "AudioCapture.h"

class TFT_eSPI;

class Visualizer {
public:
    void begin(TFT_eSPI& display);
    void update(const AudioSnapshot& snapshot);
    void showRecorder(const AudioSnapshot& snapshot);
    void showSpeakerTest(bool running);
    void showInputTest(bool buttonPressed, bool encoderPressed, int value,
                       const char* diagnostics);

private:
    void drawFrame();
    void drawMeter(uint8_t levelPercent, uint8_t peakPercent);
    void drawHistory();
    void drawReadout(const AudioSnapshot& snapshot);

    TFT_eSPI* _display = nullptr;
    uint8_t _history[64] = {};
    uint8_t _historyPosition = 0;
    AudioState _recorderState = AudioState::IDLE;
    bool _showingRecorder = false;
    bool _showingInputTest = false;
    int _inputValue = -1;
    bool _inputButton = false;
    bool _inputEncoder = false;
};
