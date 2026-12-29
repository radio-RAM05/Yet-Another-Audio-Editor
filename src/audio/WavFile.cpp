#include "WavFile.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

namespace yaee {
namespace {

using Bytes = std::vector<std::uint8_t>;

bool hasId(const Bytes& bytes, std::size_t offset, const char* id)
{
    return offset + 4 <= bytes.size()
        && std::equal(id, id + 4, bytes.begin() + static_cast<std::ptrdiff_t>(offset));
}

std::uint16_t readU16(const Bytes& bytes, std::size_t offset)
{
    return static_cast<std::uint16_t>(bytes[offset])
        | static_cast<std::uint16_t>(bytes[offset + 1] << 8);
}

std::uint32_t readU32(const Bytes& bytes, std::size_t offset)
{
    return static_cast<std::uint32_t>(bytes[offset])
        | (static_cast<std::uint32_t>(bytes[offset + 1]) << 8)
        | (static_cast<std::uint32_t>(bytes[offset + 2]) << 16)
        | (static_cast<std::uint32_t>(bytes[offset + 3]) << 24);
}

void appendId(Bytes& bytes, const char* id)
{
    bytes.insert(bytes.end(), id, id + 4);
}

void appendU16(Bytes& bytes, std::uint16_t value)
{
    bytes.push_back(static_cast<std::uint8_t>(value & 0xffU));
    bytes.push_back(static_cast<std::uint8_t>((value >> 8) & 0xffU));
}

void appendU32(Bytes& bytes, std::uint32_t value)
{
    bytes.push_back(static_cast<std::uint8_t>(value & 0xffU));
    bytes.push_back(static_cast<std::uint8_t>((value >> 8) & 0xffU));
    bytes.push_back(static_cast<std::uint8_t>((value >> 16) & 0xffU));
    bytes.push_back(static_cast<std::uint8_t>((value >> 24) & 0xffU));
}

std::int16_t toPcm16(float sample)
{
    const float clamped = std::clamp(sample, -1.0F, 1.0F);
    const float scaled = clamped < 0.0F ? clamped * 32768.0F : clamped * 32767.0F;
    return static_cast<std::int16_t>(std::lround(scaled));
}

}

AudioBuffer WavFile::load(const std::string& path)
{
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        throw std::runtime_error("Unable to open the WAV file.");
    }

    const Bytes bytes((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
    if (bytes.size() < 12 || !hasId(bytes, 0, "RIFF") || !hasId(bytes, 8, "WAVE")) {
        throw std::runtime_error("The file is not a valid RIFF/WAVE file.");
    }

    bool formatFound = false;
    bool dataFound = false;
    std::uint16_t audioFormat = 0;
    std::uint16_t channels = 0;
    std::uint16_t bitsPerSample = 0;
    std::uint32_t sampleRate = 0;
    std::size_t dataOffset = 0;
    std::size_t dataSize = 0;
    std::size_t offset = 12;

    while (offset + 8 <= bytes.size()) {
        const std::uint32_t chunkSize = readU32(bytes, offset + 4);
        const std::size_t payloadOffset = offset + 8;
        if (chunkSize > bytes.size() - payloadOffset) {
            throw std::runtime_error("A WAV chunk is truncated.");
        }

        if (hasId(bytes, offset, "fmt ")) {
            if (chunkSize < 16) {
                throw std::runtime_error("The WAV format chunk is invalid.");
            }
            audioFormat = readU16(bytes, payloadOffset);
            channels = readU16(bytes, payloadOffset + 2);
            sampleRate = readU32(bytes, payloadOffset + 4);
            bitsPerSample = readU16(bytes, payloadOffset + 14);
            formatFound = true;
        } else if (hasId(bytes, offset, "data") && !dataFound) {
            dataOffset = payloadOffset;
            dataSize = chunkSize;
            dataFound = true;
        }

        offset = payloadOffset + chunkSize;
        if (chunkSize % 2 != 0 && offset < bytes.size()) {
            ++offset;
        }
    }

    if (!formatFound || !dataFound) {
        throw std::runtime_error("The WAV file has no format or data chunk.");
    }
    if (audioFormat != 1 || bitsPerSample != 16) {
        throw std::runtime_error("Only 16-bit PCM WAV files are supported.");
    }
    if (channels == 0 || sampleRate == 0) {
        throw std::runtime_error("The WAV file has invalid audio parameters.");
    }

    const std::size_t blockAlign = static_cast<std::size_t>(channels) * 2;
    if (dataSize % blockAlign != 0) {
        throw std::runtime_error("The WAV data chunk is not frame-aligned.");
    }

    const std::size_t frameCount = dataSize / blockAlign;
    std::vector<float> samples(frameCount * channels);
    for (std::size_t index = 0; index < samples.size(); ++index) {
        const auto value = static_cast<std::int16_t>(readU16(bytes, dataOffset + index * 2));
        samples[index] = value < 0
            ? static_cast<float>(value) / 32768.0F
            : static_cast<float>(value) / 32767.0F;
    }

    return AudioBuffer(sampleRate, channels, std::move(samples));
}

void WavFile::save(const std::string& path, const AudioBuffer& buffer)
{
    if (buffer.channels() == 0 || buffer.sampleRate() == 0) {
        throw std::runtime_error("There is no audio buffer to save.");
    }
    if (buffer.samples().size() > (std::numeric_limits<std::uint32_t>::max() - 36U) / 2U) {
        throw std::runtime_error("The audio buffer is too large for a WAV file.");
    }

    const auto dataSize = static_cast<std::uint32_t>(buffer.samples().size() * 2U);
    const auto blockAlign = static_cast<std::uint16_t>(buffer.channels() * 2U);
    const auto byteRate = static_cast<std::uint32_t>(buffer.sampleRate()) * blockAlign;

    Bytes bytes;
    bytes.reserve(44U + dataSize);
    appendId(bytes, "RIFF");
    appendU32(bytes, 36U + dataSize);
    appendId(bytes, "WAVE");
    appendId(bytes, "fmt ");
    appendU32(bytes, 16);
    appendU16(bytes, 1);
    appendU16(bytes, buffer.channels());
    appendU32(bytes, buffer.sampleRate());
    appendU32(bytes, byteRate);
    appendU16(bytes, blockAlign);
    appendU16(bytes, 16);
    appendId(bytes, "data");
    appendU32(bytes, dataSize);

    for (const float sample : buffer.samples()) {
        appendU16(bytes, static_cast<std::uint16_t>(toPcm16(sample)));
    }

    std::ofstream output(path, std::ios::binary);
    if (!output) {
        throw std::runtime_error("Unable to create the WAV file.");
    }
    output.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    if (!output) {
        throw std::runtime_error("Unable to write the WAV file.");
    }
}

}
