#pragma once

#include "daw/Session.h"

#include <QtGlobal>
#include <QPoint>
#include <QRect>
#include <QStringList>
#include <QWidget>

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

class QPainter;
class QContextMenuEvent;
class QKeyEvent;
class QDragEnterEvent;
class QDragMoveEvent;
class QDropEvent;

class ClipLane : public QWidget
{
    Q_OBJECT

public:
    explicit ClipLane(QWidget* parent = nullptr);

    void setTrack(const yaee::Track* track);
    void setSelectedClipId(std::uint64_t clipId);
    void setDurationFrames(std::size_t frames);
    void setViewRange(std::size_t startFrame, std::size_t frames);
    void setSelection(std::size_t startFrame, std::size_t endFrame);
    void setFramesPerTick(double framesPerTick);
    void setPlayheadFrame(std::size_t frame);
    void setRecordingPreview(std::uint64_t trackId, std::size_t startFrame, std::size_t frameCount,
                             const std::vector<yaee::AudioPeak>* peaks, std::size_t peakBlockFrames);
    void clearRecordingPreview();

signals:
    void clipSelected(quint64 trackId, quint64 clipId);
    void clipMoved(quint64 trackId, quint64 clipId, quint64 startFrame);
    void playheadRequested(quint64 frame);
    void selectionChanged(quint64 trackId, quint64 clipId, quint64 startFrame, quint64 endFrame);
    void clipSplitRequested(quint64 trackId, quint64 clipId, quint64 frame);
    void clipDeleteRequested(quint64 trackId, quint64 clipId);
    void clipTrimmed(quint64 trackId, quint64 clipId, quint64 startFrame, quint64 lengthFrames);
    void clipVolumePointAdded(quint64 trackId, quint64 clipId, quint64 sourceFrame, float gain);
    void clipVolumePointChanged(quint64 trackId, quint64 clipId, quint64 pointIndex, quint64 sourceFrame, float gain);
    void filesDropped(const QStringList& paths, quint64 frame);
    void fileIdDropped(quint64 fileId, quint64 frame);

protected:
    void paintEvent(QPaintEvent* event) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragMoveEvent(QDragMoveEvent* event) override;
    void dropEvent(QDropEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

private:
    enum class EdgeDrag
    {
        None,
        Left,
        Right
    };

    std::size_t frameAt(int x) const;
    int xForFrame(std::size_t frame) const;
    QRect clipRectangle(const yaee::AudioClip& clip, std::size_t start) const;
    int envelopeY(const QRect& clipRect, float gain) const;
    bool envelopeLineAt(const yaee::AudioClip& clip, const QPoint& position) const;
    const std::vector<yaee::AudioPeak>& waveformPeaks(const yaee::AudioClip& clip,
                                                       std::size_t sourceStart, std::size_t sourceLength,
                                                       std::size_t& peakSourceStart, std::size_t& peakSourceLength);
    void paintAudioClip(QPainter& painter, const yaee::AudioClip& clip, std::size_t start);
    void paintVolumeEnvelope(QPainter& painter, const yaee::AudioClip& clip, const QRect& clipRect,
                             std::size_t displayStart, std::size_t sourceOffset, std::size_t length);
    void paintRecordingPreview(QPainter& painter);
    std::size_t volumePointAt(const yaee::AudioClip& clip, const QPoint& position) const;
    void updateVolumePointTooltip(const QPoint& position);
    std::uint64_t clipAt(std::size_t frame) const;
    const yaee::AudioClip* findClip(std::uint64_t clipId) const;

    const yaee::Track* track_ = nullptr;
    std::size_t viewStartFrame_ = 0;
    std::size_t durationFrames_ = 1;
    double framesPerTick_ = 1.0;
    std::size_t playheadFrame_ = 0;
    const std::vector<yaee::AudioPeak>* recordingPeaks_ = nullptr;
    std::size_t recordingStartFrame_ = 0;
    std::size_t recordingFrameCount_ = 0;
    std::size_t recordingPeakBlockFrames_ = 1;
    std::uint64_t selectedClipId_ = 0;
    std::uint64_t draggedClipId_ = 0;
    std::size_t dragOffsetFrames_ = 0;
    std::size_t dragStartFrame_ = 0;
    QPoint dragOrigin_;
    bool dragging_ = false;
    bool dragMoved_ = false;
    EdgeDrag edgeDrag_ = EdgeDrag::None;
    std::size_t trimStartFrame_ = 0;
    std::size_t trimLengthFrames_ = 0;
    bool volumeDragging_ = false;
    std::size_t volumePointIndex_ = 0;
    std::size_t dragVolumeFrame_ = 0;
    float dragVolumeGain_ = 1.0F;
    bool selecting_ = false;
    std::size_t selectionAnchorFrame_ = 0;
    std::size_t selectionStartFrame_ = 0;
    std::size_t selectionEndFrame_ = 0;

    struct CachedWaveform
    {
        const float* samples = nullptr;
        std::size_t frameCount = 0;
        std::uint16_t channels = 0;
        std::size_t sourceStart = 0;
        std::size_t sourceLength = 0;
        std::size_t bucketCount = 0;
        std::vector<yaee::AudioPeak> peaks;
    };
    std::unordered_map<std::uint64_t, CachedWaveform> waveformCache_;
};
