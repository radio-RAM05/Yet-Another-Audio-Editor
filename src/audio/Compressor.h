#pragma once

#include "AudioBuffer.h"

namespace yaee {

struct CompressorSettings
{
    float thresholdDb = -12.0F;
    float ratio = 4.0F;
    float attackMs = 10.0F;
    float releaseMs = 100.0F;
    float makeupGainDb = 0.0F;
};

class Compressor
{
public:
    explicit Compressor(CompressorSettings settings = {});

    void setSettings(const CompressorSettings& settings);
    const CompressorSettings& settings() const;
    AudioBuffer process(const AudioBuffer& input) const;

private:
    CompressorSettings settings_;
};

}
