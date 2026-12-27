#include "AudioLevel.h"

namespace {
constexpr float kNoiseFloorRms = 900.0f;
constexpr float kFullScaleRms = 180000.0f;
constexpr float kSensitivity = 2.0f;
constexpr float kPeakDecayPerBlock = 0.55f;
}

AudioMetrics AudioLevel::update(uint32_t rms)
{
    const float measuredRms = static_cast<float>(rms);
    if (!_initialized) {
        _smoothedRms = measuredRms;
        _initialized = true;
    } else {
        const float smoothing = measuredRms > _smoothedRms ? 0.42f : 0.12f;
        _smoothedRms += (measuredRms - _smoothedRms) * smoothing;
    }

    float normalized = (_smoothedRms - kNoiseFloorRms) * 100.0f *
                       kSensitivity / kFullScaleRms;
    if (normalized < 0.0f) {
        normalized = 0.0f;
    } else if (normalized > 100.0f) {
        normalized = 100.0f;
    }

    if (normalized >= _peakPercent) {
        _peakPercent = normalized;
    } else {
        _peakPercent -= kPeakDecayPerBlock;
        if (_peakPercent < normalized) {
            _peakPercent = normalized;
        }
    }

    AudioMetrics metrics = {};
    metrics.rms = static_cast<uint32_t>(_smoothedRms + 0.5f);
    metrics.levelPercent = static_cast<uint8_t>(normalized + 0.5f);
    metrics.peakPercent = static_cast<uint8_t>(_peakPercent + 0.5f);
    return metrics;
}
