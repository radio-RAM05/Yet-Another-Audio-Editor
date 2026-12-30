#include "RecordEngine.h"

#include "AudioDevices.h"

#include <portaudio.h>

#include <algorithm>
#include <cmath>
#include <exception>
#include <utility>

namespace yaee {
namespace {

int recordCallback(const void* input, void*, unsigned long frameCount,
                   const PaStreamCallbackTimeInfo*, PaStreamCallbackFlags, void* userData)
{
    if (input == nullptr) {
        return paContinue;
    }

    auto* state = static_cast<RecordState*>(userData);
    const auto* samples = static_cast<const short*>(input);
    std::lock_guard<std::mutex> lock(state->mutex);
    if (!state->running) {
        return paComplete;
    }

    state->samples.reserve(state->samples.size() + static_cast<std::size_t>(frameCount) * state->channels);
    for (unsigned long frame = 0; frame < frameCount; ++frame) {
        for (std::uint16_t channel = 0; channel < state->channels; ++channel) {
            const std::size_t index = static_cast<std::size_t>(frame) * state->channels + channel;
            const short value = samples[index];
            const float sample = value < 0
                ? static_cast<float>(value) / 32768.0F
                : static_cast<float>(value) / 32767.0F;
            state->samples.push_back(sample);
            state->peak = std::max(state->peak, std::abs(sample));
        }
    }
    return paContinue;
}

std::string portAudioError(PaError error)
{
    const char* text = Pa_GetErrorText(error);
    return text == nullptr ? "Unknown PortAudio error" : text;
}

}

RecordEngine::~RecordEngine()
{
    if (stream_ != nullptr) {
        AudioBuffer ignored;
        std::string error;
        stop(&ignored, &error);
    }
}

bool RecordEngine::start(int deviceIndex, std::uint32_t sampleRate, std::uint16_t channels, std::string* error)
{
    if (stream_ != nullptr) {
        if (error != nullptr) {
            *error = "Recording already in progress.";
        }
        return false;
    }
    if (sampleRate == 0 || (channels != 1 && channels != 2)) {
        if (error != nullptr) {
            *error = "Invalid recording format.";
        }
        return false;
    }

    try {
        AudioDevices::initialize();
    } catch (const std::exception& exception) {
        if (error != nullptr) {
            *error = exception.what();
        }
        return false;
    }

    const PaDeviceIndex device = deviceIndex < 0
        ? Pa_GetDefaultInputDevice()
        : static_cast<PaDeviceIndex>(deviceIndex);
    if (device == paNoDevice) {
        if (error != nullptr) {
            *error = "No input audio device is available.";
        }
        return false;
    }

    const PaDeviceInfo* info = Pa_GetDeviceInfo(device);
    if (info == nullptr || info->maxInputChannels < channels) {
        if (error != nullptr) {
            *error = "The selected input device does not support this channel count.";
        }
        return false;
    }

    readOffset_ = 0;
    {
        std::lock_guard<std::mutex> lock(state_.mutex);
        state_.samples.clear();
        state_.sampleRate = sampleRate;
        state_.channels = channels;
        state_.running = true;
        state_.peak = 0.0F;
    }

    PaStreamParameters inputParameters{};
    inputParameters.device = device;
    inputParameters.channelCount = channels;
    inputParameters.sampleFormat = paInt16;
    inputParameters.suggestedLatency = info->defaultLowInputLatency;
    inputParameters.hostApiSpecificStreamInfo = nullptr;

    PaStream* stream = nullptr;
    PaError result = Pa_OpenStream(&stream, &inputParameters, nullptr, sampleRate, 256, paClipOff,
                                   recordCallback, &state_);
    if (result != paNoError) {
        if (stream != nullptr) {
            Pa_CloseStream(stream);
        }
        {
            std::lock_guard<std::mutex> lock(state_.mutex);
            state_.running = false;
        }
        if (error != nullptr) {
            *error = portAudioError(result);
        }
        return false;
    }

    result = Pa_StartStream(stream);
    if (result != paNoError) {
        Pa_CloseStream(stream);
        {
            std::lock_guard<std::mutex> lock(state_.mutex);
            state_.running = false;
        }
        if (error != nullptr) {
            *error = portAudioError(result);
        }
        return false;
    }

    stream_ = stream;
    return true;
}

bool RecordEngine::stop(AudioBuffer* buffer, std::string* error)
{
    if (stream_ == nullptr) {
        if (error != nullptr) {
            *error = "No recording is in progress.";
        }
        return false;
    }

    {
        std::lock_guard<std::mutex> lock(state_.mutex);
        state_.running = false;
    }

    PaStream* stream = static_cast<PaStream*>(stream_);
    const PaError stopResult = Pa_StopStream(stream);
    const PaError closeResult = Pa_CloseStream(stream);
    stream_ = nullptr;
    if (stopResult != paNoError || closeResult != paNoError) {
        if (error != nullptr) {
            *error = portAudioError(stopResult != paNoError ? stopResult : closeResult);
        }
        return false;
    }

    if (buffer != nullptr) {
        std::lock_guard<std::mutex> lock(state_.mutex);
        *buffer = AudioBuffer(state_.sampleRate, state_.channels, std::move(state_.samples));
        state_.samples.clear();
    }
    return true;
}

std::size_t RecordEngine::readNewSamples(std::vector<float>& destination)
{
    std::lock_guard<std::mutex> lock(state_.mutex);
    if (readOffset_ > state_.samples.size()) {
        readOffset_ = 0;
    }
    const std::size_t count = state_.samples.size() - readOffset_;
    destination.insert(destination.end(), state_.samples.begin() + readOffset_, state_.samples.end());
    readOffset_ += count;
    return count;
}

float RecordEngine::takePeak()
{
    std::lock_guard<std::mutex> lock(state_.mutex);
    const float peak = state_.peak;
    state_.peak = 0.0F;
    return peak;
}

bool RecordEngine::isRecording() const
{
    if (stream_ == nullptr) {
        return false;
    }
    std::lock_guard<std::mutex> lock(state_.mutex);
    return state_.running;
}

}
