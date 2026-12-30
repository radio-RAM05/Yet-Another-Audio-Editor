#pragma once

#include "daw/Session.h"

#include <QMainWindow>
#include <QPoint>
#include <QString>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

class ClipLane;
class QAction;
class QCheckBox;
class QPushButton;
class QSpinBox;
class QTimer;
class QVBoxLayout;

namespace yaee {
class RecordEngine;
class PlaybackEngine;
class Vst3Host;
}
class TimelineRuler;
class VuMeterWidget;

template <typename T>
class QFutureWatcher;

struct AudioImportResult
{
    std::string name;
    std::shared_ptr<yaee::AudioBuffer> buffer;
    std::vector<yaee::AudioPeak> waveform;
    std::string error;
    bool loaded = false;
};

class DawWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit DawWindow(QWidget* parent = nullptr);
    ~DawWindow() override;

private:
    void importAudio();
    void addAudioTrack();
    void addMidiTrack();
    void removeTrack(std::uint64_t trackId);
    void openLegacyEditor();
    void openSettings();
    void loadSettings();
    void initializeAudioDevices();
    void rebuildTracks();
    void refreshClipLanes();
    void updateSelection(std::uint64_t trackId, std::uint64_t clipId, std::size_t startFrame,
                         std::size_t endFrame);
    void updateSaveActions();
    void saveClip();
    void saveMix();
    void saveSelection();
    void saveAudio(yaee::AudioBuffer buffer, const QString& suggestedName);
    yaee::AudioBuffer renderClip(const yaee::AudioClip& clip) const;
    yaee::AudioBuffer renderMix(std::size_t startFrame, std::size_t endFrame) const;
    void togglePlay();
    void toggleRecording();
    void stopPlayback();
    void advancePlayhead();
    void refreshPlayhead();
    void updateTimelineView();
    std::size_t currentViewDuration() const;
    void zoomTimeline(int delta, std::uint64_t anchorFrame);
    void requestPlayhead(std::size_t frame);
    void updateVuMeter();
    std::uint64_t trackIdAtGlobalPosition(const QPoint& position) const;
    std::size_t durationFrames() const;
    double framesPerTick() const;

    yaee::Session session_;
    TimelineRuler* ruler_ = nullptr;
    VuMeterWidget* vuMeter_ = nullptr;
    QTimer* meterTimer_ = nullptr;
    QVBoxLayout* tracksLayout_ = nullptr;
    std::vector<ClipLane*> lanes_;
    QAction* importAction_ = nullptr;
    QAction* saveClipAction_ = nullptr;
    QAction* saveMixAction_ = nullptr;
    QAction* saveSelectionAction_ = nullptr;
    QAction* playAction_ = nullptr;
    QAction* stopAction_ = nullptr;
    QAction* recordAction_ = nullptr;
    QAction* settingsAction_ = nullptr;
    QAction* quitAction_ = nullptr;
    QFutureWatcher<AudioImportResult>* importWatcher_ = nullptr;
    QTimer* playTimer_ = nullptr;
    QPushButton* playButton_ = nullptr;
    QPushButton* recordButton_ = nullptr;
    yaee::RecordEngine* recordEngine_ = nullptr;
    yaee::PlaybackEngine* playbackEngine_ = nullptr;
    std::shared_ptr<yaee::Vst3Host> vst3Host_;
    bool recording_ = false;
    std::size_t recordingStartFrame_ = 0;
    QCheckBox* loopCheckBox_ = nullptr;
    QSpinBox* numeratorSpinBox_ = nullptr;
    QSpinBox* denominatorSpinBox_ = nullptr;
    int inputDeviceIndex_ = -1;
    int outputDeviceIndex_ = -1;
    std::size_t playheadFrame_ = 0;
    double timelineZoom_ = 1.0;
    std::size_t viewStartFrame_ = 0;
    bool playing_ = false;
    std::uint64_t selectedTrackId_ = 0;
    std::uint64_t selectedClipId_ = 0;
    bool hasSelection_ = false;
    std::size_t selectionStartFrame_ = 0;
    std::size_t selectionEndFrame_ = 0;
};
