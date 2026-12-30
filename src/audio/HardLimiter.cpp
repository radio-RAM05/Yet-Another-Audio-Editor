#include "HardLimiter.h"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace yaee {

HardLimiter::HardLimiter(HardLimiterSettings settings)
{
    setSettings(settings);
}

void HardLimiter::setSettings(const HardLimiterSettings& settings)
{
    settings_ = settings;
    settings_.limitDb = std::clamp(settings_.limitDb, -60.0F, 0.0F);
    settings_.boostDb = std::clamp(settings_.boostDb, -24.0F, 24.0F);
    settings_.releaseMs = std::clamp(settings_.releaseMs, 1.0F, 1000.0F);
}

const HardLimiterSettings& HardLimiter::settings() const
{
    return settings_;
}

AudioBuffer HardLimiter::process(const AudioBuffer& input) const
{
    if (input.isEmpty()) {
        return input;
    }

    const std::size_t frames = input.frameCount();
    const std::uint16_t channels = input.channels();
    std::vector<float> samples(frames * channels);
    const float limit = std::pow(10.0F, settings_.limitDb / 20.0F);
    const float boost = std::pow(10.0F, settings_.boostDb / 20.0F);
    const float releaseCoefficient =
        std::exp(-1.0F / (input.sampleRate() * settings_.releaseMs / 1000.0F));
    float gain = 1.0F;

    for (std::size_t frame = 0; frame < frames; ++frame) {
        float peak = 0.0F;
        for (std::uint16_t channel = 0; channel < channels; ++channel) {
            peak = std::max(peak, std::abs(input.sample(frame, channel) * boost));
        }

        float targetGain = 1.0F;
        if (peak > limit && peak > 0.0F) {
            targetGain = limit / peak;
        }
        if (targetGain < gain) {
            gain = targetGain;
        } else {
            gain = releaseCoefficient * gain + (1.0F - releaseCoefficient) * targetGain;
        }

        for (std::uint16_t channel = 0; channel < channels; ++channel) {
            samples[frame * channels + channel] = std::clamp(
                input.sample(frame, channel) * boost * gain, -limit, limit);
        }
    }
    return AudioBuffer(input.sampleRate(), channels, std::move(samples));
}

}
