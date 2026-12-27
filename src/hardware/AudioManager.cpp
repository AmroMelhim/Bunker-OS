#include "hardware/AudioManager.h"

#include <algorithm>
#include <math.h>

#include "config/AppConfig.h"
#include "config/Pins.h"
#include "driver/gpio.h"
#include "driver/i2s.h"

namespace {

constexpr i2s_port_t kPort = I2S_NUM_0;
constexpr int kMicBlock = 256;      // 16 ms
constexpr int kSpeakerBlock = 128;  // 8 ms. Short, so tones follow the knob without lag
constexpr int kMicBuffers = 8;
constexpr int kSpeakerBuffers = 6;
constexpr int kMicWakeBlocks = 25;  // 400 ms. The INMP441 can need 2^18 clocks, 256 ms
constexpr int kLeadInSamples = config::kSampleRate * 50 / 1000;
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
    {{784, 130}, {1047, 130}, {1319, 130}, {1568, 320}},       // Chime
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

AudioManager::Message AudioManager::plain(Command command)
{
    Message message = {};
    message.command = command;
    return message;
}

bool AudioManager::send(const Message& message)
{
    // Dropping a tone is harmless; dropping a stop is not.
    return _queue != nullptr &&
           xQueueSend(_queue, &message,
                      message.command == Command::PlayTone ? 0 : pdMS_TO_TICKS(100)) == pdTRUE;
}

// Shows the new activity at once, so the caller never sees a stale Idle.
void AudioManager::request(const Message& message, AudioActivity activity)
{
    portENTER_CRITICAL(&_mux);
    ++_pending;
    _shared.activity = activity;
    _shared.positionSamples = 0;
    _shared.lengthSamples = message.samples;
    _shared.level = {};
    portEXIT_CRITICAL(&_mux);
    if (send(message)) {
        return;
    }
    // The audio task is missing or stuck. End the request, so nobody waits for it.
    portENTER_CRITICAL(&_mux);
    --_pending;
    _shared.activity = AudioActivity::Idle;
    ++_shared.errorCount;
    _shared.lastError = "audio request";
    if (activity == AudioActivity::Recording) {
        _shared.finishedTicket = message.ticket;
        _shared.finishedSamples = 0;
    }
    portEXIT_CRITICAL(&_mux);
}

void AudioManager::playTone(Tone tone)
{
    Message message = plain(Command::PlayTone);
    message.tone = tone;
    send(message);
}

uint32_t AudioManager::startRecording(int16_t* buffer, uint32_t capacity)
{
    Message message = plain(Command::Record);
    message.record = buffer;
    message.samples = capacity;
    message.ticket = ++_nextTicket;
    request(message, AudioActivity::Recording);
    return message.ticket;
}

void AudioManager::play(const int16_t* clip, uint32_t samples)
{
    Message message = plain(Command::PlayClip);
    message.clip = clip;
    message.samples = samples;
    request(message, AudioActivity::Playing);
}

void AudioManager::startMonitor()
{
    request(plain(Command::Monitor), AudioActivity::Monitoring);
}

void AudioManager::stopRecording() { send(plain(Command::StopRecord)); }
void AudioManager::cancel() { send(plain(Command::Cancel)); }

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
            if (_activity != AudioActivity::Idle) {
                finishActivity(true);
            }
            _toneActive = false;
            _flushBlocks = 0;
            _record = message.record;
            _length = message.samples;
            _ticket = message.ticket;
            _position = 0;
            startActivity(message.command == Command::Record ? AudioActivity::Recording
                                                             : AudioActivity::Monitoring);
            _meter = AudioLevel();
            _blocksToSkip = 2;  // The first samples after a bus switch hold a click
            _wakeBlocks = kMicWakeBlocks;
            useBus(Bus::Microphone);
            break;

        case Command::StopRecord:
            if (_activity == AudioActivity::Recording) {
                const uint32_t trim = config::kReleaseTrimMs * config::kSampleRate / 1000;
                _position -= std::min(_position, trim);
                finishActivity();
            }
            break;

