#include "Compressor.h"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace yaee {

Compressor::Compressor(CompressorSettings settings)
{
    setSettings(settings);
}

void Compressor::setSettings(const CompressorSettings& settings)
{
    settings_ = settings;
    settings_.thresholdDb = std::clamp(settings_.thresholdDb, -60.0F, 0.0F);
    settings_.ratio = std::clamp(settings_.ratio, 1.0F, 20.0F);
    settings_.attackMs = std::clamp(settings_.attackMs, 0.1F, 1000.0F);
    settings_.releaseMs = std::clamp(settings_.releaseMs, 1.0F, 1000.0F);
    settings_.makeupGainDb = std::clamp(settings_.makeupGainDb, -24.0F, 24.0F);
}

const CompressorSettings& Compressor::settings() const
{
    return settings_;
}

AudioBuffer Compressor::process(const AudioBuffer& input) const
{
    if (input.isEmpty()) {
        return input;
    }

    const std::size_t frames = input.frameCount();
    const std::uint16_t channels = input.channels();
    std::vector<float> samples(frames * channels);
    const float threshold = std::pow(10.0F, settings_.thresholdDb / 20.0F);
    const float makeupGain = std::pow(10.0F, settings_.makeupGainDb / 20.0F);
    const float attackCoefficient = std::exp(-1.0F / (input.sampleRate() * settings_.attackMs / 1000.0F));
    const float releaseCoefficient = std::exp(-1.0F / (input.sampleRate() * settings_.releaseMs / 1000.0F));
    float gain = 1.0F;

    for (std::size_t frame = 0; frame < frames; ++frame) {
        float peak = 0.0F;
        for (std::uint16_t channel = 0; channel < channels; ++channel) {
            peak = std::max(peak, std::abs(input.sample(frame, channel)));
        }

        float targetGain = 1.0F;
        if (peak > threshold && peak > 0.0F) {
            const float inputDb = 20.0F * std::log10(peak);
            const float outputDb = settings_.thresholdDb + (inputDb - settings_.thresholdDb) / settings_.ratio;
            targetGain = std::pow(10.0F, (outputDb - inputDb) / 20.0F);
        }
        const float coefficient = targetGain < gain ? attackCoefficient : releaseCoefficient;
        gain = coefficient * gain + (1.0F - coefficient) * targetGain;

        for (std::uint16_t channel = 0; channel < channels; ++channel) {
            samples[frame * channels + channel] = std::clamp(
                input.sample(frame, channel) * gain * makeupGain, -1.0F, 1.0F);
        }
    }
    return AudioBuffer(input.sampleRate(), channels, std::move(samples));
}

}
