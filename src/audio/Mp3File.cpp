#include "Mp3File.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <lame/lame.h>
#include <mpg123.h>

namespace yaee {
namespace {

class Mpg123Runtime
{
public:
    Mpg123Runtime()
    {
        if (mpg123_init() != MPG123_OK) {
            throw std::runtime_error("Unable to initialize mpg123.");
        }
    }

    ~Mpg123Runtime()
    {
        mpg123_exit();
    }
};

void initializeMpg123()
{
    static Mpg123Runtime runtime;
}

class Mpg123Session
{
public:
    Mpg123Session()
    {
        initializeMpg123();
        int error = MPG123_OK;
        handle_ = mpg123_new(nullptr, &error);
        if (handle_ == nullptr) {
            throw std::runtime_error("Unable to create an mpg123 decoder.");
        }
    }

    ~Mpg123Session()
    {
        if (handle_ != nullptr) {
            if (opened_) {
                mpg123_close(handle_);
            }
            mpg123_delete(handle_);
        }
    }

    Mpg123Session(const Mpg123Session&) = delete;
    Mpg123Session& operator=(const Mpg123Session&) = delete;

    void configure()
    {
        if (mpg123_format_none(handle_) != MPG123_OK
            || mpg123_format2(handle_, 0, MPG123_MONO | MPG123_STEREO, MPG123_ENC_SIGNED_16) != MPG123_OK) {
            throw std::runtime_error(errorMessage("Unable to configure the MP3 decoder"));
        }
    }

    void open(const std::string& path)
    {
        if (mpg123_open(handle_, path.c_str()) != MPG123_OK) {
            throw std::runtime_error(errorMessage("Unable to open the MP3 file"));
        }
        opened_ = true;
    }

    void getFormat(long& rate, int& channels, int& encoding)
    {
        if (mpg123_getformat(handle_, &rate, &channels, &encoding) != MPG123_OK) {
            throw std::runtime_error(errorMessage("Unable to read the MP3 format"));
        }
    }

    std::vector<std::uint8_t> readAll(long expectedRate, int expectedChannels, int expectedEncoding)
    {
        std::vector<std::uint8_t> pcm;
        std::array<unsigned char, 16384> chunk{};

        for (;;) {
            std::size_t done = 0;
            const int result = mpg123_read(handle_, chunk.data(), chunk.size(), &done);
            if (done > 0) {
                pcm.insert(pcm.end(), chunk.begin(), chunk.begin() + static_cast<std::ptrdiff_t>(done));
            }

            if (result == MPG123_DONE) {
                break;
            }
            if (result == MPG123_NEW_FORMAT) {
                long rate = 0;
                int channels = 0;
                int encoding = 0;
                getFormat(rate, channels, encoding);
                if (rate != expectedRate || channels != expectedChannels || encoding != expectedEncoding) {
                    throw std::runtime_error("The MP3 format changed during decoding.");
                }
                continue;
            }
            if (result != MPG123_OK) {
                throw std::runtime_error(errorMessage("Unable to decode the MP3 file"));
            }
            if (done == 0) {
                throw std::runtime_error("The MP3 decoder made no progress.");
            }
        }

        return pcm;
    }

private:
    std::string errorMessage(const std::string& prefix) const
    {
        const char* error = mpg123_strerror(handle_);
        return prefix + ": " + (error == nullptr ? "unknown error" : error);
    }

    mpg123_handle* handle_ = nullptr;
    bool opened_ = false;
};

class LameSession
{
public:
    LameSession()
        : handle_(lame_init())
    {
        if (handle_ == nullptr) {
            throw std::runtime_error("Unable to initialize LAME.");
        }
    }

    ~LameSession()
    {
        if (handle_ != nullptr) {
            lame_close(handle_);
        }
    }

    LameSession(const LameSession&) = delete;
    LameSession& operator=(const LameSession&) = delete;

