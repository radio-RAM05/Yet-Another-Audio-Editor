#pragma once

#include "AudioBuffer.h"

#include <cstdint>
#include <cstddef>
#include <mutex>
#include <string>
#include <vector>

namespace yaee {

struct RecordState
{
    std::mutex mutex;
    std::vector<float> samples;
    std::uint32_t sampleRate = 0;
    std::uint16_t channels = 0;
    bool running = false;
    float peak = 0.0F;
};

class RecordEngine
{
public:
    RecordEngine() = default;
    ~RecordEngine();

    RecordEngine(const RecordEngine&) = delete;
    RecordEngine& operator=(const RecordEngine&) = delete;

    bool start(int deviceIndex, std::uint32_t sampleRate, std::uint16_t channels, std::string* error = nullptr);
    bool stop(AudioBuffer* buffer, std::string* error = nullptr);
    std::size_t readNewSamples(std::vector<float>& destination);
    bool isRecording() const;
    float takePeak();

private:
    mutable RecordState state_;
    std::size_t readOffset_ = 0;
    void* stream_ = nullptr;
};

}
