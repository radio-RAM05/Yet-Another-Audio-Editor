#pragma once

#include "AudioBuffer.h"

namespace yaee {

struct LimiterSettings
{
    float thresholdDb = -1.0F;
    float ratio = 4.0F;
    float attackMs = 5.0F;
    float releaseMs = 100.0F;
    float makeupGainDb = 0.0F;
};

class Limiter
{
public:
    explicit Limiter(LimiterSettings settings = {});

    void setSettings(const LimiterSettings& settings);
    const LimiterSettings& settings() const;
    AudioBuffer process(const AudioBuffer& input) const;

private:
    LimiterSettings settings_;
};

}
