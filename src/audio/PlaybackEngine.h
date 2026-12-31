#pragma once

#include "AudioBuffer.h"

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

namespace yaee {

struct PlaybackClip
{
    AudioBuffer buffer;
    std::size_t startFrame = 0;
    std::size_t sourceOffsetFrames = 0;
    std::size_t lengthFrames = 0;
    std::vector<VolumePoint> volumeEnvelope;
    float gain = 1.0F;
    float pan = 0.0F;
};

struct PlaybackState
{
    std::mutex mutex;
    std::vector<PlaybackClip> clips;
    std::size_t positionFrame = 0;
    double preciseFrame = 0.0;
    std::size_t durationFrames = 0;
    bool loop = false;
    bool running = false;
    float playbackRate = 1.0F;
    std::uint32_t sampleRate = 0;
    std::uint16_t channels = 0;
    float peak = 0.0F;
};

class PlaybackEngine
{
public:
    PlaybackEngine() = default;
    ~PlaybackEngine();

    PlaybackEngine(const PlaybackEngine&) = delete;
    PlaybackEngine& operator=(const PlaybackEngine&) = delete;

    bool start(int deviceIndex, std::uint32_t sampleRate, std::vector<PlaybackClip> clips,
               std::size_t startFrame, std::size_t durationFrames, bool loop,
               float playbackRate = 1.0F, std::string* error = nullptr);
    bool stop(std::string* error = nullptr);
    bool seek(std::size_t frame);
    std::size_t currentFrame() const;
    bool isPlaying() const;
    float takePeak();

private:
    mutable PlaybackState state_;
    void* stream_ = nullptr;
};

}
