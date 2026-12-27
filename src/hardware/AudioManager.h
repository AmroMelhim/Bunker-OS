// Owns the I2S bus, the microphone and the speaker. All calls return immediately; the work runs
// in one audio task. The microphone and amplifier share their clock lines, so the bus is either
// recording or playing, never both.
#pragma once

#include <Arduino.h>

#include "hardware/AudioLevel.h"

enum class AudioActivity : uint8_t { Idle, Recording, Playing, Monitoring };

enum class Tone : uint8_t { Move, Select, Back, Adjust, Error, Startup, Test, Chime };

struct AudioSnapshot {
    AudioActivity activity = AudioActivity::Idle;
    AudioMetrics level = {};       // Microphone while recording, speaker while playing
    uint32_t positionSamples = 0;  // Recorded or played so far
    uint32_t lengthSamples = 0;    // Room for the recording, or length of the clip
    uint32_t finishedTicket = 0;   // The last recording that ended, and what it holds
    uint32_t finishedSamples = 0;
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

    // Records 16 kHz mono into the caller's buffer, which must stay valid. Stops by itself when
    // the buffer is full. The result is ready once finishedTicket equals the returned ticket;
    // it also ends that way after an error, with everything captured until then.
    uint32_t startRecording(int16_t* buffer, uint32_t capacity);
    void stopRecording();
    void play(const int16_t* clip, uint32_t samples);
    void startMonitor();  // Live microphone level without recording
    void cancel();

private:
    enum class Command : uint8_t { Record, StopRecord, PlayClip, Monitor, Cancel, PlayTone };
    struct Message {
        Command command;
        Tone tone;
        int16_t* record;
        const int16_t* clip;
        uint32_t samples;
        uint32_t ticket;
    };
    enum class Bus : uint8_t { Off, Microphone, Speaker };

    static void taskEntry(void* self);
    void run();
    void handle(const Message& message);
    bool send(const Message& message);
    void request(const Message& message, AudioActivity activity);
    static Message plain(Command command);
    bool useBus(Bus bus);
    void busFailed(const char* operation, int error);
    void startActivity(AudioActivity activity);
    // superseded: another activity starts right away, so Idle is never shown in between.
    void finishActivity(bool superseded = false);
    void readBlock();
    void writeBlock();
    void cleanRecording();
    void analyseClip();
    float nextToneSample();

    mutable portMUX_TYPE _mux = portMUX_INITIALIZER_UNLOCKED;
    AudioSnapshot _shared;
    int _pending = 0;  // Requests shown in _shared that the task has not reached yet
    QueueHandle_t _queue = nullptr;
    uint32_t _nextTicket = 0;  // UI loop only
    volatile float _gain = 0.0f;

    // Audio task only
    int16_t* _record = nullptr;
    const int16_t* _clip = nullptr;
    uint32_t _length = 0;
    uint32_t _position = 0;
    uint32_t _ticket = 0;
    AudioActivity _activity = AudioActivity::Idle;
    Bus _bus = Bus::Off;
    AudioLevel _meter;
    float _dcOffset = 0.0f;
    int _blocksToSkip = 0;
    int _wakeBlocks = 0;     // Blocks still allowed for the microphone to wake up
    int _leadIn = 0;         // Silent samples before the clip, while the amplifier starts
    float _lastOutput = 0.0f;
    float _playbackGain = 1.0f;
    float _appliedGain = 0.0f;
    bool _toneActive = false;
    Tone _tone = Tone::Move;
    int _toneNote = 0;
    uint32_t _toneSample = 0;
    float _tonePhase = 0.0f;
    int _flushBlocks = 0;
};
