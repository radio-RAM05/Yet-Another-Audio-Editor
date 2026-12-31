#include "audio/AudioBuffer.h"
#include "audio/Compressor.h"
#include "audio/EditorEngine.h"
#include "audio/GraphicEq.h"
#include "audio/HardLimiter.h"
#include "audio/Limiter.h"
#include "audio/WavFile.h"

#include <cmath>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

using yaee::AudioBuffer;
using yaee::EditorEngine;
using yaee::WavFile;

void expect(bool condition, const std::string& message)
{
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void expectNear(float actual, float expected, float tolerance = 0.0001F)
{
    if (std::abs(actual - expected) > tolerance) {
        throw std::runtime_error("Expected " + std::to_string(expected) + ", got " + std::to_string(actual));
    }
}

AudioBuffer mono(std::vector<float> samples)
{
    return AudioBuffer(8000, 1, std::move(samples));
}

void testAudioBuffer()
{
    AudioBuffer buffer = mono({0.0F, 0.25F, -0.5F, 1.0F});
    expect(buffer.frameCount() == 4, "Unexpected frame count.");
    expectNear(buffer.sample(2, 0), -0.5F);
    buffer.setSample(2, 0, 0.75F);
    expectNear(buffer.sample(2, 0), 0.75F);

    bool threw = false;
    try {
        static_cast<void>(buffer.sample(4, 0));
    } catch (const std::out_of_range&) {
        threw = true;
    }
    expect(threw, "Out-of-range access must throw.");

    AudioBuffer silent = AudioBuffer::silent(44100, 2, 3);
    expect(silent.frameCount() == 3 && silent.channels() == 2, "Invalid silent buffer.");
    expectNear(silent.sample(2, 1), 0.0F);

    AudioBuffer copy = buffer;
    copy.setSample(0, 0, 0.9F);
    expectNear(buffer.sample(0, 0), 0.0F);
    expectNear(copy.sample(0, 0), 0.9F);
}

void testAudioPeaks()
{
    const AudioBuffer buffer = mono({0.1F, -0.2F, 0.8F, -0.4F});
    const std::vector<yaee::AudioPeak> peaks = yaee::computeAudioPeaks(buffer, 2);
    expect(peaks.size() == 2, "Unexpected waveform peak count.");
    expectNear(peaks[0].minimum, -0.2F);
    expectNear(peaks[0].maximum, 0.1F);
    expectNear(peaks[1].minimum, -0.4F);
    expectNear(peaks[1].maximum, 0.8F);
    const std::vector<yaee::AudioPeak> segment = yaee::computeAudioPeaks(buffer, 2, 1, 2);
    expect(segment.size() == 2, "Unexpected segment peak count.");
    expectNear(segment[0].minimum, -0.2F);
    expectNear(segment[0].maximum, -0.2F);
    expectNear(segment[1].minimum, 0.8F);
    expectNear(segment[1].maximum, 0.8F);
    expect(yaee::computeAudioPeaks(buffer, 0).empty(), "Zero buckets must produce no peaks.");
}

void testResample()
{
    const AudioBuffer constant(44100, 1, std::vector<float>(441, 0.5F));
    const AudioBuffer upsampled = yaee::resample(constant, 48000);
    expect(upsampled.sampleRate() == 48000, "Resample must set the target sample rate.");
    expect(upsampled.frameCount() == 480, "Upsampling 441 frames at 44100 to 48000 must give 480 frames.");
    for (const float sample : upsampled.samples()) {
        expectNear(sample, 0.5F);
    }

    const AudioBuffer downsampled = yaee::resample(constant, 22050);
    expect(downsampled.sampleRate() == 22050, "Downsampling must set the target sample rate.");
    expect(downsampled.frameCount() == 221, "Downsampling 441 frames at 44100 to 22050 must give 221 frames.");

    const AudioBuffer ramp(4000, 1, {0.0F, 1.0F, 2.0F, 3.0F});
    const AudioBuffer doubled = yaee::resample(ramp, 8000);
    expect(doubled.frameCount() == 8, "Doubling the sample rate must double the frame count.");
    expectNear(doubled.sample(0, 0), 0.0F);
    expectNear(doubled.sample(2, 0), 1.0F);
    expectNear(doubled.sample(4, 0), 2.0F);
    expectNear(doubled.sample(1, 0), 0.5F);

    const AudioBuffer unchanged = yaee::resample(ramp, 4000);
    expect(unchanged.frameCount() == ramp.frameCount(), "Same-rate resample must preserve frames.");
    for (std::size_t frame = 0; frame < ramp.frameCount(); ++frame) {
        expectNear(unchanged.sample(frame, 0), ramp.sample(frame, 0));
    }

    const AudioBuffer stereo(44100, 2, {0.0F, 1.0F, 1.0F, 0.0F});
    const AudioBuffer stereoOut = yaee::resample(stereo, 48000);
    expect(stereoOut.channels() == 2, "Resample must preserve the channel count.");
    expect(stereoOut.frameCount() == 2, "Resample must preserve short buffer length ratio.");
}

void testVolumeEnvelope()
{
    std::vector<yaee::VolumePoint> envelope = yaee::makeVolumeEnvelope(4);
    envelope.insert(envelope.begin() + 1, yaee::VolumePoint{2, 0.0F});
    expectNear(yaee::volumeGainAt(envelope, 1, 1.0F), 0.5F);
    expectNear(yaee::volumeGainAt(envelope, 2, 1.0F), 0.0F);
    expectNear(yaee::volumeGainAt(envelope, 3, 1.0F), 0.5F);
    expectNear(yaee::volumeGainAt(envelope, 4, 1.0F), 1.0F);
}

void testLimiter()
{
    const AudioBuffer input(48000, 2, {0.25F, 0.25F, 2.0F, -2.0F, 0.5F, -0.5F});
    yaee::LimiterSettings settings;
    settings.thresholdDb = -6.0F;
    settings.ratio = 20.0F;
    settings.attackMs = 0.1F;
    yaee::Limiter limiter(settings);
    const AudioBuffer output = limiter.process(input);
    expect(output.frameCount() == input.frameCount(), "The limiter must preserve the frame count.");
    expect(output.channels() == input.channels(), "The limiter must preserve the channel count.");
    expect(std::abs(output.sample(1, 0)) <= 1.0F, "The limiter must prevent clipping.");
    expect(std::abs(output.sample(1, 0)) < std::abs(input.sample(1, 0)),
           "The limiter must attenuate signals above the threshold.");
}

void testHardLimiter()
{
    yaee::HardLimiterSettings settings;
    settings.limitDb = -6.0F;
    settings.boostDb = 0.0F;
    settings.releaseMs = 100.0F;
    const float limit = std::pow(10.0F, settings.limitDb / 20.0F);
    yaee::HardLimiter limiter(settings);

    const AudioBuffer loudInput(48000, 1, {0.1F, 2.0F, -2.0F, 0.1F});
    const AudioBuffer loudOutput = limiter.process(loudInput);
    expect(loudOutput.frameCount() == loudInput.frameCount(),
           "The hard limiter must preserve the frame count.");
    expectNear(std::abs(loudOutput.sample(1, 0)), limit);
    expectNear(std::abs(loudOutput.sample(2, 0)), limit);
    for (const float sample : loudOutput.samples()) {
        expect(std::abs(sample) <= limit + 1e-5F,
               "The hard limiter must hard-clip every sample at the limit.");
    }

    const AudioBuffer quietInput(48000, 1, {0.1F, 0.2F, -0.2F, 0.1F});
    const AudioBuffer quietOutput = limiter.process(quietInput);
    for (std::size_t frame = 0; frame < quietInput.frameCount(); ++frame) {
        expectNear(quietOutput.sample(frame, 0), quietInput.sample(frame, 0));
    }

    yaee::HardLimiterSettings boostSettings = settings;
    boostSettings.boostDb = 6.0F;
    boostSettings.limitDb = 0.0F;
    yaee::HardLimiter boostLimiter(boostSettings);
    const AudioBuffer boostInput(48000, 1, {0.25F, 0.25F});
    const AudioBuffer boostOutput = boostLimiter.process(boostInput);
    expectNear(boostOutput.sample(0, 0), 0.25F * std::pow(10.0F, 6.0F / 20.0F));

    yaee::HardLimiterSettings releaseSettings = settings;
    releaseSettings.limitDb = 0.0F;
    releaseSettings.boostDb = 6.0F;
    releaseSettings.releaseMs = 100.0F;
    yaee::HardLimiter releaseLimiter(releaseSettings);
    std::vector<float> releaseSamples(4800, 0.1F);
    releaseSamples[1] = 0.9F;
    const AudioBuffer releaseInput(48000, 1, std::move(releaseSamples));
    const AudioBuffer releaseOutput = releaseLimiter.process(releaseInput);
    expectNear(releaseOutput.sample(0, 0), 0.1F * std::pow(10.0F, 6.0F / 20.0F));
    expectNear(std::abs(releaseOutput.sample(1, 0)), 1.0F);
    expect(releaseOutput.sample(2, 0) < releaseOutput.sample(0, 0),
           "The hard limiter release must attenuate the signal after a peak.");
    expect(releaseOutput.sample(4799, 0) > releaseOutput.sample(2, 0),
           "The hard limiter release must recover gradually after a peak.");
}

void testCompressor()
{
    const AudioBuffer input(48000, 1, {0.1F, 1.0F, -1.0F, 0.2F});
    yaee::CompressorSettings settings;
    settings.thresholdDb = -6.0F;
    settings.ratio = 20.0F;
    settings.attackMs = 0.1F;
    yaee::Compressor compressor(settings);
    const AudioBuffer output = compressor.process(input);
    expect(output.frameCount() == input.frameCount(), "The compressor must preserve the frame count.");
    expect(std::abs(output.sample(1, 0)) < std::abs(input.sample(1, 0)),
           "The compressor must attenuate signals above the threshold.");
}

void testGraphicEq()
{
    yaee::GraphicEq eq;
    expect(eq.bandCount == 16, "The graphic EQ must provide 16 bands.");
    eq.setGain(0, 6.0F);
    expectNear(eq.gain(0), 6.0F);
    eq.setGain(0, 100.0F);
    expectNear(eq.gain(0), 12.0F);

    const AudioBuffer input(48000, 1, {0.0F, 0.25F, -0.5F, 1.0F});
    yaee::GraphicEq unity;
    const AudioBuffer unchanged = unity.process(input);
    for (std::size_t frame = 0; frame < input.frameCount(); ++frame) {
        expectNear(unchanged.sample(frame, 0), input.sample(frame, 0));
    }
    const AudioBuffer processed = eq.process(input);
    expect(processed.frameCount() == input.frameCount(), "The EQ must preserve the frame count.");
    for (const float sample : processed.samples()) {
        expect(std::isfinite(sample), "The EQ must produce finite samples.");
    }
}

void testWavRoundTrip()
{
    const std::filesystem::path path = std::filesystem::temp_directory_path() / "yaee-roundtrip.wav";
    const AudioBuffer original(16000, 2, {0.0F, 0.25F, -0.5F, 1.0F, -1.0F, 0.5F, 0.1F, -0.1F});
    WavFile::save(path.string(), original);
    const AudioBuffer loaded = WavFile::load(path.string());
    std::filesystem::remove(path);

    expect(loaded.sampleRate() == 16000, "Unexpected sample rate.");
    expect(loaded.channels() == 2, "Unexpected channel count.");
    expect(loaded.frameCount() == 4, "Unexpected WAV frame count.");
    for (std::size_t index = 0; index < original.samples().size(); ++index) {
        expectNear(loaded.samples()[index], original.samples()[index]);
    }
}

void testCutCopyPasteUndoRedo()
{
    EditorEngine engine;
    engine.setBuffer(mono({0.0F, 0.1F, 0.2F, 0.3F, 0.4F}));
    engine.setSelection(1, 3);
    engine.copy();
    expect(engine.hasClipboard(), "Copy must fill the clipboard.");

    engine.cut();
    expect(engine.buffer().frameCount() == 3, "Cut must remove the selection.");
    expectNear(engine.buffer().sample(0, 0), 0.0F);
    expectNear(engine.buffer().sample(1, 0), 0.3F);
    expectNear(engine.buffer().sample(2, 0), 0.4F);
    expect(engine.canUndo(), "Cut must create an undo snapshot.");

    engine.undo();
    expect(engine.buffer().frameCount() == 5, "Undo must restore the cut frames.");
    expectNear(engine.buffer().sample(1, 0), 0.1F);
    expectNear(engine.buffer().sample(2, 0), 0.2F);
    expect(engine.canRedo(), "Undo must create a redo snapshot.");

    engine.redo();
    expect(engine.buffer().frameCount() == 3, "Redo must reapply the cut.");
    engine.paste();
    expect(engine.buffer().frameCount() == 5, "Paste must restore the clipboard frames.");
    const std::vector<float> expected = {0.0F, 0.1F, 0.2F, 0.3F, 0.4F};
    for (std::size_t index = 0; index < expected.size(); ++index) {
        expectNear(engine.buffer().samples()[index], expected[index]);
    }

    engine.undo();
    expect(engine.buffer().frameCount() == 3, "Undo must revert the paste.");
}

void testPasteReplacesSelection()
{
    EditorEngine engine;
    engine.setBuffer(mono({0.0F, 0.1F, 0.2F, 0.3F}));
    engine.setSelection(1, 2);
    engine.copy();
    engine.setSelection(2, 4);
    engine.paste();

    expect(engine.buffer().frameCount() == 3, "Paste must replace the selected frame count.");
    expectNear(engine.buffer().sample(0, 0), 0.0F);
    expectNear(engine.buffer().sample(1, 0), 0.1F);
    expectNear(engine.buffer().sample(2, 0), 0.1F);
}

void testFadeAndNormalize()
{
    EditorEngine engine;
    engine.setBuffer(mono({0.25F, 0.5F, 0.75F, 1.0F}));
    engine.fadeIn();
    expectNear(engine.buffer().sample(0, 0), 0.0F);
    expectNear(engine.buffer().sample(1, 0), 0.5F / 3.0F);
    expectNear(engine.buffer().sample(3, 0), 1.0F);

    engine.undo();
    expectNear(engine.buffer().sample(0, 0), 0.25F);
    engine.fadeOut();
    expectNear(engine.buffer().sample(0, 0), 0.25F);
    expectNear(engine.buffer().sample(3, 0), 0.0F);

    engine.setBuffer(mono({0.25F, -0.5F}));
    engine.normalize(0.0F);
    expectNear(engine.buffer().sample(0, 0), 0.5F);
    expectNear(engine.buffer().sample(1, 0), -1.0F);

    engine.setBuffer(mono({0.25F, -0.5F}));
    engine.normalize();
    const float defaultTarget = std::pow(10.0F, -3.0F / 20.0F);
    expectNear(engine.buffer().sample(0, 0), 0.5F * defaultTarget);
    expectNear(engine.buffer().sample(1, 0), -defaultTarget);
}

void testSelectionEffects()
{
    EditorEngine engine;
    engine.setBuffer(mono({0.5F, 0.5F, 0.5F, 0.5F}));
    engine.setSelection(1, 3);
    engine.normalize(0.0F);

    expectNear(engine.buffer().sample(0, 0), 0.5F);
    expectNear(engine.buffer().sample(1, 0), 1.0F);
    expectNear(engine.buffer().sample(2, 0), 1.0F);
    expectNear(engine.buffer().sample(3, 0), 0.5F);
}

#ifdef YAEE_HAS_MP3
void testMp3RoundTrip()
{
    const std::filesystem::path path = std::filesystem::temp_directory_path() / "yaee-roundtrip.mp3";
    AudioBuffer original(44100, 1, std::vector<float>(4410));
    for (std::size_t index = 0; index < original.frameCount(); ++index) {
        const float phase = 6.28318530717958647692F * 440.0F * static_cast<float>(index) / 44100.0F;
        original.setSample(index, 0, 0.5F * std::sin(phase));
    }

    EditorEngine engine;
    engine.setBuffer(original);
    std::string error;
    expect(engine.saveMp3(path.string(), &error), error);
    expect(engine.loadMp3(path.string(), &error), error);
    std::filesystem::remove(path);

    expect(engine.buffer().sampleRate() == 44100, "Unexpected MP3 sample rate.");
    expect(engine.buffer().channels() == 1, "Unexpected MP3 channel count.");
    expect(!engine.buffer().isEmpty(), "The decoded MP3 buffer must not be empty.");
    for (const float sample : engine.buffer().samples()) {
        expect(std::isfinite(sample), "The decoded MP3 samples must be finite.");
    }
}

void testMp3StereoRoundTrip()
{
    const std::filesystem::path path = std::filesystem::temp_directory_path() / "yaee-stereo-roundtrip.mp3";
    AudioBuffer original(44100, 2, std::vector<float>(4410 * 2));
    for (std::size_t index = 0; index < original.frameCount(); ++index) {
        const float phase = 6.28318530717958647692F * 440.0F * static_cast<float>(index) / 44100.0F;
        original.setSample(index, 0, 0.4F * std::sin(phase));
        original.setSample(index, 1, 0.3F * std::cos(phase));
    }

    EditorEngine engine;
    engine.setBuffer(original);
    std::string error;
    expect(engine.saveMp3(path.string(), &error), error);
    expect(engine.loadMp3(path.string(), &error), error);
    std::filesystem::remove(path);

    expect(engine.buffer().sampleRate() == 44100, "Unexpected stereo MP3 sample rate.");
    expect(engine.buffer().channels() == 2, "Unexpected stereo MP3 channel count.");
    expect(!engine.buffer().isEmpty(), "The decoded stereo MP3 buffer must not be empty.");
    for (const float sample : engine.buffer().samples()) {
        expect(std::isfinite(sample), "The decoded stereo MP3 samples must be finite.");
    }
}
#endif

void testLoadError()
{
    EditorEngine engine;
    std::string error;
    expect(!engine.loadWav("/path/that/does/not/exist.wav", &error), "Loading a missing file must fail.");
    expect(!error.empty(), "A loading error must be reported.");
}

}

