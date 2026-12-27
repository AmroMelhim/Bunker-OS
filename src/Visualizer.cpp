#include "Visualizer.h"

#include <stdio.h>
#include "TFT_eSPI.h"

namespace {
constexpr uint16_t kBackground = 0x0841;
constexpr uint16_t kPanel = 0x1082;
constexpr uint16_t kBorder = 0x52AA;
constexpr uint16_t kGrid = 0x2104;
constexpr uint16_t kGreen = 0x66C6;
constexpr uint16_t kAmber = 0xD5A4;
constexpr uint16_t kRed = 0xD986;
constexpr uint16_t kText = 0xA6D3;
constexpr uint16_t kMuted = 0x6B4D;
constexpr uint16_t kWhite = 0xFFFF;

constexpr int kMeterX = 12;
constexpr int kMeterY = 46;
constexpr int kMeterWidth = 296;
constexpr int kMeterHeight = 16;
constexpr int kGraphX = 12;
constexpr int kGraphY = 86;
constexpr int kGraphWidth = 296;
constexpr int kGraphHeight = 40;
constexpr int kGraphBottom = kGraphY + kGraphHeight - 1;
constexpr int kGraphAmplitudeHeight = kGraphHeight - 1;
constexpr int kRecorderBarX = 20;
constexpr int kRecorderBarY = 82;
constexpr int kRecorderBarWidth = 280;
constexpr int kRecorderBarHeight = 16;
}

void Visualizer::begin(TFT_eSPI& display)
{
    _display = &display;
    _display->fillScreen(kBackground);
    _display->setTextFont(1);
    _display->setTextSize(1);
    _display->setTextPadding(0);
    drawFrame();
}

void Visualizer::drawFrame()
{
    _display->drawRect(4, 3, 312, 164, kBorder);
    _display->setTextColor(kGreen, kBackground);
    _display->drawString("APOCALYPTIC // AUDIO MONITOR", 10, 8, 1);
    _display->drawFastHLine(8, 26, 304, kBorder);

    _display->setTextColor(kMuted, kBackground);
    _display->drawString("SOUND LEVEL", 10, 31, 1);
    _display->drawString("SIGNAL HISTORY", 10, 71, 1);
    _display->drawRect(8, 42, 304, 24, kBorder);
    _display->drawRect(8, 83, 304, 49, kBorder);
    _display->drawFastHLine(8, 136, 304, kBorder);

    _display->drawFastHLine(kGraphX, kGraphY + 10, kGraphWidth, kGrid);
    _display->drawFastHLine(kGraphX, kGraphY + 20, kGraphWidth, kGrid);
    _display->drawFastHLine(kGraphX, kGraphY + 30, kGraphWidth, kGrid);
    _display->setTextColor(kText, kBackground);
    _display->drawString("RMS: 0 | LEVEL: 0% | PEAK: 0%", 10, 140, 1);
    _display->drawString("MIC ACTIVE / PRESS BUTTON TO RECORD", 10, 153, 1);
}

void Visualizer::update(const AudioSnapshot& snapshot)
{
    if (_display == nullptr) {
        return;
    }
    if (_showingRecorder || _showingInputTest) {
        _display->fillScreen(kBackground);
        drawFrame();
    }
    _showingInputTest = false;
    _showingRecorder = false;

    const uint8_t level = snapshot.hasSamples ? snapshot.metrics.levelPercent : 0;
    const uint8_t peak = snapshot.hasSamples ? snapshot.metrics.peakPercent : 0;
    _history[_historyPosition] = level;
    _historyPosition = static_cast<uint8_t>(
        (_historyPosition + 1) % (sizeof(_history) / sizeof(_history[0])));

    drawMeter(level, peak);
    drawHistory();
    drawReadout(snapshot);
}

