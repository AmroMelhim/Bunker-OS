#include "AudioCapture.h"

#include <math.h>
#include <algorithm>
#include "driver/i2s.h"
#include "driver/gpio.h"
#include "esp_heap_caps.h"
#include "pin_config.h"

namespace {
constexpr size_t kSamplesPerBlock = 256;
constexpr uint32_t kDmaBufferCount = 8;
constexpr uint32_t kTaskStackBytes = 4096;
constexpr int kPlaybackGain = 2;
}

void AudioCapture::silenceSpeaker()
{
    // Disconnect I2S TX and feed digital silence while microphone clocks run.
    // This mutes data; electrical amplifier shutdown requires an SD/EN wire.
    const gpio_num_t pin = static_cast<gpio_num_t>(PIN_SPEAKER_DIN);
    gpio_reset_pin(pin);
    gpio_set_level(pin, 0);
    gpio_set_direction(pin, GPIO_MODE_OUTPUT);
}

bool AudioCapture::begin()
{
    silenceSpeaker();
    const size_t largestBlock = heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
    if (largestBlock < kRecordingBufferBytes) {
        Serial.printf("RECORDING ERROR: need %u bytes, largest free block is %u\n",
                      static_cast<unsigned int>(kRecordingBufferBytes),
                      static_cast<unsigned int>(largestBlock));
        setState(AudioState::ERROR);
        return false;
    }

    _recordingBuffer = static_cast<int16_t*>(
        heap_caps_malloc(kRecordingBufferBytes, MALLOC_CAP_8BIT));
    if (_recordingBuffer == nullptr) {
        Serial.printf("RECORDING ERROR: allocation failed for %u bytes\n",
                      static_cast<unsigned int>(kRecordingBufferBytes));
        setState(AudioState::ERROR);
        return false;
    }

    if (!configureI2s(false)) {
        heap_caps_free(_recordingBuffer);
        _recordingBuffer = nullptr;
        return false;
    }

    portENTER_CRITICAL(&_snapshotMux);
    _snapshot.running = true;
    portEXIT_CRITICAL(&_snapshotMux);

    const BaseType_t created = xTaskCreatePinnedToCore(
        taskEntry, "mic_i2s", kTaskStackBytes, this, 2, nullptr, 0);
    if (created != pdPASS) {
        Serial.println("MIC ERROR: could not create I2S capture task");
        i2s_driver_uninstall(I2S_NUM_0);
        heap_caps_free(_recordingBuffer);
        _recordingBuffer = nullptr;
        portENTER_CRITICAL(&_snapshotMux);
        _snapshot.running = false;
        _snapshot.state = AudioState::ERROR;
        portEXIT_CRITICAL(&_snapshotMux);
        return false;
    }

    return true;
}

bool AudioCapture::configureI2s(bool transmit)
{
    if (!transmit) {
        silenceSpeaker();
    }
    i2s_config_t config = {};
    config.mode = static_cast<i2s_mode_t>(
        I2S_MODE_MASTER | (transmit ? I2S_MODE_TX : I2S_MODE_RX));
    config.sample_rate = kRecordingSampleRate;
    config.bits_per_sample = transmit
        ? I2S_BITS_PER_SAMPLE_16BIT
        : I2S_BITS_PER_SAMPLE_32BIT;
    config.channel_format = transmit
        ? I2S_CHANNEL_FMT_RIGHT_LEFT
        : I2S_CHANNEL_FMT_ONLY_LEFT;
    config.communication_format = I2S_COMM_FORMAT_STAND_I2S;
    config.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
    config.dma_buf_count = kDmaBufferCount;
    config.dma_buf_len = kSamplesPerBlock;
    config.use_apll = false;
    config.tx_desc_auto_clear = transmit;
    config.fixed_mclk = 0;

    esp_err_t result = i2s_driver_install(I2S_NUM_0, &config, 0, nullptr);
    if (result != ESP_OK) {
        fail(transmit ? "speaker I2S driver install" : "microphone I2S driver install",
             result);
        return false;
    }

    i2s_pin_config_t pins = {};
    pins.mck_io_num = I2S_PIN_NO_CHANGE;
    pins.bck_io_num = PIN_MIC_BCLK;
    pins.ws_io_num = PIN_MIC_WS;
    pins.data_out_num = transmit ? PIN_SPEAKER_DIN : I2S_PIN_NO_CHANGE;
    pins.data_in_num = transmit ? I2S_PIN_NO_CHANGE : PIN_MIC_DOUT;
    result = i2s_set_pin(I2S_NUM_0, &pins);
    if (result != ESP_OK) {
        fail(transmit ? "speaker I2S pin setup" : "microphone I2S pin setup",
             result);
        i2s_driver_uninstall(I2S_NUM_0);
        return false;
    }

    i2s_zero_dma_buffer(I2S_NUM_0);
    return true;
}

