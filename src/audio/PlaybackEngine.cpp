#include "PlaybackEngine.h"

#include "AudioDevices.h"

#include <portaudio.h>

#include <algorithm>
#include <cmath>
#include <exception>
#include <utility>

namespace yaee {
namespace {

std::int16_t toPcm16(float sample)
{
    const float clamped = std::clamp(sample, -1.0F, 1.0F);
    const float scaled = clamped < 0.0F ? clamped * 32768.0F : clamped * 32767.0F;
    return static_cast<std::int16_t>(std::lround(scaled));
}

int playbackCallback(const void*, void* output, unsigned long frameCount,
                     const PaStreamCallbackTimeInfo*, PaStreamCallbackFlags, void* userData)
{
    if (output == nullptr) {
        return paContinue;
    }

    auto* state = static_cast<PlaybackState*>(userData);
    std::lock_guard<std::mutex> lock(state->mutex);
    if (!state->running) {
        return paComplete;
    }

    auto* samples = static_cast<short*>(output);
    double precise = state->preciseFrame;
    const double rate = state->playbackRate > 0.0F ? static_cast<double>(state->playbackRate) : 1.0;
    for (unsigned long frame = 0; frame < frameCount; ++frame) {
        std::size_t current = static_cast<std::size_t>(precise);
        if (state->loop && state->durationFrames > 0) {
            current %= state->durationFrames;
        }
        if (current >= state->durationFrames) {
            for (unsigned long remaining = frame; remaining < frameCount; ++remaining) {
                for (std::uint16_t channel = 0; channel < state->channels; ++channel) {
                    samples[static_cast<std::size_t>(remaining) * state->channels + channel] = 0;
                }
            }
            state->positionFrame = state->durationFrames;
            state->preciseFrame = static_cast<double>(state->durationFrames);
            state->running = false;
            return paComplete;
        }

        float left = 0.0F;
        float right = 0.0F;
        float mono = 0.0F;
        for (const PlaybackClip& clip : state->clips) {
            const std::size_t clipLength = clip.lengthFrames == 0 ? clip.buffer.frameCount() : clip.lengthFrames;
            if (current < clip.startFrame || current - clip.startFrame >= clipLength) {
                continue;
            }

            const std::size_t sourceFrame = clip.sourceOffsetFrames + (current - clip.startFrame);
            if (sourceFrame >= clip.buffer.frameCount()) {
                continue;
            }
            float leftSample = 0.0F;
            float rightSample = 0.0F;
            if (clip.buffer.channels() == 1) {
                leftSample = clip.buffer.sample(sourceFrame, 0);
                rightSample = leftSample;
            } else {
                leftSample = clip.buffer.sample(sourceFrame, 0);
                rightSample = clip.buffer.sample(sourceFrame, 1);
            }
            const float gain = volumeGainAt(clip.volumeEnvelope, sourceFrame, clip.gain);

            if (state->channels == 1) {
                mono += (leftSample + rightSample) * 0.5F * gain;
            } else {
                const float leftPan = clip.pan <= 0.0F ? 1.0F : 1.0F - clip.pan;
                const float rightPan = clip.pan >= 0.0F ? 1.0F : 1.0F + clip.pan;
                left += leftSample * gain * leftPan;
                right += rightSample * gain * rightPan;
            }
        }

        const std::size_t outputIndex = static_cast<std::size_t>(frame) * state->channels;
        if (state->channels == 1) {
            const float value = std::clamp(mono, -1.0F, 1.0F);
            samples[outputIndex] = toPcm16(value);
            state->peak = std::max(state->peak, std::abs(value));
        } else {
            const float leftValue = std::clamp(left, -1.0F, 1.0F);
            const float rightValue = std::clamp(right, -1.0F, 1.0F);
            samples[outputIndex] = toPcm16(leftValue);
            samples[outputIndex + 1] = toPcm16(rightValue);
            state->peak = std::max(state->peak, std::max(std::abs(leftValue), std::abs(rightValue)));
        }
        precise += rate;
        if (state->loop && state->durationFrames > 0 && precise >= static_cast<double>(state->durationFrames)) {
            precise = std::fmod(precise, static_cast<double>(state->durationFrames));
        }
    }

    state->preciseFrame = precise;
    state->positionFrame = static_cast<std::size_t>(precise);
    if (!state->loop && state->positionFrame >= state->durationFrames) {
        state->positionFrame = state->durationFrames;
        state->preciseFrame = static_cast<double>(state->durationFrames);
        state->running = false;
        return paComplete;
    }
    return paContinue;
}

std::string portAudioError(PaError error)
{
    const char* text = Pa_GetErrorText(error);
    return text == nullptr ? "Unknown PortAudio error" : text;
}

}

PlaybackEngine::~PlaybackEngine()
{
    if (stream_ != nullptr) {
        std::string error;
        stop(&error);
    }
}

bool PlaybackEngine::start(int deviceIndex, std::uint32_t sampleRate, std::vector<PlaybackClip> clips,
                           std::size_t startFrame, std::size_t durationFrames, bool loop,
                           float playbackRate, std::string* error)
{
    if (stream_ != nullptr) {
        if (error != nullptr) {
            *error = "Playback already in progress.";
        }
        return false;
    }
    if (sampleRate == 0 || durationFrames == 0) {
        if (error != nullptr) {
            *error = "Invalid playback format.";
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
        ? Pa_GetDefaultOutputDevice()
        : static_cast<PaDeviceIndex>(deviceIndex);
    if (device == paNoDevice) {
        if (error != nullptr) {
            *error = "No output audio device is available.";
        }
        return false;
    }

    const PaDeviceInfo* info = Pa_GetDeviceInfo(device);
    if (info == nullptr || info->maxOutputChannels == 0) {
        if (error != nullptr) {
            *error = "The selected output device is not available.";
        }
        return false;
    }

    const std::uint16_t channels = info->maxOutputChannels >= 2 ? 2 : 1;
    {
        std::lock_guard<std::mutex> lock(state_.mutex);
        state_.clips = std::move(clips);
        state_.positionFrame = std::min(startFrame, durationFrames);
        state_.preciseFrame = static_cast<double>(state_.positionFrame);
        state_.durationFrames = durationFrames;
        state_.loop = loop;
        state_.running = true;
        state_.playbackRate = playbackRate > 0.0F ? playbackRate : 1.0F;
        state_.sampleRate = sampleRate;
        state_.channels = channels;
        state_.peak = 0.0F;
    }

    PaStreamParameters outputParameters{};
    outputParameters.device = device;
    outputParameters.channelCount = channels;
    outputParameters.sampleFormat = paInt16;
    outputParameters.suggestedLatency = info->defaultLowOutputLatency;
    outputParameters.hostApiSpecificStreamInfo = nullptr;

    PaStream* stream = nullptr;
    PaError result = Pa_OpenStream(&stream, nullptr, &outputParameters, sampleRate, 256, paClipOff,
                                   playbackCallback, &state_);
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

bool PlaybackEngine::stop(std::string* error)
{
    if (stream_ == nullptr) {
        if (error != nullptr) {
            *error = "No playback is in progress.";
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
    return true;
}

bool PlaybackEngine::seek(std::size_t frame)
{
    std::lock_guard<std::mutex> lock(state_.mutex);
    if (!state_.running) {
        return false;
    }
    state_.positionFrame = std::min(frame, state_.durationFrames);
    state_.preciseFrame = static_cast<double>(state_.positionFrame);
    return true;
}

std::size_t PlaybackEngine::currentFrame() const
{
    std::lock_guard<std::mutex> lock(state_.mutex);
    return state_.positionFrame;
}

bool PlaybackEngine::isPlaying() const
{
    if (stream_ == nullptr) {
        return false;
    }
    std::lock_guard<std::mutex> lock(state_.mutex);
    return state_.running;
}

float PlaybackEngine::takePeak()
{
    std::lock_guard<std::mutex> lock(state_.mutex);
    const float peak = state_.peak;
    state_.peak = 0.0F;
    return peak;
}

}
