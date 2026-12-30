#include "Session.h"

#include <algorithm>
#include <cmath>
#include <limits>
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

std::size_t audioClipLength(const AudioClip& clip)
{
    return clip.lengthFrames == 0 ? clip.buffer.frameCount() : clip.lengthFrames;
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

bool Session::splitClip(std::uint64_t trackId, std::uint64_t clipId, std::size_t splitFrame)
{
    Track* target = track(trackId);
    if (target == nullptr || target->type != TrackType::Audio) {
        return false;
    }
    const auto clip = std::find_if(target->clips.begin(), target->clips.end(), [clipId](const AudioClip& item) {
        return item.id == clipId;
    });
    if (clip == target->clips.end()) {
        return false;
    }

    const std::size_t length = audioClipLength(*clip);
    if (splitFrame <= clip->startFrame || splitFrame - clip->startFrame >= length) {
        return false;
    }
    const std::size_t relativeFrame = splitFrame - clip->startFrame;
    if (clip->sourceOffsetFrames > clip->buffer.frameCount()
        || relativeFrame > clip->buffer.frameCount() - clip->sourceOffsetFrames) {
        return false;
    }

    AudioClip right = *clip;
    right.id = nextId_++;
    right.startFrame = splitFrame;
    right.sourceOffsetFrames = clip->sourceOffsetFrames + relativeFrame;
    right.lengthFrames = length - relativeFrame;
    right.name = clip->name + " (suite)";
    clip->lengthFrames = relativeFrame;
    target->clips.insert(clip + 1, std::move(right));
    return true;
}

bool Session::trimClip(std::uint64_t trackId, std::uint64_t clipId, std::size_t newStartFrame,
                       std::size_t newLengthFrames)
{
    Track* target = track(trackId);
    if (target == nullptr || target->type != TrackType::Audio || newLengthFrames == 0
        || newStartFrame > std::numeric_limits<std::size_t>::max() - newLengthFrames) {
        return false;
    }
    const auto clip = std::find_if(target->clips.begin(), target->clips.end(), [clipId](const AudioClip& item) {
        return item.id == clipId;
    });
    if (clip == target->clips.end()) {
        return false;
    }

    std::size_t newSourceOffset = 0;
    if (newStartFrame >= clip->startFrame) {
        const std::size_t advance = newStartFrame - clip->startFrame;
        if (advance > std::numeric_limits<std::size_t>::max() - clip->sourceOffsetFrames) {
            return false;
        }
        newSourceOffset = clip->sourceOffsetFrames + advance;
    } else {
        const std::size_t retreat = clip->startFrame - newStartFrame;
        if (retreat > clip->sourceOffsetFrames) {
            return false;
        }
        newSourceOffset = clip->sourceOffsetFrames - retreat;
    }
    if (newSourceOffset > clip->buffer.frameCount()
        || newLengthFrames > clip->buffer.frameCount() - newSourceOffset) {
        return false;
    }

    clip->startFrame = newStartFrame;
    clip->sourceOffsetFrames = newSourceOffset;
    clip->lengthFrames = newLengthFrames;
    return true;
}

bool Session::addClipVolumePoint(std::uint64_t trackId, std::uint64_t clipId, std::size_t sourceFrame,
                                 float gain)
{
    if (!std::isfinite(gain) || gain < 0.0F || gain > 1.0F) {
        return false;
    }
    Track* target = track(trackId);
    if (target == nullptr || target->type != TrackType::Audio) {
        return false;
    }
    const auto clip = std::find_if(target->clips.begin(), target->clips.end(), [clipId](const AudioClip& item) {
        return item.id == clipId;
    });
    if (clip == target->clips.end() || sourceFrame > clip->buffer.frameCount()) {
        return false;
    }

    if (clip->volumeEnvelope.empty()) {
        clip->volumeEnvelope = makeVolumeEnvelope(clip->buffer.frameCount(), clip->gain);
    }
    auto& envelope = clip->volumeEnvelope;
    const auto point = std::lower_bound(envelope.begin(), envelope.end(), sourceFrame,
                                        [](const VolumePoint& item, std::size_t frame) {
        return item.frame < frame;
    });
    if (point != envelope.end() && point->frame == sourceFrame) {
        point->gain = gain;
    } else {
        envelope.insert(point, VolumePoint{sourceFrame, gain});
    }
    return true;
}

bool Session::setClipVolumePointGain(std::uint64_t trackId, std::uint64_t clipId, std::size_t pointIndex,
                                     float gain)
{
    if (!std::isfinite(gain) || gain < 0.0F || gain > 1.0F) {
        return false;
    }
    Track* target = track(trackId);
    if (target == nullptr || target->type != TrackType::Audio) {
        return false;
    }
    const auto clip = std::find_if(target->clips.begin(), target->clips.end(), [clipId](const AudioClip& item) {
        return item.id == clipId;
    });
    if (clip == target->clips.end() || pointIndex >= clip->volumeEnvelope.size()) {
        return false;
    }
    clip->volumeEnvelope[pointIndex].gain = gain;
    return true;
}

bool Session::moveClipVolumePoint(std::uint64_t trackId, std::uint64_t clipId, std::size_t pointIndex,
                                  std::size_t sourceFrame, float gain)
{
    if (!std::isfinite(gain) || gain < 0.0F || gain > 1.0F) {
        return false;
    }
    Track* target = track(trackId);
    if (target == nullptr || target->type != TrackType::Audio) {
        return false;
    }
    const auto clip = std::find_if(target->clips.begin(), target->clips.end(), [clipId](const AudioClip& item) {
        return item.id == clipId;
    });
    if (clip == target->clips.end() || pointIndex >= clip->volumeEnvelope.size()
        || sourceFrame > clip->buffer.frameCount()) {
        return false;
    }

    auto& envelope = clip->volumeEnvelope;
    envelope.erase(envelope.begin() + pointIndex);
    const auto point = std::lower_bound(envelope.begin(), envelope.end(), sourceFrame,
                                        [](const VolumePoint& item, std::size_t frame) {
        return item.frame < frame;
    });
    if (point != envelope.end() && point->frame == sourceFrame) {
        point->gain = gain;
    } else {
        envelope.insert(point, VolumePoint{sourceFrame, gain});
    }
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
            duration = std::max(duration, clip.startFrame + audioClipLength(clip));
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