AudioSnapshot AudioCapture::snapshot()
{
    AudioSnapshot copy;
    portENTER_CRITICAL(&_snapshotMux);
    copy = _snapshot;
    portEXIT_CRITICAL(&_snapshotMux);
    return copy;
}

bool AudioCapture::startRecording()
{
    bool started = false;
    portENTER_CRITICAL(&_snapshotMux);
    if (_snapshot.running && _recordingBuffer != nullptr &&
        _snapshot.state == AudioState::IDLE) {
        _snapshot.progressSamples = 0;
        _snapshot.state = AudioState::RECORDING;
        started = true;
    }
    portEXIT_CRITICAL(&_snapshotMux);
    if (started) {
        Serial.println("RECORDING: Started");
    }
    return started;
}

void AudioCapture::finishComplete()
{
    portENTER_CRITICAL(&_snapshotMux);
    if (_snapshot.state == AudioState::COMPLETE) {
        _snapshot.state = AudioState::IDLE;
        _snapshot.progressSamples = 0;
    }
    portEXIT_CRITICAL(&_snapshotMux);
}

void AudioCapture::taskEntry(void* argument)
{
    static_cast<AudioCapture*>(argument)->captureTask();
}

void AudioCapture::captureTask()
{
    int32_t samples[kSamplesPerBlock];
    AudioLevel levelProcessor;

    while (true) {
        size_t bytesRead = 0;
        const esp_err_t result = i2s_read(
            I2S_NUM_0, samples, sizeof(samples), &bytesRead, portMAX_DELAY);
        if (result != ESP_OK) {
            fail("microphone I2S read", result);
            return;
        }

        const size_t sampleCount = bytesRead / sizeof(samples[0]);
        if (sampleCount == 0) {
            continue;
        }

        int64_t sampleSum = 0;
        for (size_t i = 0; i < sampleCount; ++i) {
            sampleSum += samples[i] >> 8;
        }
        const int64_t dcOffset = sampleSum / static_cast<int64_t>(sampleCount);

        uint64_t squaredSum = 0;
        for (size_t i = 0; i < sampleCount; ++i) {
            const int64_t centered = (samples[i] >> 8) - dcOffset;
            const uint64_t magnitude = static_cast<uint64_t>(
                centered < 0 ? -centered : centered);
            squaredSum += magnitude * magnitude;
        }

        const uint32_t rms = static_cast<uint32_t>(
            sqrt(static_cast<double>(squaredSum) / sampleCount));
        publishMetrics(levelProcessor.update(rms));

        AudioSnapshot current = snapshot();
        if (current.state == AudioState::RECORDING) {
            const uint32_t samplesToRecord = std::min(
                static_cast<uint32_t>(sampleCount),
                kRecordingSampleCount - current.progressSamples);
            for (uint32_t i = 0; i < samplesToRecord; ++i) {
                _recordingBuffer[current.progressSamples + i] =
                    static_cast<int16_t>(samples[i] >> 16);
            }

            const uint32_t recorded = current.progressSamples + samplesToRecord;
            publishProgress(recorded);
            if (recorded == kRecordingSampleCount) {
                Serial.printf("RECORDING: Complete (%u samples)\n",
                              static_cast<unsigned int>(recorded));
                setState(AudioState::PLAYBACK);
                Serial.println("PLAYBACK: Started");
                if (!playRecording()) {
                    return;
                }
                Serial.println("PLAYBACK: Complete");
                setState(AudioState::COMPLETE);
            }
        }
    }
}

