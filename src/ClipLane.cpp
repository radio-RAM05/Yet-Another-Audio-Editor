#include "ClipLane.h"

#include <QColor>
#include <QMouseEvent>
#include <QPainter>
#include <QPaintEvent>
#include <QPalette>
#include <QSizePolicy>

#include <algorithm>
#include <cmath>
#include <limits>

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
    dragMoved_ = false;
    waveformCache_.clear();
    update();
}

void ClipLane::setSelectedClipId(std::uint64_t clipId)
{
    selectedClipId_ = clipId;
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
    if (playheadFrame_ == frame) {
        return;
    }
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
            paintAudioClip(painter, clip, start);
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

const std::vector<yaee::AudioPeak>& ClipLane::waveformPeaks(const yaee::AudioClip& clip)
{
    if (!clip.waveform.empty()) {
        return clip.waveform;
    }

    const float* samples = clip.buffer.samples().data();
    CachedWaveform& cached = waveformCache_[clip.id];
    if (cached.samples != samples || cached.frameCount != clip.buffer.frameCount()
        || cached.channels != clip.buffer.channels()) {
        cached.samples = samples;
        cached.frameCount = clip.buffer.frameCount();
        cached.channels = clip.buffer.channels();
        cached.peaks = yaee::computeAudioPeaks(clip.buffer);
    }
    return cached.peaks;
}

void ClipLane::paintAudioClip(QPainter& painter, const yaee::AudioClip& clip, std::size_t start)
{
    const int startX = xForFrame(start);
    const int endX = xForFrame(start + yaee::audioClipLength(clip));
    const int clipWidth = std::max(1, endX - startX);
    QRect clipRect(startX, 6, clipWidth, height() - 12);
    const bool selected = clip.id == selectedClipId_;
    painter.fillRect(clipRect, selected ? QColor(0, 120, 215) : QColor(70, 130, 180));

    if (!clip.buffer.isEmpty() && clipRect.height() > 1) {
        const std::vector<yaee::AudioPeak>& peaks = waveformPeaks(clip);
        if (!peaks.empty()) {
            painter.setPen(QColor(230, 240, 255));
            const std::size_t clipLength = yaee::audioClipLength(clip);
            const std::size_t fullFrameCount = clip.buffer.frameCount();
            for (int x = startX; x < startX + clipWidth && x < width(); ++x) {
                if (x < 0) {
                    continue;
                }
                const double startRatio = static_cast<double>(x - startX) / clipWidth;
                const double endRatio = static_cast<double>(x + 1 - startX) / clipWidth;
                const std::size_t sourceStart = clip.sourceOffsetFrames
                    + static_cast<std::size_t>(startRatio * clipLength);
                const std::size_t sourceEnd = clip.sourceOffsetFrames
                    + static_cast<std::size_t>(std::ceil(endRatio * clipLength));
                const std::size_t boundedSourceStart = std::min(sourceStart, fullFrameCount - 1);
                const std::size_t boundedSourceEnd = std::max(boundedSourceStart + 1,
                    std::min(sourceEnd, fullFrameCount));
                std::size_t bucketStart = static_cast<std::size_t>(
                    static_cast<double>(boundedSourceStart) / fullFrameCount * peaks.size());
                std::size_t bucketEnd = static_cast<std::size_t>(std::ceil(
                    static_cast<double>(boundedSourceEnd) / fullFrameCount * peaks.size()));
                bucketStart = std::min(bucketStart, peaks.size() - 1);
                bucketEnd = std::max(bucketStart + 1, std::min(bucketEnd, peaks.size()));

                yaee::AudioPeak peak{std::numeric_limits<float>::max(), std::numeric_limits<float>::lowest()};
                for (std::size_t bucket = bucketStart; bucket < bucketEnd; ++bucket) {
                    peak.minimum = std::min(peak.minimum, peaks[bucket].minimum);
                    peak.maximum = std::max(peak.maximum, peaks[bucket].maximum);
                }
                const float first = std::clamp(peak.minimum * clip.gain, -1.0F, 1.0F);
                const float second = std::clamp(peak.maximum * clip.gain, -1.0F, 1.0F);
                const float minimum = std::min(first, second);
                const float maximum = std::max(first, second);

                const auto toY = [&clipRect](float value) {
                    return clipRect.y() + static_cast<int>((1.0F - (value + 1.0F) * 0.5F) * (clipRect.height() - 1));
                };
                painter.drawLine(x, toY(maximum), x, toY(minimum));
            }
        }
    }

    painter.setPen(QColor(160, 200, 240));
    painter.drawRect(clipRect);
    if (clipRect.width() > 40) {
        painter.setPen(QColor(255, 255, 255));
        painter.drawText(clipRect.adjusted(4, 0, -4, 0),
                         Qt::AlignLeft | Qt::AlignVCenter,
                         QString::fromStdString(clip.name));
    }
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
    dragMoved_ = false;
    dragOrigin_ = event->pos();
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
        dragMoved_ = dragMoved_ || event->pos() != dragOrigin_;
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
        const bool shouldMove = dragMoved_;
        dragging_ = false;
        dragMoved_ = false;
        const yaee::AudioClip* clip = findClip(draggedClipId_);
        if (clip != nullptr && shouldMove) {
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
        if (frame >= clip.startFrame && frame - clip.startFrame < yaee::audioClipLength(clip)) {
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
