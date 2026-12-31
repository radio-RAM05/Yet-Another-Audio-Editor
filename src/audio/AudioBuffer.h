#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace yaee {

struct AudioPeak
{
    float minimum = 1.0F;
    float maximum = -1.0F;
};

struct VolumePoint
{
    std::size_t frame = 0;
    float gain = 1.0F;
};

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
    std::shared_ptr<std::vector<float>> samples_;
};

std::vector<AudioPeak> computeAudioPeaks(const AudioBuffer& buffer, std::size_t bucketCount = 2048);
std::vector<AudioPeak> computeAudioPeaks(const AudioBuffer& buffer, std::size_t bucketCount,
                                         std::size_t startFrame, std::size_t frameCount);
AudioBuffer resample(const AudioBuffer& input, std::uint32_t targetSampleRate);
std::vector<VolumePoint> makeVolumeEnvelope(std::size_t frameCount, float gain = 1.0F);
float volumeGainAt(const std::vector<VolumePoint>& envelope, std::size_t frame, float defaultGain);

}
