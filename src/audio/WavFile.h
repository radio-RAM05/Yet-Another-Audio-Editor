#pragma once

#include "AudioBuffer.h"

#include <string>

namespace yaee {

class WavFile
{
public:
    static AudioBuffer load(const std::string& path);
    static void save(const std::string& path, const AudioBuffer& buffer);
};

}
