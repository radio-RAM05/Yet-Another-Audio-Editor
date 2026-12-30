#include "daw/Session.h"

#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

using yaee::AudioBuffer;
using yaee::AudioClip;
using yaee::MidiNote;
using yaee::Session;
using yaee::TrackType;

void expect(bool condition, const std::string& message)
{
    if (!condition) {
        throw std::runtime_error(message);
    }
}

void testTracksClipsAndNotes()
{
    Session session(48000);
    const std::uint64_t audioTrack = session.addAudioTrack("Audio 1");
    const std::uint64_t midiTrack = session.addMidiTrack("MIDI 1");
    expect(audioTrack != 0 && midiTrack != 0 && audioTrack != midiTrack, "Track identifiers must be unique.");
    expect(session.track(audioTrack)->type == TrackType::Audio, "Unexpected audio track type.");
    expect(session.track(midiTrack)->type == TrackType::Midi, "Unexpected MIDI track type.");

    AudioClip clip;
    clip.name = "Intro";
    clip.startFrame = 48000;
    clip.buffer = AudioBuffer(48000, 1, std::vector<float>(48000, 0.0F));
    const std::uint64_t clipId = session.addClip(audioTrack, clip);
    expect(clipId != 0, "The clip must be added to an audio track.");
    expect(session.contentDurationFrames() == 96000, "Unexpected session content duration.");
    expect(session.addClip(midiTrack, clip) == 0, "Clips must not be added to MIDI tracks.");

    MidiNote note;
    note.startTick = 480;
    note.durationTicks = 480;
    note.pitch = 64;
    const std::uint64_t noteId = session.addNote(midiTrack, note);
    expect(noteId != 0, "The note must be added to a MIDI track.");
    expect(session.addNote(audioTrack, note) == 0, "Notes must not be added to audio tracks.");
    expect(session.removeNote(midiTrack, noteId), "The note must be removable.");
    expect(session.removeClip(audioTrack, clipId), "The clip must be removable.");
    expect(session.contentDurationFrames() == 0, "The session must be empty after clip removal.");
    expect(session.removeTrack(midiTrack), "The MIDI track must be removable.");
    expect(session.track(midiTrack) == nullptr, "The removed track must not be found.");
}

void testMoveClipBetweenTracks()
{
    Session session(48000);
    const std::uint64_t firstTrack = session.addAudioTrack("Audio 1");
    const std::uint64_t secondTrack = session.addAudioTrack("Audio 2");
    const std::uint64_t midiTrack = session.addMidiTrack("MIDI");

    AudioClip clip;
    clip.name = "Intro";
    clip.startFrame = 10;
    clip.buffer = AudioBuffer(48000, 1, std::vector<float>(100, 0.0F));
    const std::uint64_t clipId = session.addClip(firstTrack, clip);

    expect(session.moveClip(firstTrack, clipId, secondTrack, 25), "The clip must move between audio tracks.");
    expect(session.track(firstTrack)->clips.empty(), "The source track must not retain the moved clip.");
    expect(session.track(secondTrack)->clips.size() == 1, "The target track must contain the moved clip.");
    const AudioClip& moved = session.track(secondTrack)->clips.front();
    expect(moved.id == clipId, "Moving a clip must preserve its identifier.");
    expect(moved.startFrame == 25, "Moving a clip must update its start frame.");
    expect(moved.buffer.frameCount() == 100, "Moving a clip must preserve its audio buffer.");
    expect(session.contentDurationFrames() == 125, "The session duration must follow the moved clip.");

    expect(!session.moveClip(secondTrack, clipId, midiTrack, 0), "Audio clips must not move to MIDI tracks.");
    expect(session.track(secondTrack)->clips.size() == 1, "A rejected move must preserve the clip.");
    expect(session.moveClip(secondTrack, clipId, secondTrack, 40), "A clip must move within its track.");
    expect(session.track(secondTrack)->clips.front().startFrame == 40, "The same-track start frame must be updated.");
    expect(!session.moveClip(firstTrack, clipId, secondTrack, 0), "A missing source clip must be rejected.");
}

void testSessionParameters()
{
    Session session;
    session.setTempoBpm(90.0);
    session.setTimeSignature(3, 4);
    expect(session.tempoBpm() == 90.0, "Unexpected tempo.");
    expect(session.timeSignatureNumerator() == 3, "Unexpected time signature numerator.");
    expect(session.timeSignatureDenominator() == 4, "Unexpected time signature denominator.");
    expect(session.ticksPerQuarterNote() == 480, "Unexpected ticks per quarter note.");

    bool tempoThrew = false;
    try {
        session.setTempoBpm(0.0);
    } catch (const std::invalid_argument&) {
        tempoThrew = true;
    }
    expect(tempoThrew, "A zero tempo must be rejected.");

    bool signatureThrew = false;
    try {
        session.setTimeSignature(0, 4);
    } catch (const std::invalid_argument&) {
        signatureThrew = true;
    }
    expect(signatureThrew, "An invalid time signature must be rejected.");

    bool noteThrew = false;
    const std::uint64_t midiTrack = session.addMidiTrack("MIDI");
    MidiNote note;
    note.pitch = 200;
    try {
        session.addNote(midiTrack, note);
    } catch (const std::invalid_argument&) {
        noteThrew = true;
    }
    expect(noteThrew, "An invalid MIDI pitch must be rejected.");
}

}

int main()
{
    const std::vector<std::pair<std::string, void (*)()>> tests = {
        {"TracksClipsAndNotes", testTracksClipsAndNotes},
        {"MoveClipBetweenTracks", testMoveClipBetweenTracks},
        {"SessionParameters", testSessionParameters},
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