int main()
{
    const std::vector<std::pair<std::string, void (*)()>> tests = {
        {"AudioBuffer", testAudioBuffer},
        {"AudioPeaks", testAudioPeaks},
        {"Resample", testResample},
        {"VolumeEnvelope", testVolumeEnvelope},
        {"Limiter", testLimiter},
        {"HardLimiter", testHardLimiter},
        {"Compressor", testCompressor},
        {"GraphicEq", testGraphicEq},
        {"WavRoundTrip", testWavRoundTrip},
        {"CutCopyPasteUndoRedo", testCutCopyPasteUndoRedo},
        {"PasteReplacesSelection", testPasteReplacesSelection},
        {"FadeAndNormalize", testFadeAndNormalize},
        {"SelectionEffects", testSelectionEffects},
        {"LoadError", testLoadError},
#ifdef YAEE_HAS_MP3
        {"Mp3RoundTrip", testMp3RoundTrip},
        {"Mp3StereoRoundTrip", testMp3StereoRoundTrip},
#endif
    };

    int failures = 0;
    for (const auto& [name, test] : tests) {
        try {
            test();
            std::cout << "[PASS] " << name << '\n';
        } catch (const std::exception& exception) {
            ++failures;
            std::cerr << "[FAIL] " << name << ": " << exception.what() << '\n';
        }
    }
    return failures == 0 ? 0 : 1;
}
