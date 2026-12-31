#pragma once

#include <string>
#include <vector>

namespace yaee {

struct AudioDeviceInfo
{
    int index = -1;
    std::string name;
};

class AudioDevices
{
public:
    static void initialize();
    static std::vector<AudioDeviceInfo> inputs();
    static std::vector<AudioDeviceInfo> outputs();
    static int defaultInput();
    static int defaultOutput();
};

}
