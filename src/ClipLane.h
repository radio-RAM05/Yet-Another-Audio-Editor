#pragma once

#include "daw/Session.h"

#include <QtGlobal>
#include <QPoint>
#include <QWidget>

#include <cstddef>
#include <cstdint>

class QPainter;

class ClipLane : public QWidget
{
    Q_OBJECT

public:
    explicit ClipLane(QWidget* parent = nullptr);

    void setTrack(const yaee::Track* track);
    void setSelectedClipId(std::uint64_t clipId);
    void setDurationFrames(std::size_t frames);
    void setFramesPerTick(double framesPerTick);
    void setPlayheadFrame(std::size_t frame);

signals:
    void clipSelected(quint64 trackId, quint64 clipId);
    void clipMoved(quint64 trackId, quint64 clipId, quint64 startFrame);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

private:
    std::size_t frameAt(int x) const;
    int xForFrame(std::size_t frame) const;
    void paintAudioClip(QPainter& painter, const yaee::AudioClip& clip, std::size_t start);
    std::uint64_t clipAt(std::size_t frame) const;
    const yaee::AudioClip* findClip(std::uint64_t clipId) const;

    const yaee::Track* track_ = nullptr;
    std::size_t durationFrames_ = 1;
    double framesPerTick_ = 1.0;
    std::size_t playheadFrame_ = 0;
    std::uint64_t selectedClipId_ = 0;
    std::uint64_t draggedClipId_ = 0;
    std::size_t dragOffsetFrames_ = 0;
    std::size_t dragStartFrame_ = 0;
    QPoint dragOrigin_;
    bool dragging_ = false;
    bool dragMoved_ = false;
};
