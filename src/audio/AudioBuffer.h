#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace yaee {

class AudioBuffer
{
public:
    AudioBuffer() = default;
    AudioBuffer(std::uint32_t sampleRate, std::uint16_t channels, std::vector<float> samples);

    static AudioBuffer silent(std::uint32_t sampleRate, std::uint16_t channels, std::size_t frames);

    std::uint32_t sampleRate() const;
    std::uint16_t channels() const;
    std::size_t frameCount() const;
    bool isEmpty() const;
    const std::vector<float>& samples() const;
    float sample(std::size_t frame, std::uint16_t channel) const;
    void setSample(std::size_t frame, std::uint16_t channel, float value);

private:
    std::size_t sampleIndex(std::size_t frame, std::uint16_t channel) const;

    std::uint32_t sampleRate_ = 0;
    std::uint16_t channels_ = 0;
    std::vector<float> samples_;
};

}
