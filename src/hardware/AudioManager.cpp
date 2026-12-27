#include "hardware/AudioManager.h"

#include <algorithm>
#include <math.h>

#include "config/AppConfig.h"
#include "config/Pins.h"
#include "driver/gpio.h"
#include "driver/i2s.h"
#include "esp_heap_caps.h"

namespace {

constexpr i2s_port_t kPort = I2S_NUM_0;
constexpr int kMicBlock = 256;      // 16 ms
constexpr int kSpeakerBlock = 128;  // 8 ms. Short, so tones follow the knob without lag
constexpr int kMicBuffers = 8;
constexpr int kSpeakerBuffers = 6;
constexpr float kToneAmplitude = 14000.0f;
constexpr uint32_t kFadeInSamples = config::kSampleRate * 2 / 1000;
constexpr uint32_t kFadeOutSamples = config::kSampleRate * 5 / 1000;

struct Note {
    uint16_t hz;  // 0 is a rest
    uint16_t ms;
};
constexpr int kMaxNotes = 5;
// Same order as enum class Tone. A zero length ends the tone.
constexpr Note kTones[][kMaxNotes] = {
    {{1500, 14}},                                      // Move
    {{1000, 35}, {1500, 55}},                          // Select
    {{950, 35}, {630, 55}},                            // Back
    {{1200, 25}},                                      // Adjust
    {{330, 90}, {0, 40}, {330, 140}},                  // Error
    {{523, 80}, {784, 80}, {1047, 130}},               // Startup
    {{440, 450}, {0, 60}, {1000, 450}, {0, 60}, {2000, 450}},  // Test
};

int16_t clampSample(float value)
{
    return static_cast<int16_t>(std::max(-32768.0f, std::min(32767.0f, value)));
}

}  // namespace

void AudioManager::silenceSpeaker()
{
    const gpio_num_t pin = static_cast<gpio_num_t>(pins::kSpeakerData);
    gpio_reset_pin(pin);
    gpio_set_level(pin, 0);
    gpio_set_direction(pin, GPIO_MODE_OUTPUT);
}