void Visualizer::showRecorder(const AudioSnapshot& snapshot)
{
    if (_display == nullptr || snapshot.state == AudioState::IDLE) {
        return;
    }

    if (!_showingRecorder || _showingInputTest || snapshot.state != _recorderState) {
        _showingInputTest = false;
        _showingRecorder = true;
        _recorderState = snapshot.state;
        _display->fillScreen(kBackground);
        _display->drawRect(4, 3, 312, 164, kBorder);
        _display->setTextColor(kGreen, kBackground);
        _display->drawString("APOCALYPTIC // AUDIO MONITOR", 10, 8, 1);
        _display->drawFastHLine(8, 24, 304, kBorder);
        _display->setTextColor(kText, kBackground);
        _display->drawString("VOICE RECORDER", 12, 32, 2);
        _display->drawRect(12, 75, 296, 30, kBorder);
        _display->drawRect(12, 128, 296, 25, kBorder);

        if (snapshot.state == AudioState::RECORDING) {
            _display->setTextColor(kRed, kBackground);
            _display->drawString("RECORDING", 20, 53, 2);
        } else if (snapshot.state == AudioState::PLAYBACK) {
            _display->setTextColor(kAmber, kBackground);
            _display->drawString("PLAYING AUDIO", 20, 53, 2);
        } else if (snapshot.state == AudioState::COMPLETE) {
            _display->setTextColor(kGreen, kBackground);
            _display->drawString("PLAYBACK COMPLETE", 20, 53, 2);
        } else {
            _display->setTextColor(kRed, kBackground);
            _display->drawString("AUDIO ERROR", 20, 53, 2);
        }
    }

    uint32_t progress = snapshot.progressSamples;
    if (progress > kRecordingSampleCount) {
        progress = kRecordingSampleCount;
    }
    const uint32_t progressWidth =
        kRecorderBarWidth * progress / kRecordingSampleCount;
    _display->fillRect(kRecorderBarX, kRecorderBarY,
                       kRecorderBarWidth, kRecorderBarHeight, kPanel);
    if (progressWidth > 0) {
        const uint16_t color = snapshot.state == AudioState::PLAYBACK
            ? kAmber
            : snapshot.state == AudioState::ERROR ? kRed : kGreen;
        _display->fillRect(kRecorderBarX, kRecorderBarY,
                           progressWidth, kRecorderBarHeight, color);
    }

    char progressText[32];
    snprintf(progressText, sizeof(progressText), "%.1f / 3.0 SEC",
             3.0f * progress / kRecordingSampleCount);
    _display->fillRect(16, 110, 288, 18, kBackground);
    _display->setTextColor(kText, kBackground);
    _display->drawCentreString(progressText, 160, 111, 2);

    const uint8_t level = snapshot.hasSamples ? snapshot.metrics.levelPercent : 0;
    const int levelWidth = 200 * level / 100;
    _display->setTextColor(kMuted, kBackground);
    _display->drawString("MIC LEVEL", 20, 135, 1);
    _display->fillRect(92, 136, 200, 8, kPanel);
    if (levelWidth > 0) {
        _display->fillRect(92, 136, levelWidth,
                           8, level >= 85 ? kRed : level >= 60 ? kAmber : kGreen);
    }
}

void Visualizer::showInputTest(bool buttonPressed, bool encoderPressed, int value,
                               const char* diagnostics)
{
    if (_display == nullptr) return;
    const bool first = !_showingInputTest;
    if (first) {
        _display->fillScreen(kBackground);
        _display->setTextColor(kGreen, kBackground);
        _display->drawString("BUTTON / ROTARY TEST", 10, 8, 2);
        _display->setTextColor(kMuted, kBackground);
        _display->drawString("GPIO 21 BUTTON / GPIO 10 SW", 10, 32, 1);
        _display->drawString("ROTARY A:3 B:1", 10, 112, 1);
        _display->drawString("Audio returns after 5s idle", 10, 152, 1);
        _display->drawRect(274, 35, 34, 108, kBorder);
    }
    if (first || buttonPressed != _inputButton || encoderPressed != _inputEncoder) {
        _display->fillRect(10, 52, 250, 48, kBackground);
        _display->setTextColor(buttonPressed ? kGreen : kMuted, kBackground);
        _display->drawString(buttonPressed ? "button pressed" : "button released", 10, 52, 2);
        _display->setTextColor(encoderPressed ? kGreen : kMuted, kBackground);
        _display->drawString(encoderPressed ? "encoder pressed" : "encoder released", 10, 78, 2);
    }
    if (first || value != _inputValue) {
        _display->fillRect(277, 38, 28, 102, kPanel);
        _display->fillRect(277, 138 - value, 28, 2, kGreen);
        char text[12];
        snprintf(text, sizeof(text), "%d%%", value);
        _display->fillRect(220, 112, 48, 16, kBackground);
        _display->setTextColor(kGreen, kBackground);
        _display->drawString(text, 220, 112, 2);
    }
    _showingInputTest = true;
    _display->fillRect(10, 128, 260, 12, kBackground);
    _display->setTextColor(kText, kBackground);
    _display->drawString(diagnostics, 10, 128, 1);
    _inputValue = value;
    _inputButton = buttonPressed;
    _inputEncoder = encoderPressed;
}