bool AudioCapture::beginSpeakerOutput()
{
    esp_err_t result = i2s_driver_uninstall(I2S_NUM_0);
    if (result != ESP_OK) {
        fail("microphone I2S shutdown", result);
        return false;
    }

    if (!configureI2s(true)) {
        return false;
    }

    return true;
}

bool AudioCapture::finishSpeakerOutput()
{
    const uint32_t drainMs =
        (kDmaBufferCount * kSamplesPerBlock * 1000 / kRecordingSampleRate) + 1;
    vTaskDelay(pdMS_TO_TICKS(drainMs) + 1);

    esp_err_t result = i2s_driver_uninstall(I2S_NUM_0);
    if (result != ESP_OK) {
        fail("speaker I2S shutdown", result);
        return false;
    }

    if (!configureI2s(false)) {
        return false;
    }
    portENTER_CRITICAL(&_snapshotMux);
    _snapshot.running = true;
    portEXIT_CRITICAL(&_snapshotMux);
    return true;
}

bool AudioCapture::playRecording()
{
    if (!beginSpeakerOutput()) {
        return false;
    }

    int16_t stereo[kSamplesPerBlock * 2];
    uint32_t playedSamples = 0;
    while (playedSamples < kRecordingSampleCount) {
        const uint32_t frameCount = std::min(
            static_cast<uint32_t>(kSamplesPerBlock),
            kRecordingSampleCount - playedSamples);
        for (uint32_t i = 0; i < frameCount; ++i) {
            const int32_t amplified =
                static_cast<int32_t>(_recordingBuffer[playedSamples + i]) *
                kPlaybackGain;
            const int16_t sample = static_cast<int16_t>(
                amplified > 32767 ? 32767 :
                amplified < -32768 ? -32768 : amplified);
            stereo[i * 2] = sample;
            stereo[i * 2 + 1] = sample;
        }

        const size_t bytesToWrite = frameCount * 2 * sizeof(int16_t);
        size_t bytesWritten = 0;
        const esp_err_t result = i2s_write(
            I2S_NUM_0, stereo, bytesToWrite, &bytesWritten, portMAX_DELAY);
        if (result != ESP_OK || bytesWritten != bytesToWrite) {
            if (result == ESP_OK) {
                Serial.printf("SPEAKER ERROR: short I2S write (%u of %u bytes)\n",
                              static_cast<unsigned int>(bytesWritten),
                              static_cast<unsigned int>(bytesToWrite));
                fail("short speaker I2S write", ESP_FAIL);
            } else {
                fail("speaker I2S write", result);
            }
            const esp_err_t cleanupResult = i2s_driver_uninstall(I2S_NUM_0);
            if (cleanupResult != ESP_OK) {
                Serial.printf("AUDIO ERROR: I2S cleanup failed: %s\n",
                              esp_err_to_name(cleanupResult));
            }
            return false;
        }

        playedSamples += frameCount;
        publishProgress(playedSamples);
    }

    return finishSpeakerOutput();
}

void AudioCapture::fail(const char* operation, esp_err_t error)
{
    silenceSpeaker();
    Serial.printf("AUDIO ERROR: %s failed: %s\n",
                  operation, esp_err_to_name(error));
    portENTER_CRITICAL(&_snapshotMux);
    _snapshot.running = false;
    _snapshot.state = AudioState::ERROR;
    portEXIT_CRITICAL(&_snapshotMux);
}

void AudioCapture::setState(AudioState state)
{
    portENTER_CRITICAL(&_snapshotMux);
    _snapshot.state = state;
    portEXIT_CRITICAL(&_snapshotMux);
}

void AudioCapture::publishMetrics(const AudioMetrics& metrics)
{
    portENTER_CRITICAL(&_snapshotMux);
    _snapshot.metrics = metrics;
    _snapshot.hasSamples = true;
    portEXIT_CRITICAL(&_snapshotMux);
}

void AudioCapture::publishProgress(uint32_t samples)
{
    portENTER_CRITICAL(&_snapshotMux);
    _snapshot.progressSamples = samples;
    portEXIT_CRITICAL(&_snapshotMux);
}
