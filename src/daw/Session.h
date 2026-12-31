#pragma once

#include "audio/AudioBuffer.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace yaee {

enum class TrackType
{
    Audio,
    Midi
};

struct AudioClip
{
    std::uint64_t id = 0;
    std::string name;
    std::size_t startFrame = 0;
    std::size_t sourceOffsetFrames = 0;
    std::size_t lengthFrames = 0;
    AudioBuffer buffer;
    std::vector<AudioPeak> waveform;
    std::vector<VolumePoint> volumeEnvelope;
    float gain = 1.0F;
};

std::size_t audioClipLength(const AudioClip& clip);

struct MidiNote
{
    std::uint64_t id = 0;
    std::size_t startTick = 0;
    std::size_t durationTicks = 1;
    std::uint8_t pitch = 60;
    std::uint8_t velocity = 100;
    std::uint8_t channel = 0;
};

struct Track
{
    std::uint64_t id = 0;
    std::string name;
    TrackType type = TrackType::Audio;
    float volume = 1.0F;
    float pan = 0.0F;
    bool muted = false;
    bool solo = false;
    std::vector<AudioClip> clips;
    std::vector<MidiNote> notes;
};

class Session
{
public:
    explicit Session(std::uint32_t sampleRate = 44100);

    std::uint64_t addAudioTrack(const std::string& name);
    std::uint64_t addMidiTrack(const std::string& name);
    bool removeTrack(std::uint64_t trackId);

    Track* track(std::uint64_t trackId);
    const Track* track(std::uint64_t trackId) const;
    std::vector<Track>& tracks();
    const std::vector<Track>& tracks() const;

    std::uint64_t addClip(std::uint64_t trackId, AudioClip clip);
    std::uint64_t addNote(std::uint64_t trackId, MidiNote note);
    bool moveClip(std::uint64_t sourceTrackId, std::uint64_t clipId, std::uint64_t targetTrackId,
                  std::size_t startFrame);
    bool splitClip(std::uint64_t trackId, std::uint64_t clipId, std::size_t splitFrame);
    bool trimClip(std::uint64_t trackId, std::uint64_t clipId, std::size_t newStartFrame,
                  std::size_t newLengthFrames);
    bool addClipVolumePoint(std::uint64_t trackId, std::uint64_t clipId, std::size_t sourceFrame, float gain);
    bool setClipVolumePointGain(std::uint64_t trackId, std::uint64_t clipId, std::size_t pointIndex, float gain);
    bool moveClipVolumePoint(std::uint64_t trackId, std::uint64_t clipId, std::size_t pointIndex,
                             std::size_t sourceFrame, float gain);
    bool removeClip(std::uint64_t trackId, std::uint64_t clipId);
    bool removeNote(std::uint64_t trackId, std::uint64_t noteId);
    bool setTrackVolume(std::uint64_t trackId, float volume);
    bool setTrackPan(std::uint64_t trackId, float pan);
    bool setTrackMuted(std::uint64_t trackId, bool muted);
    bool setTrackSolo(std::uint64_t trackId, bool solo);
    bool replaceClipBuffer(std::uint64_t trackId, std::uint64_t clipId, AudioBuffer buffer);

    bool undo();
    bool redo();
    bool canUndo() const;
    bool canRedo() const;
    void clearHistory();

    std::size_t contentDurationFrames() const;
    std::uint32_t sampleRate() const;
    bool setSampleRate(std::uint32_t sampleRate);
    double tempoBpm() const;
    void setTempoBpm(double bpm);
    int timeSignatureNumerator() const;
    int timeSignatureDenominator() const;
    void setTimeSignature(int numerator, int denominator);
    std::size_t ticksPerQuarterNote() const;

private:
    struct Snapshot
    {
        std::vector<Track> tracks;
        std::uint64_t nextId = 1;
        double tempoBpm = 120.0;
        int timeSignatureNumerator = 4;
        int timeSignatureDenominator = 4;
        std::size_t ticksPerQuarterNote = 480;
    };

    std::uint64_t addTrack(const std::string& name, TrackType type);
    Snapshot snapshot() const;
    void restore(const Snapshot& snapshot);
    void recordState();

    std::uint64_t nextId_ = 1;
    std::uint32_t sampleRate_;
    double tempoBpm_ = 120.0;
    int timeSignatureNumerator_ = 4;
    int timeSignatureDenominator_ = 4;
    std::size_t ticksPerQuarterNote_ = 480;
    std::vector<Track> tracks_;
    std::vector<Snapshot> history_;
    std::size_t historyIndex_ = 0;
};

}