    lame_t get() const
    {
        return handle_;
    }

private:
    lame_t handle_ = nullptr;
};

std::int16_t toPcm16(float sample)
{
    const float clamped = std::clamp(sample, -1.0F, 1.0F);
    const float scaled = clamped < 0.0F ? clamped * 32768.0F : clamped * 32767.0F;
    return static_cast<std::int16_t>(std::lround(scaled));
}

}

AudioBuffer Mp3File::load(const std::string& path)
{
    Mpg123Session session;
    session.configure();
    session.open(path);

    long rate = 0;
    int channels = 0;
    int encoding = 0;
    session.getFormat(rate, channels, encoding);
    if (rate <= 0 || static_cast<unsigned long>(rate) > std::numeric_limits<std::uint32_t>::max()) {
        throw std::runtime_error("The MP3 file has an invalid sample rate.");
    }
    if (channels != 1 && channels != 2) {
        throw std::runtime_error("Only mono and stereo MP3 files are supported.");
    }
    if (encoding != MPG123_ENC_SIGNED_16) {
        throw std::runtime_error("The MP3 decoder did not produce signed 16-bit samples.");
    }

    const std::vector<std::uint8_t> pcm = session.readAll(rate, channels, encoding);
    const std::size_t blockAlign = static_cast<std::size_t>(channels) * 2U;
    if (pcm.size() % blockAlign != 0) {
        throw std::runtime_error("The decoded MP3 data is not frame-aligned.");
    }

    std::vector<float> samples(pcm.size() / 2U);
    for (std::size_t index = 0; index < samples.size(); ++index) {
        std::int16_t value = 0;
        std::memcpy(&value, pcm.data() + index * 2U, sizeof(value));
        samples[index] = value < 0
            ? static_cast<float>(value) / 32768.0F
            : static_cast<float>(value) / 32767.0F;
    }

    return AudioBuffer(static_cast<std::uint32_t>(rate),
                       static_cast<std::uint16_t>(channels),
                       std::move(samples));
}

void Mp3File::save(const std::string& path, const AudioBuffer& buffer)
{
    if (buffer.channels() != 1 && buffer.channels() != 2) {
        throw std::runtime_error("Only mono and stereo audio can be encoded as MP3.");
    }
    if (buffer.sampleRate() == 0 || buffer.sampleRate() > static_cast<std::uint32_t>(std::numeric_limits<int>::max())) {
        throw std::runtime_error("The audio sample rate is not supported by MP3 encoding.");
    }

    LameSession session;
    lame_t lame = session.get();
    if (lame_set_num_channels(lame, buffer.channels()) != 0
        || lame_set_in_samplerate(lame, static_cast<int>(buffer.sampleRate())) != 0
        || lame_set_brate(lame, 192) != 0
        || lame_set_quality(lame, 2) != 0) {
        throw std::runtime_error("Unable to configure the MP3 encoder.");
    }
    if (lame_init_params(lame) < 0) {
        throw std::runtime_error("Unable to initialize the MP3 encoder parameters.");
    }

    std::vector<std::uint8_t> encoded;
    constexpr std::size_t chunkFrames = 1152;
    const std::size_t channels = buffer.channels();

    for (std::size_t start = 0; start < buffer.frameCount(); start += chunkFrames) {
        const std::size_t count = std::min(chunkFrames, buffer.frameCount() - start);
        std::vector<short> left(count);
        std::vector<short> right(channels == 2 ? count : 0);
        for (std::size_t index = 0; index < count; ++index) {
            left[index] = toPcm16(buffer.samples()[(start + index) * channels]);
            if (channels == 2) {
                right[index] = toPcm16(buffer.samples()[(start + index) * channels + 1]);
            }
        }

        std::vector<std::uint8_t> chunk(
            static_cast<std::size_t>(std::ceil(1.25 * static_cast<double>(count * channels) + 7200.0)));
        const short* rightData = channels == 2 ? right.data() : left.data();
        const int result = lame_encode_buffer(
            lame,
            left.data(),
            rightData,
            static_cast<int>(count),
            chunk.data(),
            static_cast<int>(chunk.size()));
        if (result < 0) {
            throw std::runtime_error("Unable to encode an MP3 data chunk (LAME error "
                                     + std::to_string(result) + ").");
        }
        encoded.insert(encoded.end(), chunk.begin(), chunk.begin() + result);
    }

    std::array<std::uint8_t, 7200> tail{};
    const int tailSize = lame_encode_flush(lame, tail.data(), static_cast<int>(tail.size()));
    if (tailSize < 0) {
        throw std::runtime_error("Unable to flush the MP3 encoder (LAME error "
                                 + std::to_string(tailSize) + ").");
    }
    encoded.insert(encoded.end(), tail.begin(), tail.begin() + tailSize);

    std::ofstream output(path, std::ios::binary);
    if (!output) {
        throw std::runtime_error("Unable to create the MP3 file.");
    }
    output.write(reinterpret_cast<const char*>(encoded.data()), static_cast<std::streamsize>(encoded.size()));
    if (!output) {
        throw std::runtime_error("Unable to write the MP3 file.");
    }
}

}