void Visualizer::showSpeakerTest(bool running)
{
    if (_display == nullptr) {
        return;
    }

    _display->fillScreen(kBackground);
    _display->drawRect(4, 3, 312, 164, kBorder);
    _display->setTextColor(kGreen, kBackground);
    _display->drawString("APOCALYPTIC // AUDIO MONITOR", 10, 8, 1);
    _display->drawFastHLine(8, 26, 304, kBorder);
    _display->setTextColor(kText, kBackground);
    _display->drawCentreString("MAX98357A SPEAKER TEST", 160, 48, 2);

    if (running) {
        _display->setTextColor(kAmber, kBackground);
        _display->drawCentreString("REPEATING 1 KHZ BEEP", 160, 84, 2);
        _display->setTextColor(kGreen, kBackground);
        _display->drawCentreString("400 MS ON // 300 MS OFF", 160, 116, 1);
    } else {
        _display->setTextColor(kRed, kBackground);
        _display->drawCentreString("I2S INITIALIZATION FAILED", 160, 84, 2);
        _display->setTextColor(kText, kBackground);
        _display->drawCentreString("CHECK SERIAL OUTPUT", 160, 116, 1);
    }
}

void Visualizer::drawMeter(uint8_t levelPercent, uint8_t peakPercent)
{
    const int filledWidth = kMeterWidth * levelPercent / 100;
    const int greenEnd = kMeterWidth * 60 / 100;
    const int amberEnd = kMeterWidth * 85 / 100;

    _display->fillRect(kMeterX, kMeterY, kMeterWidth, kMeterHeight, kPanel);
    if (filledWidth > 0) {
        _display->fillRect(
            kMeterX, kMeterY, min(filledWidth, greenEnd), kMeterHeight, kGreen);
    }
    if (filledWidth > greenEnd) {
        _display->fillRect(kMeterX + greenEnd, kMeterY,
                           min(filledWidth, amberEnd) - greenEnd,
                           kMeterHeight, kAmber);
    }
    if (filledWidth > amberEnd) {
        _display->fillRect(kMeterX + amberEnd, kMeterY,
                           filledWidth - amberEnd, kMeterHeight, kRed);
    }

    const int peakX = kMeterX + kMeterWidth * peakPercent / 100;
    _display->drawFastVLine(peakX, kMeterY - 1, kMeterHeight + 2, kWhite);
}

void Visualizer::drawHistory()
{
    _display->fillRect(kGraphX, kGraphY, kGraphWidth, kGraphHeight, kBackground);
    _display->drawFastHLine(kGraphX, kGraphY + 10, kGraphWidth, kGrid);
    _display->drawFastHLine(kGraphX, kGraphY + 20, kGraphWidth, kGrid);
    _display->drawFastHLine(kGraphX, kGraphY + 30, kGraphWidth, kGrid);

    int previousX = kGraphX;
    int previousY = kGraphBottom;
    const size_t historyCount = sizeof(_history) / sizeof(_history[0]);
    for (int x = 0; x < kGraphWidth; ++x) {
        const size_t historyOffset =
            static_cast<size_t>(x) * historyCount / kGraphWidth;
        const size_t historyIndex = (_historyPosition + historyOffset) % historyCount;
        const uint8_t value = _history[historyIndex];
        const int y = kGraphBottom - kGraphAmplitudeHeight * value / 100;
        const int screenX = kGraphX + x;
        const uint16_t color = value >= 85 ? kRed : value >= 60 ? kAmber : kGreen;
        if (x > 0) {
            _display->drawLine(previousX, previousY, screenX, y, color);
        }
        previousX = screenX;
        previousY = y;
    }
}

void Visualizer::drawReadout(const AudioSnapshot& snapshot)
{
    char text[64];
    const uint32_t rms = snapshot.hasSamples ? snapshot.metrics.rms : 0;
    const uint8_t level = snapshot.hasSamples ? snapshot.metrics.levelPercent : 0;
    const uint8_t peak = snapshot.hasSamples ? snapshot.metrics.peakPercent : 0;
    snprintf(text, sizeof(text), "RMS: %lu | LEVEL: %u%% | PEAK: %u%%",
             static_cast<unsigned long>(rms),
             static_cast<unsigned int>(level),
             static_cast<unsigned int>(peak));

    _display->fillRect(9, 138, 302, 26, kBackground);
    _display->setTextColor(kText, kBackground);
    _display->drawString(text, 10, 140, 1);
    _display->fillRect(246, 8, 64, 12, kBackground);
    if (snapshot.running) {
        _display->setTextColor(kGreen, kBackground);
        _display->drawString("MIC ACTIVE", 250, 9, 1);
        _display->setTextColor(kGreen, kBackground);
        _display->drawString("MIC ACTIVE // 16 KHZ", 10, 153, 1);
    } else {
        _display->setTextColor(kRed, kBackground);
        _display->drawString("MIC ERROR", 250, 9, 1);
        _display->setTextColor(kRed, kBackground);
        _display->drawString("MIC ERROR // CHECK I2S WIRING", 10, 153, 1);
    }
}
