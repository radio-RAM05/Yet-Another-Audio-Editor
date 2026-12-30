#include "AudioBuffer.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>

namespace yaee {

AudioBuffer::AudioBuffer(std::uint32_t sampleRate, std::uint16_t channels, std::vector<float> samples)
    : sampleRate_(sampleRate),
      channels_(channels),
      samples_(std::move(samples))
{
    if (sampleRate_ == 0) {
        throw std::invalid_argument("The sample rate must be greater than zero.");
    }
    if (channels_ == 0) {
        throw std::invalid_argument("The channel count must be greater than zero.");
    }
    if (samples_.size() % channels_ != 0) {
        throw std::invalid_argument("The sample count must be divisible by the channel count.");
    }
}

AudioBuffer AudioBuffer::silent(std::uint32_t sampleRate, std::uint16_t channels, std::size_t frames)
{
    if (sampleRate == 0 || channels == 0) {
        throw std::invalid_argument("The sample rate and channel count must be greater than zero.");
    }
    if (frames > std::numeric_limits<std::size_t>::max() / channels) {
        throw std::length_error("The audio buffer is too large.");
    }
    return AudioBuffer(sampleRate, channels, std::vector<float>(frames * channels, 0.0F));
}

std::vector<AudioPeak> computeAudioPeaks(const AudioBuffer& buffer, std::size_t bucketCount)
{
    if (buffer.isEmpty() || bucketCount == 0) {
        return {};
    }

    std::vector<AudioPeak> peaks(bucketCount);
    const std::size_t frameCount = buffer.frameCount();
    const std::uint16_t channels = buffer.channels();
    const std::vector<float>& samples = buffer.samples();
    for (std::size_t bucket = 0; bucket < bucketCount; ++bucket) {
        const double startRatio = static_cast<double>(bucket) / bucketCount;
        const double endRatio = static_cast<double>(bucket + 1) / bucketCount;
        std::size_t sourceStart = static_cast<std::size_t>(startRatio * frameCount);
        std::size_t sourceEnd = static_cast<std::size_t>(std::ceil(endRatio * frameCount));
        sourceStart = std::min(sourceStart, frameCount - 1);
        sourceEnd = std::max(sourceStart + 1, std::min(sourceEnd, frameCount));

        AudioPeak peak{std::numeric_limits<float>::max(), std::numeric_limits<float>::lowest()};
        for (std::size_t frame = sourceStart; frame < sourceEnd; ++frame) {
            for (std::uint16_t channel = 0; channel < channels; ++channel) {
                const float value = samples[frame * channels + channel];
                peak.minimum = std::min(peak.minimum, value);
                peak.maximum = std::max(peak.maximum, value);
            }
        }
        peaks[bucket] = peak;
    }
    return peaks;
}

std::uint32_t AudioBuffer::sampleRate() const
{
    return sampleRate_;
}

std::uint16_t AudioBuffer::channels() const
{
    return channels_;
}

std::size_t AudioBuffer::frameCount() const
{
    return channels_ == 0 ? 0 : samples_.size() / channels_;
}

bool AudioBuffer::isEmpty() const
{
    return frameCount() == 0;
}

const std::vector<float>& AudioBuffer::samples() const
{
    return samples_;
}

float AudioBuffer::sample(std::size_t frame, std::uint16_t channel) const
{
    return samples_[sampleIndex(frame, channel)];
}

void AudioBuffer::setSample(std::size_t frame, std::uint16_t channel, float value)
{
    samples_[sampleIndex(frame, channel)] = value;
}

std::size_t AudioBuffer::sampleIndex(std::size_t frame, std::uint16_t channel) const
{
    if (frame >= frameCount() || channel >= channels_) {
        throw std::out_of_range("The audio sample index is out of range.");
    }
    return frame * channels_ + channel;
}

}
