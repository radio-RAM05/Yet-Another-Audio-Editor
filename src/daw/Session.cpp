#include "Session.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace yaee {

Session::Session(std::uint32_t sampleRate)
    : sampleRate_(sampleRate)
{
    if (sampleRate_ == 0) {
        throw std::invalid_argument("The session sample rate must be greater than zero.");
    }
}

std::uint64_t Session::addAudioTrack(const std::string& name)
{
    return addTrack(name, TrackType::Audio);
}

std::uint64_t Session::addMidiTrack(const std::string& name)
{
    return addTrack(name, TrackType::Midi);
}

std::uint64_t Session::addTrack(const std::string& name, TrackType type)
{
    Track track;
    track.id = nextId_++;
    track.name = name.empty() ? (type == TrackType::Audio ? "Piste audio" : "Piste MIDI") : name;
    track.type = type;
    tracks_.push_back(std::move(track));
    return tracks_.back().id;
}

bool Session::removeTrack(std::uint64_t trackId)
{
    const auto it = std::find_if(tracks_.begin(), tracks_.end(), [trackId](const Track& track) {
        return track.id == trackId;
    });
    if (it == tracks_.end()) {
        return false;
    }
    tracks_.erase(it);
    return true;
}

Track* Session::track(std::uint64_t trackId)
{
    const auto it = std::find_if(tracks_.begin(), tracks_.end(), [trackId](const Track& track) {
        return track.id == trackId;
    });
    return it == tracks_.end() ? nullptr : &*it;
}

const Track* Session::track(std::uint64_t trackId) const
{
    const auto it = std::find_if(tracks_.begin(), tracks_.end(), [trackId](const Track& track) {
        return track.id == trackId;
    });
    return it == tracks_.end() ? nullptr : &*it;
}

std::vector<Track>& Session::tracks()
{
    return tracks_;
}

const std::vector<Track>& Session::tracks() const
{
    return tracks_;
}

std::uint64_t Session::addClip(std::uint64_t trackId, AudioClip clip)
{
    Track* target = track(trackId);
    if (target == nullptr || target->type != TrackType::Audio) {
        return 0;
    }
    clip.id = nextId_++;
    if (clip.name.empty()) {
        clip.name = "Clip";
    }
    target->clips.push_back(std::move(clip));
    return target->clips.back().id;
}

std::uint64_t Session::addNote(std::uint64_t trackId, MidiNote note)
{
    if (note.durationTicks == 0 || note.pitch > 127 || note.velocity > 127 || note.channel > 15) {
        throw std::invalid_argument("The MIDI note parameters are invalid.");
    }
    Track* target = track(trackId);
    if (target == nullptr || target->type != TrackType::Midi) {
        return 0;
    }
    note.id = nextId_++;
    target->notes.push_back(note);
    return target->notes.back().id;
}

bool Session::moveClip(std::uint64_t sourceTrackId, std::uint64_t clipId, std::uint64_t targetTrackId,
                       std::size_t startFrame)
{
    Track* source = track(sourceTrackId);
    Track* target = track(targetTrackId);
    if (source == nullptr || target == nullptr || source->type != TrackType::Audio
        || target->type != TrackType::Audio) {
        return false;
    }

    const auto clip = std::find_if(source->clips.begin(), source->clips.end(), [clipId](const AudioClip& item) {
        return item.id == clipId;
    });
    if (clip == source->clips.end()) {
        return false;
    }
    if (sourceTrackId == targetTrackId) {
        clip->startFrame = startFrame;
        return true;
    }

    AudioClip moved = std::move(*clip);
    source->clips.erase(clip);
    moved.startFrame = startFrame;
    target->clips.push_back(std::move(moved));
    return true;
}

bool Session::removeClip(std::uint64_t trackId, std::uint64_t clipId)
{
    Track* target = track(trackId);
    if (target == nullptr) {
        return false;
    }
    const auto it = std::find_if(target->clips.begin(), target->clips.end(), [clipId](const AudioClip& clip) {
        return clip.id == clipId;
    });
    if (it == target->clips.end()) {
        return false;
    }
    target->clips.erase(it);
    return true;
}

bool Session::removeNote(std::uint64_t trackId, std::uint64_t noteId)
{
    Track* target = track(trackId);
    if (target == nullptr) {
        return false;
    }
    const auto it = std::find_if(target->notes.begin(), target->notes.end(), [noteId](const MidiNote& note) {
        return note.id == noteId;
    });
    if (it == target->notes.end()) {
        return false;
    }
    target->notes.erase(it);
    return true;
}

std::size_t Session::contentDurationFrames() const
{
    std::size_t duration = 0;
    for (const Track& track : tracks_) {
        for (const AudioClip& clip : track.clips) {
            duration = std::max(duration, clip.startFrame + clip.buffer.frameCount());
        }
    }
    return duration;
}

std::uint32_t Session::sampleRate() const
{
    return sampleRate_;
}

double Session::tempoBpm() const
{
    return tempoBpm_;
}

void Session::setTempoBpm(double bpm)
{
    if (!std::isfinite(bpm) || bpm <= 0.0) {
        throw std::invalid_argument("The tempo must be greater than zero.");
    }
    tempoBpm_ = bpm;
}

int Session::timeSignatureNumerator() const
{
    return timeSignatureNumerator_;
}

int Session::timeSignatureDenominator() const
{
    return timeSignatureDenominator_;
}

void Session::setTimeSignature(int numerator, int denominator)
{
    if (numerator <= 0 || denominator <= 0) {
        throw std::invalid_argument("The time signature values must be greater than zero.");
    }
    timeSignatureNumerator_ = numerator;
    timeSignatureDenominator_ = denominator;
}

std::size_t Session::ticksPerQuarterNote() const
{
    return ticksPerQuarterNote_;
}

}
