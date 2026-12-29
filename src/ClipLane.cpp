#include "ClipLane.h"

#include <QColor>
#include <QMouseEvent>
#include <QPainter>
#include <QPaintEvent>
#include <QPalette>
#include <QSizePolicy>

#include <algorithm>
#include <cmath>

ClipLane::ClipLane(QWidget* parent)
    : QWidget(parent)
{
    setMinimumHeight(76);
    setMouseTracking(true);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    QPalette darkPalette;
    darkPalette.setColor(QPalette::Base, QColor(24, 24, 24));
    darkPalette.setColor(QPalette::Text, QColor(230, 230, 230));
    darkPalette.setColor(QPalette::Highlight, QColor(0, 120, 215));
    setPalette(darkPalette);
    setAutoFillBackground(true);
}

void ClipLane::setTrack(const yaee::Track* track)
{
    track_ = track;
    selectedClipId_ = 0;
    dragging_ = false;
    update();
}

void ClipLane::setDurationFrames(std::size_t frames)
{
    durationFrames_ = std::max<std::size_t>(1, frames);
    update();
}

void ClipLane::setFramesPerTick(double framesPerTick)
{
    framesPerTick_ = framesPerTick > 0.0 ? framesPerTick : 1.0;
    update();
}

void ClipLane::setPlayheadFrame(std::size_t frame)
{
    playheadFrame_ = frame;
    update();
}

void ClipLane::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);

    QPainter painter(this);
    painter.fillRect(rect(), palette().color(QPalette::Base));
    if (track_ == nullptr || width() <= 0 || height() <= 0) {
        return;
    }

    if (track_->type == yaee::TrackType::Audio) {
        for (const yaee::AudioClip& clip : track_->clips) {
            const std::size_t start = dragging_ && clip.id == draggedClipId_ ? dragStartFrame_ : clip.startFrame;
            const int startX = xForFrame(start);
            const int endX = xForFrame(start + clip.buffer.frameCount());
            QRect clipRect(startX, 6, std::max(1, endX - startX), height() - 12);
            const QColor color = clip.id == selectedClipId_ ? QColor(0, 120, 215) : QColor(70, 130, 180);
            painter.fillRect(clipRect, color);
            painter.setPen(QColor(160, 200, 240));
            painter.drawRect(clipRect);
            if (clipRect.width() > 40) {
                painter.drawText(clipRect.adjusted(4, 0, -4, 0),
                                 Qt::AlignLeft | Qt::AlignVCenter,
                                 QString::fromStdString(clip.name));
            }
        }
    } else {
        for (const yaee::MidiNote& note : track_->notes) {
            const std::size_t startFrame = static_cast<std::size_t>(note.startTick * framesPerTick_);
            const std::size_t endFrame = static_cast<std::size_t>((note.startTick + note.durationTicks) * framesPerTick_);
            const int startX = xForFrame(startFrame);
            const int endX = xForFrame(endFrame);
            const int y = height() - 1 - static_cast<int>((note.pitch / 127.0) * (height() - 1));
            const QRect noteRect(startX, y - 2, std::max(2, endX - startX), 4);
            painter.fillRect(noteRect, QColor(180, 120, 220));
        }
    }

    const int playheadX = xForFrame(playheadFrame_);
    painter.setPen(QColor(240, 80, 80));
    painter.drawLine(playheadX, 0, playheadX, height());
}

void ClipLane::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton || track_ == nullptr || track_->type != yaee::TrackType::Audio) {
        QWidget::mousePressEvent(event);
        return;
    }

    const std::size_t frame = frameAt(event->pos().x());
    const std::uint64_t clipId = clipAt(frame);
    selectedClipId_ = clipId;
    dragging_ = false;
    if (clipId != 0) {
        const yaee::AudioClip* clip = findClip(clipId);
        dragOffsetFrames_ = frame > clip->startFrame ? frame - clip->startFrame : 0;
        dragStartFrame_ = clip->startFrame;
        draggedClipId_ = clipId;
        dragging_ = true;
    }
    emit clipSelected(track_->id, clipId);
    update();
    event->accept();
}

void ClipLane::mouseMoveEvent(QMouseEvent* event)
{
    if (dragging_) {
        const std::size_t frame = frameAt(event->pos().x());
        dragStartFrame_ = frame > dragOffsetFrames_ ? frame - dragOffsetFrames_ : 0;
        update();
        event->accept();
        return;
    }
    QWidget::mouseMoveEvent(event);
}

void ClipLane::mouseReleaseEvent(QMouseEvent* event)
{
    if (dragging_ && event->button() == Qt::LeftButton) {
        dragging_ = false;
        const yaee::AudioClip* clip = findClip(draggedClipId_);
        if (clip != nullptr && dragStartFrame_ != clip->startFrame) {
            emit clipMoved(track_->id, draggedClipId_, dragStartFrame_);
        }
        update();
        event->accept();
        return;
    }
    QWidget::mouseReleaseEvent(event);
}

std::size_t ClipLane::frameAt(int x) const
{
    if (width() <= 0) {
        return 0;
    }
    const double ratio = std::clamp(static_cast<double>(x) / width(), 0.0, 1.0);
    return std::min(durationFrames_, static_cast<std::size_t>(ratio * durationFrames_));
}

int ClipLane::xForFrame(std::size_t frame) const
{
    if (width() <= 1) {
        return 0;
    }
    const double ratio = std::clamp(static_cast<double>(frame) / durationFrames_, 0.0, 1.0);
    return static_cast<int>(std::lround(ratio * (width() - 1)));
}

std::uint64_t ClipLane::clipAt(std::size_t frame) const
{
    if (track_ == nullptr || track_->type != yaee::TrackType::Audio) {
        return 0;
    }
    for (const yaee::AudioClip& clip : track_->clips) {
        if (frame >= clip.startFrame && frame < clip.startFrame + clip.buffer.frameCount()) {
            return clip.id;
        }
    }
    return 0;
}

const yaee::AudioClip* ClipLane::findClip(std::uint64_t clipId) const
{
    if (track_ == nullptr) {
        return nullptr;
    }
    for (const yaee::AudioClip& clip : track_->clips) {
        if (clip.id == clipId) {
            return &clip;
        }
    }
    return nullptr;
}
