#pragma once

#include "daw/Session.h"
#include "audio/Limiter.h"
#include "audio/HardLimiter.h"
#include "audio/Compressor.h"
#include "audio/GraphicEq.h"

#include <QMainWindow>
#include <QPoint>
#include <QString>
#include <QStringList>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

class ClipLane;
class FileListWidget;
class MainWindow;
class QAction;
class QCheckBox;
class QLabel;
class QListWidget;
class QPushButton;
class QStackedWidget;
class QTabWidget;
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
    std::shared_ptr<yaee::AudioBuffer> mixBuffer;
    std::vector<yaee::AudioPeak> waveform;
    std::string error;
    bool loaded = false;
};

struct LoadedAudioFile
{
    std::uint64_t id = 0;
    QString name;
    yaee::AudioBuffer buffer;
    std::shared_ptr<yaee::AudioBuffer> mixBuffer;
    std::vector<yaee::AudioPeak> waveform;
    std::vector<yaee::VolumePoint> volumeEnvelope;
};

class DawWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit DawWindow(QWidget* parent = nullptr);
    ~DawWindow() override;

private:
    void importAudio();
    void closeCurrentFile();
    void addAudioTrack();
    void addMidiTrack();
    void removeTrack(std::uint64_t trackId);
    void toggleViewMode();
    bool applySingleTrackView();
    void openSettings();
    void openLimiter();
    void applyLimiterPreset(float limitDb, float boostDb);
    void disableLimiter();
    void updateMonopisteVst();
    void splitSelectedClip();
    void deleteSelectedClip();
    void undo();
    void redo();
    void updateUndoActions();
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
    void updateRecordingPreview();
    void clearRecordingPreview();
    void stopPlayback();
    void advancePlayhead();
    void refreshPlayhead();
    void updateTimelineView();
    std::size_t currentViewDuration() const;
    void zoomTimeline(int delta, std::uint64_t anchorFrame);
    void requestPlayhead(std::size_t frame);
    void updateTimeCounter();
    void updateVuMeter();
    std::uint64_t trackIdAtGlobalPosition(const QPoint& position) const;
    std::size_t durationFrames() const;
    double framesPerTick() const;
    QWidget* createSidePanel();
    void refreshFileList();
    void refreshActivePluginsList();
    void onFileSelectionChanged();
    void onSingleTrackContentChanged();
    void onSingleTrackFileOpened(const QString& filePath);
    bool addFileToMix(std::size_t fileIndex, std::uint64_t trackId, std::size_t frame);
    std::size_t addImportedFileToLibrary(AudioImportResult& result);
    void importFilesToLibrary(const QStringList& paths);
    void importFilesToTrack(const QStringList& paths, std::uint64_t trackId, std::size_t frame);
    void importFilesToTrackInternal(const QStringList& paths, std::uint64_t trackId, std::size_t frame);
    void importFileToSingleTrack(const QString& path);
    void loadFilesAsync(const QStringList& paths, std::uint32_t targetSampleRate,
                        std::function<void(std::vector<AudioImportResult>)> callback);
    void loadOneFileAsync(const QString& path, std::uint32_t targetSampleRate,
                          std::function<void(AudioImportResult)> callback);
    void resampleBufferAsync(const yaee::AudioBuffer& buffer, std::uint32_t targetSampleRate,
                             std::function<void(yaee::AudioBuffer)> callback);
    void onFileIdDropped(quint64 fileId, std::uint64_t trackId, std::size_t frame);
    void openCompressorDialog();
    void openEqualizerDialog();
    void openVstDialog();

    yaee::Session session_;
    QStackedWidget* viewStack_ = nullptr;
    QWidget* multiTrackView_ = nullptr;
    MainWindow* singleTrackView_ = nullptr;
    QAction* viewModeAction_ = nullptr;
    TimelineRuler* ruler_ = nullptr;
    VuMeterWidget* vuMeter_ = nullptr;
    QTimer* meterTimer_ = nullptr;
    QVBoxLayout* tracksLayout_ = nullptr;
    std::vector<ClipLane*> lanes_;
    QAction* importAction_ = nullptr;
    QAction* closeFileAction_ = nullptr;
    QAction* saveClipAction_ = nullptr;
    QAction* saveMixAction_ = nullptr;
    QAction* saveSelectionAction_ = nullptr;
    QAction* limiterAction_ = nullptr;
    QAction* splitClipAction_ = nullptr;
    QAction* deleteClipAction_ = nullptr;
    QAction* undoAction_ = nullptr;
    QAction* redoAction_ = nullptr;
    QAction* playAction_ = nullptr;
    QAction* stopAction_ = nullptr;
    QAction* recordAction_ = nullptr;
    QAction* settingsAction_ = nullptr;
    QAction* quitAction_ = nullptr;
    bool importInProgress_ = false;
    QTimer* playTimer_ = nullptr;
    QPushButton* playButton_ = nullptr;
    QPushButton* recordButton_ = nullptr;
    yaee::RecordEngine* recordEngine_ = nullptr;
    yaee::PlaybackEngine* playbackEngine_ = nullptr;
    std::shared_ptr<yaee::Vst3Host> vst3Host_;
    yaee::LimiterSettings limiterSettings_;
    bool limiterEnabled_ = false;
    yaee::HardLimiterSettings monopisteLimiterSettings_;
    bool monopisteLimiterEnabled_ = false;
    bool monopisteVstActive_ = false;
    bool recording_ = false;
    std::size_t recordingStartFrame_ = 0;
    std::vector<yaee::AudioPeak> recordingPeaks_;
    std::size_t recordingPreviewFrames_ = 0;
    std::size_t recordingPeakBlockFrames_ = 256;
    std::uint16_t recordingChannels_ = 0;
    std::uint64_t recordingTrackId_ = 0;
    QCheckBox* loopCheckBox_ = nullptr;
    QLabel* timeCounter_ = nullptr;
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
    QTabWidget* sideTabs_ = nullptr;
    FileListWidget* fileList_ = nullptr;
    QListWidget* activePluginsList_ = nullptr;
    std::vector<LoadedAudioFile> loadedFiles_;
    int currentFileIndex_ = -1;
    std::uint64_t nextFileId_ = 1;
    bool loadingFile_ = false;
    yaee::CompressorSettings compressorSettings_;
    bool compressorEnabled_ = false;
    yaee::GraphicEq graphicEq_;
    bool equalizerEnabled_ = false;
    double monopistePlaybackRate_ = 1.0;
};