bool AudioManager::begin()
{
    // Ten seconds need 320 KB, which only fits in PSRAM. Without it, record less.
    _capacity = config::kSampleRate * config::kMaxRecordingSeconds;
    _recording = static_cast<int16_t*>(
        heap_caps_malloc(_capacity * sizeof(int16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (_recording == nullptr) {
        _capacity = config::kSampleRate * 2;
        _recording = static_cast<int16_t*>(
            heap_caps_malloc(_capacity * sizeof(int16_t), MALLOC_CAP_8BIT));
        Serial.println("AUDIO: no PSRAM, recording is limited to 2 seconds");
    }
    if (_recording == nullptr) {
        _capacity = 0;
        _shared.lastError = "no memory";
        return false;
    }
    _shared.capacitySamples = _capacity;

    const bool busReady = useBus(Bus::Speaker);
    _queue = xQueueCreate(16, sizeof(Message));
    if (_queue == nullptr ||
        xTaskCreatePinnedToCore(taskEntry, "audio", 6144, this, 5, nullptr, 0) != pdPASS) {
        _shared.lastError = "no audio task";
        return false;
    }
    return busReady;
}

AudioSnapshot AudioManager::snapshot() const
{
    portENTER_CRITICAL(&_mux);
    const AudioSnapshot copy = _shared;
    portEXIT_CRITICAL(&_mux);
    return copy;
}

void AudioManager::setVolume(int percent, bool muted)
{
    // Squared, because loudness is not perceived linearly.
    const float level = percent / 100.0f * config::kMaxOutputLevel;
    _gain = muted ? 0.0f : level * level;
}

void AudioManager::send(Command command, Tone tone)
{
    if (_queue != nullptr) {
        const Message message = {command, tone};
        // Dropping a tone is harmless; dropping a stop is not.
        xQueueSend(_queue, &message, command == Command::PlayTone ? 0 : pdMS_TO_TICKS(100));
    }
}

void AudioManager::playTone(Tone tone) { send(Command::PlayTone, tone); }
void AudioManager::stopRecording() { send(Command::StopRecord); }
void AudioManager::cancel() { send(Command::Cancel); }

// These publish the new activity at once, so the caller never sees a stale Idle.
void AudioManager::startRecording()
{
    portENTER_CRITICAL(&_mux);
    _shared.activity = AudioActivity::Recording;
    _shared.recordedSamples = 0;
    _shared.level = {};
    portEXIT_CRITICAL(&_mux);
    send(Command::Record);
}

void AudioManager::playRecording()
{
    portENTER_CRITICAL(&_mux);
    _shared.activity = AudioActivity::Playing;
    _shared.playedSamples = 0;
    _shared.level = {};
    portEXIT_CRITICAL(&_mux);
    send(Command::PlayRecording);
}

void AudioManager::startMonitor()
{
    portENTER_CRITICAL(&_mux);
    _shared.activity = AudioActivity::Monitoring;
    _shared.level = {};
    portEXIT_CRITICAL(&_mux);
    send(Command::Monitor);
}

void AudioManager::taskEntry(void* self)
{
    static_cast<AudioManager*>(self)->run();
}

// The task never returns. After a bus error it drops the current activity and reinstalls the
// driver the next time audio is needed.
void AudioManager::run()
{
    for (;;) {
        const bool busy =
            _activity != AudioActivity::Idle || _toneActive || _flushBlocks > 0;
        Message message;
        if (xQueueReceive(_queue, &message, busy ? 0 : portMAX_DELAY) == pdTRUE) {
            handle(message);
            continue;
        }
        if (_activity == AudioActivity::Recording || _activity == AudioActivity::Monitoring) {
            readBlock();
        } else {
            writeBlock();
        }
    }
}

void AudioManager::handle(const Message& message)
{
    switch (message.command) {
        case Command::Record:
        case Command::Monitor:
            _toneActive = false;
            _flushBlocks = 0;
            setActivity(message.command == Command::Record ? AudioActivity::Recording
                                                           : AudioActivity::Monitoring);
            if (message.command == Command::Record) {
                _recorded = 0;
            }
            _meter = AudioLevel();
            _blocksToSkip = 2;  // The first samples after a bus switch hold a click
            useBus(Bus::Microphone);
            break;

        case Command::StopRecord:
            if (_activity == AudioActivity::Recording) {
                finishActivity();
            }
            break;

        case Command::PlayRecording:
            _toneActive = false;
            _played = 0;
            setActivity(AudioActivity::Playing);
            analyseRecording();
            _meter = AudioLevel();
            useBus(Bus::Speaker);
            break;

        case Command::Cancel:
            _toneActive = false;
            if (_activity != AudioActivity::Idle) {
                finishActivity();
            }
            break;

        case Command::PlayTone:
            if (_activity == AudioActivity::Idle && useBus(Bus::Speaker)) {
                _tone = message.tone;
                _toneNote = 0;
                _toneSample = 0;
                _tonePhase = 0.0f;
                _toneActive = true;
            }
            break;
    }
}

void AudioManager::setActivity(AudioActivity activity)
{
    _activity = activity;
    portENTER_CRITICAL(&_mux);
    _shared.activity = activity;
    portEXIT_CRITICAL(&_mux);
}

void AudioManager::finishActivity()
{
    const AudioActivity finished = _activity;
    _activity = AudioActivity::Idle;
    portENTER_CRITICAL(&_mux);
    // A newer request may already have published its own activity.
    if (_shared.activity == finished) {
        _shared.activity = AudioActivity::Idle;
    }
    _shared.level = {};
    portEXIT_CRITICAL(&_mux);
    if (_bus != Bus::Off) {
        useBus(Bus::Speaker);  // Idle on the speaker side, so tones start at once
    }
    if (finished == AudioActivity::Playing) {
        _flushBlocks = 1;
    }
}

bool AudioManager::useBus(Bus bus)
{
    if (_bus == bus) {
        return true;
    }
    if (_bus != Bus::Off) {
        i2s_driver_uninstall(kPort);
        _bus = Bus::Off;
    }
    const bool speaker = bus == Bus::Speaker;
    if (!speaker) {
        silenceSpeaker();  // The clocks keep running for the microphone; feed the amp zeros
    }

    i2s_config_t config = {};
    config.mode = static_cast<i2s_mode_t>(I2S_MODE_MASTER | (speaker ? I2S_MODE_TX : I2S_MODE_RX));
    config.sample_rate = config::kSampleRate;
    // The INMP441 sends 24-bit samples in 32-bit slots, on the left channel (L/R tied to GND).
    config.bits_per_sample = speaker ? I2S_BITS_PER_SAMPLE_16BIT : I2S_BITS_PER_SAMPLE_32BIT;
    config.channel_format = speaker ? I2S_CHANNEL_FMT_RIGHT_LEFT : I2S_CHANNEL_FMT_ONLY_LEFT;
    config.communication_format = I2S_COMM_FORMAT_STAND_I2S;
    config.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
    config.dma_buf_count = speaker ? kSpeakerBuffers : kMicBuffers;
    config.dma_buf_len = speaker ? kSpeakerBlock : kMicBlock;
    config.tx_desc_auto_clear = speaker;

    esp_err_t result = i2s_driver_install(kPort, &config, 0, nullptr);
    if (result != ESP_OK) {
        busFailed("I2S install", result);
        return false;
    }
    _bus = bus;

    i2s_pin_config_t wiring = {};
    wiring.mck_io_num = I2S_PIN_NO_CHANGE;
    wiring.bck_io_num = pins::kI2sBclk;
    wiring.ws_io_num = pins::kI2sWs;
    wiring.data_out_num = speaker ? pins::kSpeakerData : I2S_PIN_NO_CHANGE;
    wiring.data_in_num = speaker ? I2S_PIN_NO_CHANGE : pins::kMicData;
    result = i2s_set_pin(kPort, &wiring);
    if (result != ESP_OK) {
        busFailed("I2S pins", result);
        return false;
    }
    i2s_zero_dma_buffer(kPort);
    return true;
}

void AudioManager::busFailed(const char* operation, int error)
{
    Serial.printf("AUDIO ERROR: %s failed: %s\n", operation, esp_err_to_name(error));
    if (_bus != Bus::Off) {
        i2s_driver_uninstall(kPort);
        _bus = Bus::Off;
    }
    silenceSpeaker();
    _toneActive = false;
    _flushBlocks = 0;
    portENTER_CRITICAL(&_mux);
    ++_shared.errorCount;
    _shared.lastError = operation;
    portEXIT_CRITICAL(&_mux);
    if (_activity != AudioActivity::Idle) {
        finishActivity();
    }
}

void AudioManager::readBlock()
{
    int32_t raw[kMicBlock];
    size_t bytes = 0;
    const esp_err_t result = i2s_read(kPort, raw, sizeof(raw), &bytes, pdMS_TO_TICKS(200));
    if (result != ESP_OK || bytes == 0) {
        busFailed("microphone read", result == ESP_OK ? ESP_ERR_TIMEOUT : result);
        return;
    }
    const int count = bytes / sizeof(raw[0]);

    float mean = 0.0f;
    for (int i = 0; i < count; ++i) {
        mean += raw[i] >> 8;
    }
    mean /= count;
    if (_blocksToSkip > 0) {
        --_blocksToSkip;
        _dcOffset = mean;
        return;
    }

    float squares = 0.0f;
    const bool recording = _activity == AudioActivity::Recording;
    for (int i = 0; i < count; ++i) {
        const float sample = raw[i] >> 8;  // 24-bit
        _dcOffset += (sample - _dcOffset) * 0.004f;
        const float centred = sample - _dcOffset;
        squares += centred * centred;
        if (recording && _recorded < _capacity) {
            // Speech uses little of the range, so store it four times louder than plain 16-bit.
            _recording[_recorded++] = clampSample(centred / 64.0f);
        }
    }
    const AudioMetrics level = _meter.update(static_cast<uint32_t>(sqrtf(squares / count)));

    portENTER_CRITICAL(&_mux);
    _shared.level = level;
    if (recording && _shared.activity == AudioActivity::Recording) {
        _shared.recordedSamples = _recorded;
    }
    portEXIT_CRITICAL(&_mux);

    if (recording && _recorded >= _capacity) {
        finishActivity();
    }
}

// Picks a gain that brings the loudest part of the recording to a comfortable level.
void AudioManager::analyseRecording()
{
    constexpr uint32_t kWindow = config::kSampleRate / 20;
    float loudest = 0.0f;
    for (uint32_t start = 0; start + kWindow <= _recorded; start += kWindow) {
        float squares = 0.0f;
        for (uint32_t i = 0; i < kWindow; ++i) {
            const float sample = _recording[start + i];
            squares += sample * sample;
        }
        loudest = std::max(loudest, sqrtf(squares / kWindow));
    }
    _playbackGain = std::max(1.0f, std::min(8.0f, 9000.0f / std::max(loudest, 1.0f)));
}

float AudioManager::nextToneSample()
{
    const Note* notes = kTones[static_cast<int>(_tone)];
    const uint32_t length = notes[_toneNote].ms * config::kSampleRate / 1000;
    float value = 0.0f;
    if (notes[_toneNote].hz != 0) {
        const uint32_t remaining = length - _toneSample;
        float envelope = 1.0f;
        if (_toneSample < kFadeInSamples) {
            envelope = static_cast<float>(_toneSample) / kFadeInSamples;
        }
        if (remaining < kFadeOutSamples) {
            envelope = std::min(envelope, static_cast<float>(remaining) / kFadeOutSamples);
        }
        value = sinf(_tonePhase) * envelope * kToneAmplitude;
        _tonePhase += 2.0f * static_cast<float>(M_PI) * notes[_toneNote].hz / config::kSampleRate;
        if (_tonePhase > 2.0f * static_cast<float>(M_PI)) {
            _tonePhase -= 2.0f * static_cast<float>(M_PI);
        }
    }
    if (++_toneSample >= length) {
        _toneSample = 0;
        _tonePhase = 0.0f;
        if (++_toneNote >= kMaxNotes || notes[_toneNote].ms == 0) {
            _toneActive = false;
            _flushBlocks = 1;
        }
    }
    return value;
}

void AudioManager::writeBlock()
{
    int16_t stereo[kSpeakerBlock * 2];
    const bool playing = _activity == AudioActivity::Playing;
    if (!playing && !_toneActive && _flushBlocks > 0) {
        --_flushBlocks;
    }
    const float targetGain = _gain;
    float squares = 0.0f;
    for (int i = 0; i < kSpeakerBlock; ++i) {
        float sample = 0.0f;
        if (playing && _played < _recorded) {
            sample = clampSample(_recording[_played++] * _playbackGain);
        } else if (!playing && _toneActive) {
            sample = nextToneSample();
        }
        squares += sample * sample;
        _appliedGain += (targetGain - _appliedGain) * 0.02f;  // Volume changes without clicks
        const int16_t output = clampSample(sample * _appliedGain);
        stereo[i * 2] = output;
        stereo[i * 2 + 1] = output;
    }

    size_t written = 0;
    const esp_err_t result =
        i2s_write(kPort, stereo, sizeof(stereo), &written, pdMS_TO_TICKS(200));
    if (result != ESP_OK || written != sizeof(stereo)) {
        busFailed("speaker write", result == ESP_OK ? ESP_ERR_TIMEOUT : result);
        return;
    }
    if (!playing) {
        return;
    }

    // The meter expects 24-bit levels. Speaker samples are already loud, so scale them less.
    const AudioMetrics level =
        _meter.update(static_cast<uint32_t>(sqrtf(squares / kSpeakerBlock) * 10.0f));
    portENTER_CRITICAL(&_mux);
    if (_shared.activity == AudioActivity::Playing) {
        _shared.level = level;
        _shared.playedSamples = _played;
    }
    portEXIT_CRITICAL(&_mux);
    if (_played >= _recorded) {
        finishActivity();
    }
}
