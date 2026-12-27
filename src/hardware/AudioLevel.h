#pragma once

#include <stdint.h>

struct AudioMetrics {
    uint32_t rms;
    uint8_t levelPercent;
    uint8_t peakPercent;
};

class AudioLevel {
public:
    AudioMetrics update(uint32_t rms);

private:
    float _smoothedRms = 0.0f;
    float _peakPercent = 0.0f;
    bool _initialized = false;
};
