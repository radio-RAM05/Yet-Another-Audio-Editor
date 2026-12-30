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

void testClipEditing()
{
    Session session(48000);
    const std::uint64_t trackId = session.addAudioTrack("Audio");
    AudioClip clip;
    clip.name = "Long";
    clip.startFrame = 100;
    clip.buffer = AudioBuffer(48000, 1, {0.0F, 0.25F, -0.5F, 1.0F, -1.0F, 0.5F, 0.1F, -0.1F});
    clip.volumeEnvelope = yaee::makeVolumeEnvelope(clip.buffer.frameCount());
    const std::uint64_t clipId = session.addClip(trackId, std::move(clip));

    expect(session.splitClip(trackId, clipId, 103), "The clip must split inside its bounds.");
    expect(session.track(trackId)->clips.size() == 2, "Splitting must create two clips.");
    const auto& left = session.track(trackId)->clips[0];
    const auto& right = session.track(trackId)->clips[1];
    expect(left.lengthFrames == 3 && left.sourceOffsetFrames == 0, "Unexpected left split range.");
    expect(right.startFrame == 103 && right.sourceOffsetFrames == 3 && right.lengthFrames == 5,
           "Unexpected right split range.");
    expect(left.buffer.frameCount() == 8 && right.buffer.frameCount() == 8,
           "Splitting must preserve the source buffer.");
    expect(!session.splitClip(trackId, clipId, 100), "Splitting at the clip start must be rejected.");

    const std::uint64_t rightId = right.id;
    expect(session.trimClip(trackId, rightId, 102, 6), "The clip must trim into its source buffer.");
    const auto& trimmed = session.track(trackId)->clips[1];
    expect(trimmed.startFrame == 102 && trimmed.sourceOffsetFrames == 2 && trimmed.lengthFrames == 6,
           "Unexpected trimmed range.");
    expect(trimmed.buffer.frameCount() == 8, "Trimming must not destroy source samples.");

    expect(session.addClipVolumePoint(trackId, rightId, 4, 0.25F), "A volume point must be added.");
    expect(session.setClipVolumePointGain(trackId, rightId, 1, 0.5F), "A volume point must be editable.");
    expect(yaee::volumeGainAt(session.track(trackId)->clips[1].volumeEnvelope, 4, 1.0F) == 0.5F,
           "The edited volume point must be used.");
    expect(!session.trimClip(trackId, rightId, 0, 1), "Trimming before the source must be rejected.");
}

void testVolumePointMovement()
{
    Session session(48000);
    const std::uint64_t trackId = session.addAudioTrack("Audio");
    AudioClip clip;
    clip.buffer = AudioBuffer(48000, 1, std::vector<float>(10, 0.0F));
    clip.volumeEnvelope = yaee::makeVolumeEnvelope(clip.buffer.frameCount());
    const std::uint64_t clipId = session.addClip(trackId, std::move(clip));

    expect(session.addClipVolumePoint(trackId, clipId, 2, 0.25F), "The first volume point must be added.");
    expect(session.addClipVolumePoint(trackId, clipId, 6, 0.5F), "The second volume point must be added.");
    expect(session.moveClipVolumePoint(trackId, clipId, 1, 4, 0.75F), "A volume point must move horizontally.");

    const auto& envelope = session.track(trackId)->clips.front().volumeEnvelope;
    expect(envelope.size() == 4, "Moving a point must preserve the point count.");
    expect(envelope[0].frame == 0 && envelope[1].frame == 4 && envelope[2].frame == 6
               && envelope[3].frame == 10,
           "Moved points must remain sorted by source frame.");
    expect(envelope[1].gain == 0.75F, "Moving a point must preserve its new gain.");

    expect(!session.moveClipVolumePoint(trackId, clipId, 1, 7, 0.5F),
           "A point must not cross its next neighbour.");
    expect(envelope[1].frame == 4 && envelope[1].gain == 0.75F,
           "A rejected crossing must preserve the original point.");
    expect(session.moveClipVolumePoint(trackId, clipId, 2, 5, 0.5F),
           "A point must be able to move between its neighbours.");
    expect(!session.moveClipVolumePoint(trackId, clipId, 2, 4, 0.5F),
           "A point must not move onto its previous neighbour.");
    expect(!session.moveClipVolumePoint(trackId, clipId, 1, 11, 0.5F),
           "A point must not move beyond the source buffer.");
    expect(!session.moveClipVolumePoint(trackId, clipId, 1, 2, -0.1F),
           "A point must not receive a negative gain.");
}

void testUndoRedo()
{
    Session session(48000);
    const std::uint64_t trackId = session.addAudioTrack("Audio");
    session.clearHistory();

    AudioClip first;
    first.buffer = AudioBuffer(48000, 1, std::vector<float>(4, 0.0F));
    session.addClip(trackId, first);
    AudioClip second;
    second.buffer = first.buffer;
    session.addClip(trackId, second);
    expect(session.track(trackId)->clips.size() == 2, "Two clips must be present before undo.");

    expect(session.undo(), "The first undo must succeed.");
    expect(session.track(trackId)->clips.size() == 1, "The first undo must remove only the latest clip.");
    expect(session.undo(), "The second undo must succeed.");
    expect(session.track(trackId)->clips.empty(), "The second undo must restore the earlier session state.");
    expect(session.redo(), "The first redo must succeed.");
    expect(session.redo(), "The second redo must succeed.");
    expect(session.track(trackId)->clips.size() == 2, "Redo must restore both clips.");

    expect(session.undo(), "Undo before a new branch must succeed.");
    AudioClip third;
    third.buffer = first.buffer;
    session.addClip(trackId, third);
    expect(!session.canRedo(), "A new mutation must clear the redo branch.");
    expect(session.undo(), "Undo of the new branch must succeed.");
    expect(session.track(trackId)->clips.size() == 1, "The new branch must restore its previous state.");
    expect(session.redo(), "Redo of the new branch must succeed.");
    expect(session.track(trackId)->clips.size() == 2, "The new branch must be restorable.");

    expect(session.setTrackVolume(trackId, 0.5F), "A mixer change must be editable.");
    expect(session.undo(), "Undo of a mixer change must succeed.");
    expect(session.track(trackId)->volume == 1.0F, "Undo must restore the previous mixer value.");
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
        {"ClipEditing", testClipEditing},
        {"VolumePointMovement", testVolumePointMovement},
        {"UndoRedo", testUndoRedo},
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