        case Command::PlayClip:
            if (_activity != AudioActivity::Idle) {
                finishActivity(true);
            }
            _toneActive = false;
            _clip = message.clip;
            _length = message.samples;
            _position = 0;
            _leadIn = kLeadInSamples;
            startActivity(AudioActivity::Playing);
            analyseClip();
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

void AudioManager::startActivity(AudioActivity activity)
{
    _activity = activity;
    portENTER_CRITICAL(&_mux);
    --_pending;
    portEXIT_CRITICAL(&_mux);
}

void AudioManager::finishActivity(bool superseded)
{
    const AudioActivity finished = _activity;
    if (finished == AudioActivity::Recording) {
        cleanRecording();
    }
    _activity = AudioActivity::Idle;
    portENTER_CRITICAL(&_mux);
    // A newer request already shows its own activity.
    if (!superseded && _pending == 0) {
        _shared.activity = AudioActivity::Idle;
        _shared.level = {};
    }
    if (finished == AudioActivity::Recording) {
        _shared.finishedTicket = _ticket;
        _shared.finishedSamples = _position;
    }
    portEXIT_CRITICAL(&_mux);
    if (superseded) {
        return;
    }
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
    bool asleep = true;
    for (int i = 0; i < count; ++i) {
        mean += raw[i] >> 8;
        asleep = asleep && raw[i] == 0;
    }
    mean /= count;
    // The microphone sends zeros until it wakes, then jumps to its resting level. Recording
    // that jump would add a thump.
    if (_wakeBlocks > 0) {
        --_wakeBlocks;
        if (asleep) {
            _blocksToSkip = 2;
            return;
        }
    }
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
        if (recording && _position < _length) {
            // Speech uses little of the range, so store it four times louder than plain 16-bit.
            _record[_position++] = clampSample(centred / 64.0f);
        }
    }
    const AudioMetrics level = _meter.update(static_cast<uint32_t>(sqrtf(squares / count)));

    portENTER_CRITICAL(&_mux);
    if (_pending == 0) {
        _shared.level = level;
        _shared.positionSamples = _position;
    }
    portEXIT_CRITICAL(&_mux);

    if (recording && _position >= _length) {
        finishActivity();
    }
}

// Fades both ends, so that playing the clip or joining it to another one doesn't click.
void AudioManager::cleanRecording()
{
    const uint32_t fadeIn = std::min(_position, config::kSampleRate * 5 / 1000);
    const uint32_t fadeOut = std::min(_position, config::kSampleRate * 20 / 1000);
    for (uint32_t i = 0; i < fadeIn; ++i) {
        _record[i] = static_cast<int32_t>(_record[i]) * static_cast<int32_t>(i) /
                     static_cast<int32_t>(fadeIn);
    }
    for (uint32_t i = 0; i < fadeOut; ++i) {
        int16_t& sample = _record[_position - 1 - i];
        sample = static_cast<int32_t>(sample) * static_cast<int32_t>(i) /
                 static_cast<int32_t>(fadeOut);
    }
}

// Picks a gain that brings the loudest part of the clip to a comfortable level.
void AudioManager::analyseClip()
{
    constexpr uint32_t kWindow = config::kSampleRate / 20;
    float loudest = 0.0f;
    for (uint32_t start = 0; start + kWindow <= _length; start += kWindow) {
        float squares = 0.0f;
        for (uint32_t i = 0; i < kWindow; ++i) {
            const float sample = _clip[start + i];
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
        const bool silent = playing ? _leadIn > 0 || _position >= _length : !_toneActive;
        if (playing && _leadIn > 0) {
            --_leadIn;
        } else if (playing && _position < _length) {
            sample = clampSample(_clip[_position++] * _playbackGain);
        } else if (!playing && _toneActive) {
            sample = nextToneSample();
        }
        squares += sample * sample;
        _appliedGain += (targetGain - _appliedGain) * 0.02f;  // Volume changes without clicks
        // A sound that was cut off slides to zero instead of jumping, which would click.
        _lastOutput = silent ? _lastOutput * 0.95f : sample * _appliedGain;
        const int16_t output = clampSample(_lastOutput);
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
    if (_pending == 0) {
        _shared.level = level;
        _shared.positionSamples = _position;
    }
    portEXIT_CRITICAL(&_mux);
    if (_position >= _length) {
        finishActivity();
    }
}
