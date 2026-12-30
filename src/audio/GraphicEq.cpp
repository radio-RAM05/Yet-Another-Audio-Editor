#include "GraphicEq.h"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace yaee {
namespace {

constexpr std::array<float, GraphicEq::bandCount> frequencies = {
    31.25F, 46.875F, 70.3125F, 105.46875F, 158.203125F, 237.304688F, 355.957031F,
    533.935547F, 800.903320F, 1201.354980F, 1802.032470F, 2703.048670F, 4054.573000F,
    6081.859500F, 9122.789000F, 13684.184000F
};

struct Coefficients
{
    float b0 = 1.0F;
    float b1 = 0.0F;
    float b2 = 0.0F;
    float a1 = 0.0F;
    float a2 = 0.0F;
};

struct FilterState
{
    float x1 = 0.0F;
    float x2 = 0.0F;
    float y1 = 0.0F;
    float y2 = 0.0F;
};

Coefficients makeCoefficients(float sampleRate, float frequency, float gainDb)
{
    if (gainDb == 0.0F || frequency >= sampleRate * 0.49F) {
        return {};
    }
    const float a = std::pow(10.0F, gainDb / 40.0F);
    const float omega = 2.0F * 3.14159265358979323846F * frequency / sampleRate;
    const float alpha = std::sin(omega) / 2.0F;
    const float cosine = std::cos(omega);
    const float b0 = 1.0F + alpha * a;
    const float b1 = -2.0F * cosine;
    const float b2 = 1.0F - alpha * a;
    const float a0 = 1.0F + alpha / a;
    const float a1 = -2.0F * cosine;
    const float a2 = 1.0F - alpha / a;
    return {b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0};
}

}

void GraphicEq::setGain(std::size_t band, float gainDb)
{
    if (band >= bandCount || !std::isfinite(gainDb)) {
        return;
    }
    gains_[band] = std::clamp(gainDb, -12.0F, 12.0F);
}

float GraphicEq::gain(std::size_t band) const
{
    return band < bandCount ? gains_[band] : 0.0F;
}

float GraphicEq::frequency(std::size_t band) const
{
    return band < bandCount ? frequencies[band] : 0.0F;
}

AudioBuffer GraphicEq::process(const AudioBuffer& input) const
{
    if (input.isEmpty()) {
        return input;
    }

    const std::size_t frames = input.frameCount();
    const std::uint16_t channels = input.channels();
    std::array<Coefficients, bandCount> coefficients{};
    for (std::size_t band = 0; band < bandCount; ++band) {
        coefficients[band] = makeCoefficients(static_cast<float>(input.sampleRate()), frequencies[band],
                                              gains_[band]);
    }
    std::vector<std::array<FilterState, bandCount>> states(channels);
    std::vector<float> samples(frames * channels);

    for (std::size_t frame = 0; frame < frames; ++frame) {
        for (std::uint16_t channel = 0; channel < channels; ++channel) {
            float value = input.sample(frame, channel);
            for (std::size_t band = 0; band < bandCount; ++band) {
                const Coefficients& coefficient = coefficients[band];
                FilterState& state = states[channel][band];
                const float output = coefficient.b0 * value + coefficient.b1 * state.x1
                    + coefficient.b2 * state.x2 - coefficient.a1 * state.y1 - coefficient.a2 * state.y2;
                state.x2 = state.x1;
                state.x1 = value;
                state.y2 = state.y1;
                state.y1 = output;
                value = output;
            }
            samples[frame * channels + channel] = std::clamp(value, -1.0F, 1.0F);
        }
    }
    return AudioBuffer(input.sampleRate(), channels, std::move(samples));
}

}
