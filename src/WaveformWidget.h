#pragma once

#include "audio/AudioBuffer.h"

#include <QtGlobal>
#include <QPoint>
#include <QStringList>
#include <QWidget>

#include <cstddef>
#include <vector>

class QDragEnterEvent;
class QDragMoveEvent;
class QDropEvent;

class WaveformWidget : public QWidget
{
    Q_OBJECT

public:
    explicit WaveformWidget(QWidget* parent = nullptr);

    void setBuffer(const yaee::AudioBuffer* buffer);
    void setDisplayBuffer(const yaee::AudioBuffer* buffer);
    void setSelection(std::size_t start, std::size_t end);
    void setVolumeEnvelope(const std::vector<yaee::VolumePoint>& envelope);
    const std::vector<yaee::VolumePoint>& volumeEnvelope() const;
    void setPlayheadFrame(std::size_t frame);
    void setViewRange(std::size_t startFrame, std::size_t frames);

signals:
    void selectionChanged(quint64 start, quint64 end);
    void selectionCommitted(quint64 start, quint64 end);
    void volumeEnvelopeChanged();
    void zoomRequested(int delta, quint64 anchorFrame);
    void playheadRequested(quint64 frame);
    void filesDropped(const QStringList& paths);

protected:
    void paintEvent(QPaintEvent* event) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragMoveEvent(QDragMoveEvent* event) override;
    void dropEvent(QDropEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    std::size_t frameAt(int x) const;
    int xForFrame(std::size_t frame) const;
    int envelopeY(float gain) const;
    std::size_t volumePointAt(const QPoint& position) const;
    bool envelopeLineAt(const QPoint& position) const;
    void updateVolumeTooltip(const QPoint& position);
    const std::vector<yaee::AudioPeak>& ensurePeaksCache();

    const yaee::AudioBuffer* buffer_ = nullptr;
    std::size_t selectionStart_ = 0;
    std::size_t selectionEnd_ = 0;
    std::size_t dragAnchor_ = 0;
    bool dragging_ = false;
    std::vector<yaee::VolumePoint> volumeEnvelope_;
    std::size_t playheadFrame_ = 0;
    bool volumeDragging_ = false;
    std::size_t volumePointIndex_ = 0;
    std::size_t dragVolumeFrame_ = 0;
    float dragVolumeGain_ = 1.0F;
    QPoint dragOrigin_;
    std::size_t viewStartFrame_ = 0;
    std::size_t viewFrameCount_ = 0;
    std::vector<yaee::AudioPeak> peaksCache_;
    std::size_t peaksCacheStart_ = 0;
    std::size_t peaksCacheCount_ = 0;
    int peaksCacheWidth_ = 0;
};
