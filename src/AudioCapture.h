#pragma once

#include <Arduino.h>
#include <esp_err.h>
#include "AudioLevel.h"

constexpr uint32_t kRecordingSampleRate = 16000;
constexpr uint32_t kRecordingDurationSeconds = 3;
constexpr uint32_t kRecordingSampleCount =
    kRecordingSampleRate * kRecordingDurationSeconds;
constexpr size_t kRecordingBufferBytes =
    kRecordingSampleCount * sizeof(int16_t);
static_assert(kRecordingBufferBytes == 96000,
              "The three-second recording buffer must be 96 KB");

enum class AudioState : uint8_t {
    IDLE,
    RECORDING,
    PLAYBACK,
    COMPLETE,
    ERROR
};

struct AudioSnapshot {
    AudioMetrics metrics;
    bool running;
    bool hasSamples;
    AudioState state;
    uint32_t progressSamples;
};

class AudioCapture {
public:
    static void silenceSpeaker();
    bool begin();
    AudioSnapshot snapshot();
    bool startRecording();
    void finishComplete();

private:
    static void taskEntry(void* argument);
    void captureTask();
    bool configureI2s(bool transmit);
    bool beginSpeakerOutput();
    bool finishSpeakerOutput();
    bool playRecording();
    void fail(const char* operation, esp_err_t error);
    void setState(AudioState state);
    void publishMetrics(const AudioMetrics& metrics);
    void publishProgress(uint32_t samples);

    portMUX_TYPE _snapshotMux = portMUX_INITIALIZER_UNLOCKED;
    AudioSnapshot _snapshot = {};
    int16_t* _recordingBuffer = nullptr;
};
