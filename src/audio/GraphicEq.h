#pragma once

#include "AudioBuffer.h"

#include <array>
#include <cstddef>

namespace yaee {

class GraphicEq
{
public:
    static constexpr std::size_t bandCount = 16;

    GraphicEq() = default;

    void setGain(std::size_t band, float gainDb);
    float gain(std::size_t band) const;
    float frequency(std::size_t band) const;
    AudioBuffer process(const AudioBuffer& input) const;

private:
    std::array<float, bandCount> gains_{};
};

}
