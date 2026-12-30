#pragma once

#include "AudioBuffer.h"

namespace yaee {

struct HardLimiterSettings
{
    float limitDb = -1.0F;
    float boostDb = 0.0F;
    float releaseMs = 100.0F;
};

class HardLimiter
{
public:
    explicit HardLimiter(HardLimiterSettings settings = {});

    void setSettings(const HardLimiterSettings& settings);
    const HardLimiterSettings& settings() const;
    AudioBuffer process(const AudioBuffer& input) const;

private:
    HardLimiterSettings settings_;
};

}
