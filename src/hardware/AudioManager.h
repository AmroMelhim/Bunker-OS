// Owns the I2S bus, the microphone and the speaker. All calls return immediately; the work runs
// in one audio task. The microphone and amplifier share their clock lines, so the bus is either
// recording or playing, never both.
#pragma once

#include <Arduino.h>

#include "hardware/AudioLevel.h"

enum class AudioActivity : uint8_t { Idle, Recording, Playing, Monitoring };

enum class Tone : uint8_t { Move, Select, Back, Adjust, Error, Startup, Test };

struct AudioSnapshot {
    AudioActivity activity = AudioActivity::Idle;
    AudioMetrics level = {};        // Microphone while recording, speaker while playing
    uint32_t recordedSamples = 0;
    uint32_t playedSamples = 0;
    uint32_t capacitySamples = 0;   // Longest possible recording
    uint32_t errorCount = 0;
    const char* lastError = nullptr;
};

class AudioManager {
public:
    // Call first in setup(): holds the amplifier's data line quiet while the board starts.
    static void silenceSpeaker();

    bool begin();
    AudioSnapshot snapshot() const;

    void setVolume(int percent, bool muted);
    void playTone(Tone tone);  // Skipped while recording, monitoring or playing a recording

    void startRecording();     // Stops by itself when the buffer is full
    void stopRecording();
    void playRecording();
    void startMonitor();       // Live microphone level without recording
    void cancel();

private:
    enum class Command : uint8_t { Record, StopRecord, PlayRecording, Monitor, Cancel, PlayTone };
    struct Message {
        Command command;
        Tone tone;
    };
    enum class Bus : uint8_t { Off, Microphone, Speaker };

    static void taskEntry(void* self);
    void run();
    void handle(const Message& message);
    void send(Command command, Tone tone = Tone::Move);
    bool useBus(Bus bus);
    void busFailed(const char* operation, int error);
    void setActivity(AudioActivity activity);
    void finishActivity();
    void readBlock();
    void writeBlock();
    void analyseRecording();
    float nextToneSample();

    mutable portMUX_TYPE _mux = portMUX_INITIALIZER_UNLOCKED;
    AudioSnapshot _shared;
    QueueHandle_t _queue = nullptr;
    volatile float _gain = 0.36f;

    // Audio task only
    int16_t* _recording = nullptr;
    uint32_t _capacity = 0;
    uint32_t _recorded = 0;
    uint32_t _played = 0;
    AudioActivity _activity = AudioActivity::Idle;
    Bus _bus = Bus::Off;
    AudioLevel _meter;
    float _dcOffset = 0.0f;
    int _blocksToSkip = 0;
    float _playbackGain = 1.0f;
    float _appliedGain = 0.0f;
    bool _toneActive = false;
    Tone _tone = Tone::Move;
    int _toneNote = 0;
    uint32_t _toneSample = 0;
    float _tonePhase = 0.0f;
    int _flushBlocks = 0;
};
