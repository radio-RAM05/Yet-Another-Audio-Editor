#include "AudioDevices.h"

#include <portaudio.h>

#include <stdexcept>
#include <utility>

namespace yaee {
namespace {

class PortAudioRuntime
{
public:
    PortAudioRuntime()
    {
        if (Pa_Initialize() != paNoError) {
            throw std::runtime_error("Unable to initialize PortAudio.");
        }
    }

    ~PortAudioRuntime()
    {
        Pa_Terminate();
    }
};

void initializePortAudio()
{
    static PortAudioRuntime runtime;
}

std::vector<AudioDeviceInfo> devices(bool input)
{
    initializePortAudio();
    const PaDeviceIndex count = Pa_GetDeviceCount();
    if (count < 0) {
        throw std::runtime_error("Unable to enumerate audio devices.");
    }

    std::vector<AudioDeviceInfo> result;
    for (PaDeviceIndex index = 0; index < count; ++index) {
        const PaDeviceInfo* info = Pa_GetDeviceInfo(index);
        if (info == nullptr) {
            continue;
        }
        const bool supported = input ? info->maxInputChannels > 0 : info->maxOutputChannels > 0;
        if (supported) {
            result.push_back({static_cast<int>(index), info->name});
        }
    }
    return result;
}

int defaultDevice(bool input)
{
    initializePortAudio();
    const PaDeviceIndex index = input ? Pa_GetDefaultInputDevice() : Pa_GetDefaultOutputDevice();
    return index == paNoDevice ? -1 : static_cast<int>(index);
}

}

void AudioDevices::initialize()
{
    initializePortAudio();
}

std::vector<AudioDeviceInfo> AudioDevices::inputs()
{
    return devices(true);
}

std::vector<AudioDeviceInfo> AudioDevices::outputs()
{
    return devices(false);
}

int AudioDevices::defaultInput()
{
    return defaultDevice(true);
}

int AudioDevices::defaultOutput()
{
    return defaultDevice(false);
}

}
