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
      samples_(std::make_shared<std::vector<float>>(std::move(samples)))
{
    if (sampleRate_ == 0) {
        throw std::invalid_argument("The sample rate must be greater than zero.");
    }
    if (channels_ == 0) {
        throw std::invalid_argument("The channel count must be greater than zero.");
    }
    if (samples_->size() % channels_ != 0) {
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
    if (buffer.isEmpty()) {
        return {};
    }
    return computeAudioPeaks(buffer, bucketCount, 0, buffer.frameCount());
}

std::vector<AudioPeak> computeAudioPeaks(const AudioBuffer& buffer, std::size_t bucketCount,
                                         std::size_t startFrame, std::size_t frameCount)
{
    if (buffer.isEmpty() || bucketCount == 0 || frameCount == 0) {
        return {};
    }
    startFrame = std::min(startFrame, buffer.frameCount());
    frameCount = std::min(frameCount, buffer.frameCount() - startFrame);
    if (frameCount == 0) {
        return {};
    }
    const std::size_t segmentEnd = startFrame + frameCount;

    std::vector<AudioPeak> peaks(bucketCount);
    const std::uint16_t channels = buffer.channels();
    const std::vector<float>& samples = buffer.samples();
    for (std::size_t bucket = 0; bucket < bucketCount; ++bucket) {
        const double startRatio = static_cast<double>(bucket) / bucketCount;
        const double endRatio = static_cast<double>(bucket + 1) / bucketCount;
        std::size_t sourceStart = startFrame + static_cast<std::size_t>(startRatio * frameCount);
        std::size_t sourceEnd = startFrame + static_cast<std::size_t>(std::ceil(endRatio * frameCount));
        sourceStart = std::min(sourceStart, segmentEnd - 1);
        sourceEnd = std::max(sourceStart + 1, std::min(sourceEnd, segmentEnd));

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

AudioBuffer resample(const AudioBuffer& input, std::uint32_t targetSampleRate)
{
    if (input.isEmpty() || targetSampleRate == 0 || targetSampleRate == input.sampleRate()) {
        return input;
    }
    const std::size_t inputFrames = input.frameCount();
    const std::uint16_t channels = input.channels();
    const std::size_t outputFrames = static_cast<std::size_t>(
        static_cast<double>(inputFrames) * targetSampleRate / input.sampleRate() + 0.5);
    if (outputFrames == 0) {
        return AudioBuffer(targetSampleRate, channels, std::vector<float>());
    }
    std::vector<float> output(outputFrames * channels);
    const double step = static_cast<double>(input.sampleRate()) / targetSampleRate;
    for (std::size_t outFrame = 0; outFrame < outputFrames; ++outFrame) {
        const double sourcePos = outFrame * step;
        const std::size_t frame = std::min(static_cast<std::size_t>(sourcePos), inputFrames - 1);
        const std::size_t next = std::min(frame + 1, inputFrames - 1);
        const float fraction = static_cast<float>(sourcePos - frame);
        for (std::uint16_t channel = 0; channel < channels; ++channel) {
            const float current = input.sample(frame, channel);
            const float following = input.sample(next, channel);
            output[outFrame * channels + channel] = current + (following - current) * fraction;
        }
    }
    return AudioBuffer(targetSampleRate, channels, std::move(output));
}

std::vector<VolumePoint> makeVolumeEnvelope(std::size_t frameCount, float gain)
{
    if (frameCount == 0) {
        return {};
    }
    return {{0, gain}, {frameCount, gain}};
}

float volumeGainAt(const std::vector<VolumePoint>& envelope, std::size_t frame, float defaultGain)
{
    if (envelope.empty()) {
        return defaultGain;
    }
    if (frame <= envelope.front().frame) {
        return envelope.front().gain;
    }
    if (frame >= envelope.back().frame) {
        return envelope.back().gain;
    }

    for (std::size_t index = 1; index < envelope.size(); ++index) {
        const VolumePoint& previous = envelope[index - 1];
        const VolumePoint& next = envelope[index];
        if (frame > next.frame) {
            continue;
        }
        if (next.frame == previous.frame) {
            return next.gain;
        }
        const double ratio = static_cast<double>(frame - previous.frame)
            / static_cast<double>(next.frame - previous.frame);
        return previous.gain + static_cast<float>(ratio) * (next.gain - previous.gain);
    }
    return envelope.back().gain;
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
    return channels_ == 0 || !samples_ ? 0 : samples_->size() / channels_;
}

bool AudioBuffer::isEmpty() const
{
    return frameCount() == 0;
}

const std::vector<float>& AudioBuffer::samples() const
{
    static const std::vector<float> empty;
    return samples_ ? *samples_ : empty;
}

float AudioBuffer::sample(std::size_t frame, std::uint16_t channel) const
{
    const std::size_t index = sampleIndex(frame, channel);
    return (*samples_)[index];
}

void AudioBuffer::setSample(std::size_t frame, std::uint16_t channel, float value)
{
    const std::size_t index = sampleIndex(frame, channel);
    if (!samples_.unique()) {
        samples_ = std::make_shared<std::vector<float>>(*samples_);
    }
    (*samples_)[index] = value;
}

std::size_t AudioBuffer::sampleIndex(std::size_t frame, std::uint16_t channel) const
{
    if (frame >= frameCount() || channel >= channels_) {
        throw std::out_of_range("The audio sample index is out of range.");
    }
    return frame * channels_ + channel;
}

}
