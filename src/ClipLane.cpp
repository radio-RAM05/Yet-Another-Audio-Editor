#include "ClipLane.h"

#include <QAction>
#include <QColor>
#include <QContextMenuEvent>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QKeyEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QMimeData>
#include <QPainter>
#include <QPaintEvent>
#include <QPalette>
#include <QSizePolicy>
#include <QString>
#include <QUrl>

#include <algorithm>
#include <cmath>
#include <limits>

namespace {
const char* fileIdMimeType = "application/x-yaee-file-id";
}

ClipLane::ClipLane(QWidget* parent)
    : QWidget(parent)
{
    setMinimumHeight(76);
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    QPalette darkPalette;
    darkPalette.setColor(QPalette::Base, QColor(24, 24, 24));
    darkPalette.setColor(QPalette::Text, QColor(230, 230, 230));
    darkPalette.setColor(QPalette::Highlight, QColor(0, 120, 215));
    setPalette(darkPalette);
    setAutoFillBackground(true);
    setAcceptDrops(true);
}

void ClipLane::dragEnterEvent(QDragEnterEvent* event)
{
    if (event->mimeData()->hasUrls() || event->mimeData()->hasFormat(QString::fromLatin1(fileIdMimeType))) {
        event->acceptProposedAction();
        return;
    }
    QWidget::dragEnterEvent(event);
}

void ClipLane::dragMoveEvent(QDragMoveEvent* event)
{
    if (event->mimeData()->hasUrls() || event->mimeData()->hasFormat(QString::fromLatin1(fileIdMimeType))) {
        event->acceptProposedAction();
        return;
    }
    QWidget::dragMoveEvent(event);
}

void ClipLane::dropEvent(QDropEvent* event)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    const std::size_t frame = frameAt(event->position().x());
#else
    const std::size_t frame = frameAt(event->pos().x());
#endif
    if (event->mimeData()->hasFormat(QString::fromLatin1(fileIdMimeType))) {
        const QByteArray ids = event->mimeData()->data(QString::fromLatin1(fileIdMimeType));
        const QList<QByteArray> parts = ids.split(';');
        if (!parts.isEmpty()) {
            bool ok = false;
            const qulonglong id = parts.first().toULongLong(&ok);
            if (ok && id != 0) {
                emit fileIdDropped(id, frame);
                event->acceptProposedAction();
                return;
            }
        }
    }
    if (event->mimeData()->hasUrls()) {
        QStringList paths;
        for (const QUrl& url : event->mimeData()->urls()) {
            if (url.isLocalFile()) {
                paths.push_back(url.toLocalFile());
            }
        }
        if (!paths.isEmpty()) {
            emit filesDropped(paths, frame);
            event->acceptProposedAction();
            return;
        }
    }
    QWidget::dropEvent(event);
}

void ClipLane::setTrack(const yaee::Track* track)
{
    const bool trackChanged = track_ != track;
    if (trackChanged) {
        waveformCache_.clear();
        selectionStartFrame_ = 0;
        selectionEndFrame_ = 0;
    }
    track_ = track;
    recordingPeaks_ = nullptr;
    recordingFrameCount_ = 0;
    selectedClipId_ = 0;
    dragging_ = false;
    dragMoved_ = false;
    edgeDrag_ = EdgeDrag::None;
    volumeDragging_ = false;
    selecting_ = false;
    draggedClipId_ = 0;
    update();
}

void ClipLane::setSelectedClipId(std::uint64_t clipId)
{
    selectedClipId_ = clipId;
    update();
}

void ClipLane::setDurationFrames(std::size_t frames)
{
    setViewRange(0, frames);
}

void ClipLane::setViewRange(std::size_t startFrame, std::size_t frames)
{
    viewStartFrame_ = startFrame;
    durationFrames_ = std::max<std::size_t>(1, frames);
    update();
}

void ClipLane::setSelection(std::size_t startFrame, std::size_t endFrame)
{
    selectionStartFrame_ = std::min(startFrame, endFrame);
    selectionEndFrame_ = std::max(startFrame, endFrame);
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

void ClipLane::setRecordingPreview(std::uint64_t trackId, std::size_t startFrame, std::size_t frameCount,
                                   const std::vector<yaee::AudioPeak>* peaks, std::size_t peakBlockFrames)
{
    const bool active = track_ != nullptr && track_->id == trackId && peaks != nullptr && frameCount > 0
        && peakBlockFrames > 0;
    recordingPeaks_ = active ? peaks : nullptr;
    recordingStartFrame_ = startFrame;
    recordingFrameCount_ = active ? frameCount : 0;
    recordingPeakBlockFrames_ = active ? peakBlockFrames : 1;
    update();
}

void ClipLane::clearRecordingPreview()
{
    recordingPeaks_ = nullptr;
    recordingFrameCount_ = 0;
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
        const std::size_t viewEnd = viewStartFrame_ + durationFrames_;
        for (const yaee::AudioClip& clip : track_->clips) {
            const std::size_t start = dragging_ && clip.id == draggedClipId_ ? dragStartFrame_ : clip.startFrame;
            const std::size_t length = yaee::audioClipLength(clip);
            if (start >= viewEnd || (start < viewStartFrame_ && length <= viewStartFrame_ - start)) {
                continue;
            }
            paintAudioClip(painter, clip, start);
        }
        if (recordingPeaks_ != nullptr) {
            paintRecordingPreview(painter);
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

    if (selectionEndFrame_ > selectionStartFrame_) {
        const int firstX = xForFrame(selectionStartFrame_);
        const int lastX = xForFrame(selectionEndFrame_);
        painter.fillRect(QRect(std::min(firstX, lastX), 0, std::max(1, std::abs(lastX - firstX)), height()),
                         QColor(255, 255, 255, 45));
    }

    const int playheadX = xForFrame(playheadFrame_);
    painter.setPen(QColor(240, 80, 80));
    painter.drawLine(playheadX, 0, playheadX, height());
}

const std::vector<yaee::AudioPeak>& ClipLane::waveformPeaks(const yaee::AudioClip& clip,
                                                             std::size_t sourceStart, std::size_t sourceLength,
                                                             std::size_t& peakSourceStart,
                                                             std::size_t& peakSourceLength)
{
    static const std::vector<yaee::AudioPeak> empty;
    if (sourceLength == 0 || clip.buffer.isEmpty()) {
        peakSourceStart = sourceStart;
        peakSourceLength = sourceLength;
        return empty;
    }

    const std::size_t fullFrameCount = clip.buffer.frameCount();
    const std::size_t widthBuckets = static_cast<std::size_t>(std::max(1, width())) * 2U;
    const std::size_t bucketCount = std::min(sourceLength,
        std::min<std::size_t>(16384, std::max<std::size_t>(64, widthBuckets)));
    if (!clip.waveform.empty() && bucketCount <= clip.waveform.size()) {
        peakSourceStart = 0;
        peakSourceLength = fullFrameCount;
        return clip.waveform;
    }

    peakSourceStart = sourceStart;
    peakSourceLength = sourceLength;
    const float* samples = clip.buffer.samples().data();
    CachedWaveform& cached = waveformCache_[clip.id];
    if (cached.samples != samples || cached.frameCount != fullFrameCount
        || cached.channels != clip.buffer.channels() || cached.sourceStart != sourceStart
        || cached.sourceLength != sourceLength || cached.bucketCount != bucketCount) {
        cached.samples = samples;
        cached.frameCount = fullFrameCount;
        cached.channels = clip.buffer.channels();
        cached.sourceStart = sourceStart;
        cached.sourceLength = sourceLength;
        cached.bucketCount = bucketCount;
        cached.peaks = yaee::computeAudioPeaks(clip.buffer, bucketCount, sourceStart, sourceLength);
    }
    return cached.peaks;
}

QRect ClipLane::clipRectangle(const yaee::AudioClip& clip, std::size_t start) const
{
    const int startX = xForFrame(start);
    const int endX = xForFrame(start + yaee::audioClipLength(clip));
    return QRect(startX, 6, std::max(1, endX - startX), height() - 12);
}

int ClipLane::envelopeY(const QRect& clipRect, float gain) const
{
    const float clamped = std::clamp(gain, 0.0F, 1.0F);
    return clipRect.bottom() - static_cast<int>(clamped * std::max(1, clipRect.height() - 1));
}

bool ClipLane::envelopeLineAt(const yaee::AudioClip& clip, const QPoint& position) const
{
    const QRect clipRect = clipRectangle(clip, clip.startFrame);
    if (position.x() < clipRect.left() || position.x() > clipRect.right()) {
        return false;
    }
    const std::size_t frame = frameAt(position.x());
    if (frame < clip.startFrame || frame - clip.startFrame >= yaee::audioClipLength(clip)) {
        return false;
    }
    const std::size_t sourceFrame = clip.sourceOffsetFrames + (frame - clip.startFrame);
    const float gain = yaee::volumeGainAt(clip.volumeEnvelope, sourceFrame, clip.gain);
    return std::abs(position.y() - envelopeY(clipRect, gain)) <= 5;
}

void ClipLane::paintAudioClip(QPainter& painter, const yaee::AudioClip& clip, std::size_t start)
{
    std::size_t displayStart = start;
    std::size_t displayLength = yaee::audioClipLength(clip);
    std::size_t sourceOffset = clip.sourceOffsetFrames;
    if (edgeDrag_ != EdgeDrag::None && clip.id == draggedClipId_) {
        displayStart = trimStartFrame_;
        displayLength = trimLengthFrames_;
        if (displayStart >= clip.startFrame) {
            sourceOffset += displayStart - clip.startFrame;
        } else {
            sourceOffset -= clip.startFrame - displayStart;
        }
    }

    const int startX = xForFrame(displayStart);
    const int endX = xForFrame(displayStart + displayLength);
    const int clipWidth = std::max(1, endX - startX);
    QRect clipRect(startX, 6, clipWidth, height() - 12);
    const bool selected = clip.id == selectedClipId_;
    painter.fillRect(clipRect, selected ? QColor(0, 120, 215) : QColor(70, 130, 180));

    if (!clip.buffer.isEmpty() && clipRect.height() > 1) {
        const std::size_t viewEnd = viewStartFrame_ + durationFrames_;
        const std::size_t displayEnd = displayStart + displayLength;
        const std::size_t visibleStart = std::max(displayStart, viewStartFrame_);
        const std::size_t visibleEnd = std::min(displayEnd, viewEnd);
        if (visibleStart < visibleEnd) {
            const std::size_t requestedSourceStart = sourceOffset + (visibleStart - displayStart);
            const std::size_t requestedSourceLength = visibleEnd - visibleStart;
            std::size_t peakSourceStart = 0;
            std::size_t peakSourceLength = 0;
            const std::vector<yaee::AudioPeak>& peaks = waveformPeaks(
                clip, requestedSourceStart, requestedSourceLength, peakSourceStart, peakSourceLength);
            if (!peaks.empty() && peakSourceLength > 0) {
                painter.setPen(QColor(230, 240, 255));
                const std::size_t fullFrameCount = clip.buffer.frameCount();
                const int firstX = std::max(0, startX);
                const int lastX = std::min(width(), startX + clipWidth);
                for (int x = firstX; x < lastX; ++x) {
                    const std::size_t frameStart = frameAt(x);
                    const std::size_t frameEnd = frameAt(x + 1);
                    if (frameEnd <= displayStart || frameStart >= displayEnd) {
                        continue;
                    }
                    const std::size_t relativeStart = std::min(displayLength,
                        frameStart > displayStart ? frameStart - displayStart : 0);
                    const std::size_t relativeEnd = std::min(displayLength,
                        frameEnd > displayStart ? frameEnd - displayStart : 0);
                    const std::size_t sourceStart = sourceOffset + relativeStart;
                    const std::size_t sourceEnd = sourceOffset + relativeEnd;
                    const std::size_t boundedSourceStart = std::min(sourceStart, fullFrameCount - 1);
                    const std::size_t boundedSourceEnd = std::max(boundedSourceStart + 1,
                        std::min(sourceEnd, fullFrameCount));
                    const std::size_t peakStart = boundedSourceStart >= peakSourceStart
                        ? boundedSourceStart - peakSourceStart
                        : 0;
                    const std::size_t peakEnd = boundedSourceEnd > peakSourceStart
                        ? boundedSourceEnd - peakSourceStart
                        : 0;
                    std::size_t bucketStart = static_cast<std::size_t>(
                        static_cast<double>(peakStart) / peakSourceLength * peaks.size());
                    std::size_t bucketEnd = static_cast<std::size_t>(std::ceil(
                        static_cast<double>(peakEnd) / peakSourceLength * peaks.size()));
                    bucketStart = std::min(bucketStart, peaks.size() - 1);
                    bucketEnd = std::max(bucketStart + 1, std::min(bucketEnd, peaks.size()));

                    yaee::AudioPeak peak{std::numeric_limits<float>::max(), std::numeric_limits<float>::lowest()};
                    for (std::size_t bucket = bucketStart; bucket < bucketEnd; ++bucket) {
                        peak.minimum = std::min(peak.minimum, peaks[bucket].minimum);
                        peak.maximum = std::max(peak.maximum, peaks[bucket].maximum);
                    }
                    const float gain = yaee::volumeGainAt(clip.volumeEnvelope, boundedSourceStart, clip.gain);
                    const float first = std::clamp(peak.minimum * gain, -1.0F, 1.0F);
                    const float second = std::clamp(peak.maximum * gain, -1.0F, 1.0F);
                    const float minimum = std::min(first, second);
                    const float maximum = std::max(first, second);

                    const auto toY = [&clipRect](float value) {
                        return clipRect.y() + static_cast<int>((1.0F - (value + 1.0F) * 0.5F)
                            * (clipRect.height() - 1));
                    };
                    painter.drawLine(x, toY(maximum), x, toY(minimum));
                }
            }
        }
    }

    paintVolumeEnvelope(painter, clip, clipRect, displayStart, sourceOffset, displayLength);
    painter.setPen(QColor(160, 200, 240));
    painter.drawRect(clipRect);
    if (clipRect.width() > 40) {
        painter.setPen(QColor(255, 255, 255));
        painter.drawText(clipRect.adjusted(4, 0, -4, 0),
                         Qt::AlignLeft | Qt::AlignVCenter,
                         QString::fromStdString(clip.name));
    }
}

void ClipLane::paintRecordingPreview(QPainter& painter)
{
    if (recordingPeaks_ == nullptr || recordingPeaks_->empty() || recordingFrameCount_ == 0
        || recordingPeakBlockFrames_ == 0) {
        return;
    }

    const std::size_t start = recordingStartFrame_;
    const std::size_t end = start + recordingFrameCount_;
    const int startX = xForFrame(start);
    const int endX = xForFrame(end);
    QRect clipRect(startX, 6, std::max(1, endX - startX), height() - 12);
    painter.fillRect(clipRect, QColor(70, 130, 180));

    const std::size_t viewEnd = viewStartFrame_ + durationFrames_;
    const std::size_t visibleStart = std::max(start, viewStartFrame_);
    const std::size_t visibleEnd = std::min(end, viewEnd);
    if (visibleStart < visibleEnd) {
        painter.setPen(QColor(230, 240, 255));
        const int firstX = std::max(0, startX);
        const int lastX = std::min(width(), startX + clipRect.width());
        for (int x = firstX; x < lastX; ++x) {
            const std::size_t timelineStart = frameAt(x);
            const std::size_t timelineEnd = frameAt(x + 1);
            if (timelineEnd <= start || timelineStart >= end) {
                continue;
            }
            const std::size_t relativeStart = timelineStart > start ? timelineStart - start : 0;
            const std::size_t relativeEnd = timelineEnd > start
                ? std::min(recordingFrameCount_, timelineEnd - start) : 0;
            const std::size_t blockStart = relativeStart / recordingPeakBlockFrames_;
            const std::size_t blockEnd = std::min(recordingPeaks_->size(),
                relativeEnd / recordingPeakBlockFrames_
                    + (relativeEnd % recordingPeakBlockFrames_ == 0 ? 0 : 1));
            if (blockStart >= blockEnd) {
                continue;
            }

            yaee::AudioPeak peak{std::numeric_limits<float>::max(), std::numeric_limits<float>::lowest()};
            for (std::size_t block = blockStart; block < blockEnd; ++block) {
                peak.minimum = std::min(peak.minimum, (*recordingPeaks_)[block].minimum);
                peak.maximum = std::max(peak.maximum, (*recordingPeaks_)[block].maximum);
            }
            const auto toY = [&clipRect](float value) {
                const float clamped = std::clamp(value, -1.0F, 1.0F);
                return clipRect.y() + static_cast<int>((1.0F - (clamped + 1.0F) * 0.5F)
                    * (clipRect.height() - 1));
            };
            painter.drawLine(x, toY(peak.maximum), x, toY(peak.minimum));
        }
    }

    painter.setPen(QColor(160, 200, 240));
    painter.drawRect(clipRect);
    if (clipRect.width() > 40) {
        painter.setPen(QColor(255, 255, 255));
        painter.drawText(clipRect.adjusted(4, 0, -4, 0), Qt::AlignLeft | Qt::AlignVCenter,
                         tr("Enregistrement"));
    }
}

void ClipLane::paintVolumeEnvelope(QPainter& painter, const yaee::AudioClip& clip, const QRect& clipRect,
                                   std::size_t displayStart, std::size_t sourceOffset, std::size_t length)
{
    if (length == 0 || clipRect.width() <= 0) {
        return;
    }
    const std::size_t sourceEnd = sourceOffset + length;
    std::vector<yaee::VolumePoint> previewEnvelope;
    const std::vector<yaee::VolumePoint>* envelope = &clip.volumeEnvelope;
    if (volumeDragging_ && clip.id == draggedClipId_ && volumePointIndex_ < clip.volumeEnvelope.size()) {
        previewEnvelope = clip.volumeEnvelope;
        previewEnvelope[volumePointIndex_].frame = dragVolumeFrame_;
        previewEnvelope[volumePointIndex_].gain = dragVolumeGain_;
        envelope = &previewEnvelope;
    }
    const auto gainAt = [&](std::size_t sourceFrame) {
        return yaee::volumeGainAt(*envelope, sourceFrame, clip.gain);
    };

    std::vector<yaee::VolumePoint> points;
    points.push_back(yaee::VolumePoint{0, gainAt(sourceOffset)});
    for (const yaee::VolumePoint& point : *envelope) {
        if (point.frame <= sourceOffset || point.frame >= sourceEnd) {
            continue;
        }
        points.push_back(yaee::VolumePoint{point.frame - sourceOffset, point.gain});
    }
    points.push_back(yaee::VolumePoint{length, gainAt(sourceEnd)});

    const auto xForRelative = [&](std::size_t frame) {
        return xForFrame(displayStart + frame);
    };
    painter.setPen(QPen(QColor(255, 200, 80), 2));
    for (std::size_t index = 1; index < points.size(); ++index) {
        painter.drawLine(xForRelative(points[index - 1].frame), envelopeY(clipRect, points[index - 1].gain),
                         xForRelative(points[index].frame), envelopeY(clipRect, points[index].gain));
    }
    painter.setPen(QPen(QColor(255, 220, 120), 1));
    painter.setBrush(QColor(255, 200, 80));
    for (const yaee::VolumePoint& point : points) {
        const int x = xForRelative(point.frame);
        const int y = envelopeY(clipRect, point.gain);
        painter.drawRect(x - 3, y - 3, 6, 6);
    }
    painter.setBrush(Qt::NoBrush);
}

std::size_t ClipLane::volumePointAt(const yaee::AudioClip& clip, const QPoint& position) const
{
    const std::size_t sourceOffset = clip.sourceOffsetFrames;
    const std::size_t sourceEnd = sourceOffset + yaee::audioClipLength(clip);
    const QRect clipRect = clipRectangle(clip, clip.startFrame);
    for (std::size_t index = 0; index < clip.volumeEnvelope.size(); ++index) {
        const yaee::VolumePoint& point = clip.volumeEnvelope[index];
        if (point.frame < sourceOffset || point.frame > sourceEnd) {
            continue;
        }
        const std::size_t absoluteFrame = clip.startFrame + point.frame - sourceOffset;
        if (absoluteFrame < viewStartFrame_ || absoluteFrame > viewStartFrame_ + durationFrames_) {
            continue;
        }
        const int x = xForFrame(absoluteFrame);
        const int y = envelopeY(clipRect, point.gain);
        if (std::abs(position.x() - x) <= 6 && std::abs(position.y() - y) <= 6) {
            return index;
        }
    }
    return std::numeric_limits<std::size_t>::max();
}

void ClipLane::updateVolumePointTooltip(const QPoint& position)
{
    if (track_ == nullptr || track_->type != yaee::TrackType::Audio) {
        setToolTip(QString());
        return;
    }

    const std::uint64_t clipId = volumeDragging_ ? draggedClipId_ : clipAt(frameAt(position.x()));
    const yaee::AudioClip* clip = findClip(clipId);
    if (clip == nullptr) {
        setToolTip(QString());
        return;
    }

    float gain = 0.0F;
    if (volumeDragging_) {
        if (volumePointIndex_ >= clip->volumeEnvelope.size()) {
            setToolTip(QString());
            return;
        }
        gain = dragVolumeGain_;
    } else {
        const std::size_t pointIndex = volumePointAt(*clip, position);
        if (pointIndex == std::numeric_limits<std::size_t>::max()) {
            setToolTip(QString());
            return;
        }
        gain = clip->volumeEnvelope[pointIndex].gain;
    }

    const QString level = gain <= 0.0F
        ? QStringLiteral("-∞")
        : QString::number(20.0 * std::log10(static_cast<double>(gain)), 'f', 1);
    setToolTip(tr("Niveau : %1 dB").arg(level));
}

void ClipLane::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton || track_ == nullptr || track_->type != yaee::TrackType::Audio) {
        QWidget::mousePressEvent(event);
        return;
    }

    setFocus();
    const std::size_t frame = frameAt(event->pos().x());
    const std::uint64_t clipId = clipAt(frame);
    selectedClipId_ = clipId;
    dragging_ = false;
    dragMoved_ = false;
    edgeDrag_ = EdgeDrag::None;
    volumeDragging_ = false;
    selecting_ = false;
    draggedClipId_ = 0;
    dragOrigin_ = event->pos();
    emit clipSelected(track_->id, clipId);

    if (clipId != 0 && (event->modifiers() & Qt::ShiftModifier)) {
        selecting_ = true;
        selectionAnchorFrame_ = frame;
        selectionStartFrame_ = frame;
        selectionEndFrame_ = frame;
        draggedClipId_ = clipId;
        emit selectionChanged(track_->id, clipId, frame, frame);
        update();
        event->accept();
        return;
    }

    if (clipId != 0) {
        const yaee::AudioClip* clip = findClip(clipId);
        const std::size_t pointIndex = volumePointAt(*clip, event->pos());
        if (pointIndex != std::numeric_limits<std::size_t>::max()) {
            volumeDragging_ = true;
            volumePointIndex_ = pointIndex;
            dragVolumeFrame_ = clip->volumeEnvelope[pointIndex].frame;
            dragVolumeGain_ = clip->volumeEnvelope[pointIndex].gain;
            draggedClipId_ = clipId;
            update();
            event->accept();
            return;
        }

        const int startX = xForFrame(clip->startFrame);
        const int endX = xForFrame(clip->startFrame + yaee::audioClipLength(*clip));
        const std::size_t viewEnd = viewStartFrame_ + durationFrames_;
        const std::size_t clipEnd = clip->startFrame + yaee::audioClipLength(*clip);
        const bool leftVisible = clip->startFrame >= viewStartFrame_ && clip->startFrame <= viewEnd;
        const bool rightVisible = clipEnd >= viewStartFrame_ && clipEnd <= viewEnd;
        const bool leftNear = leftVisible && std::abs(event->pos().x() - startX) <= 6;
        const bool rightNear = rightVisible && std::abs(event->pos().x() - endX) <= 6;
        if (leftNear || rightNear) {
            edgeDrag_ = leftNear ? EdgeDrag::Left : EdgeDrag::Right;
            trimStartFrame_ = clip->startFrame;
            trimLengthFrames_ = yaee::audioClipLength(*clip);
            draggedClipId_ = clipId;
            update();
            event->accept();
            return;
        }

        if (envelopeLineAt(*clip, event->pos())) {
            const std::size_t sourceFrame = clip->sourceOffsetFrames + (frame - clip->startFrame);
            const float gain = yaee::volumeGainAt(clip->volumeEnvelope, sourceFrame, clip->gain);
            emit clipVolumePointAdded(track_->id, clipId, sourceFrame, gain);
            update();
            event->accept();
            return;
        }

        dragOffsetFrames_ = frame > clip->startFrame ? frame - clip->startFrame : 0;
        dragStartFrame_ = clip->startFrame;
        draggedClipId_ = clipId;
        dragging_ = true;
    }
    update();
    event->accept();
}

void ClipLane::mouseMoveEvent(QMouseEvent* event)
{
    updateVolumePointTooltip(event->pos());
    if (selecting_) {
        const std::size_t currentFrame = frameAt(event->pos().x());
        selectionStartFrame_ = std::min(selectionAnchorFrame_, currentFrame);
        selectionEndFrame_ = std::max(selectionAnchorFrame_, currentFrame);
        emit selectionChanged(track_->id, draggedClipId_, selectionStartFrame_, selectionEndFrame_);
        update();
        event->accept();
        return;
    }

    if (dragging_ || edgeDrag_ != EdgeDrag::None || volumeDragging_) {
        dragMoved_ = dragMoved_ || event->pos() != dragOrigin_;
    }

    if (volumeDragging_) {
        const yaee::AudioClip* clip = findClip(draggedClipId_);
        if (clip != nullptr) {
            const QRect clipRect = clipRectangle(*clip, clip->startFrame);
            const float gain = static_cast<float>(clipRect.bottom() - event->pos().y())
                / std::max(1, clipRect.height() - 1);
            dragVolumeGain_ = std::clamp(gain, 0.0F, 1.0F);
            const std::size_t clipLength = yaee::audioClipLength(*clip);
            const std::size_t minimumFrame = clip->sourceOffsetFrames;
            const std::size_t maximumFrame = std::min(clip->buffer.frameCount(), minimumFrame + clipLength);
            const std::size_t currentFrame = frameAt(event->pos().x());
            const std::size_t relativeFrame = currentFrame > clip->startFrame
                ? std::min(currentFrame - clip->startFrame, clipLength) : 0;
            const std::size_t desiredFrame = std::min(maximumFrame, minimumFrame + relativeFrame);
            std::size_t lowerFrame = minimumFrame;
            std::size_t upperFrame = maximumFrame;
            const auto& envelope = clip->volumeEnvelope;
            if (volumePointIndex_ < envelope.size()) {
                if (volumePointIndex_ > 0) {
                    const std::size_t previousFrame = envelope[volumePointIndex_ - 1].frame;
                    lowerFrame = std::max(lowerFrame, previousFrame < maximumFrame ? previousFrame + 1 : previousFrame);
                }
                if (volumePointIndex_ + 1 < envelope.size()) {
                    const std::size_t nextFrame = envelope[volumePointIndex_ + 1].frame;
                    upperFrame = std::min(upperFrame, nextFrame == 0 ? 0 : nextFrame - 1);
                }
            }
            dragVolumeFrame_ = desiredFrame;
            if (lowerFrame <= upperFrame) {
                dragVolumeFrame_ = std::clamp(desiredFrame, lowerFrame, upperFrame);
            } else if (volumePointIndex_ < envelope.size()) {
                dragVolumeFrame_ = envelope[volumePointIndex_].frame;
            }
            updateVolumePointTooltip(event->pos());
            update();
            event->accept();
            return;
        }
    }

    if (edgeDrag_ != EdgeDrag::None) {
        const yaee::AudioClip* clip = findClip(draggedClipId_);
        if (clip != nullptr) {
            const std::size_t frame = frameAt(event->pos().x());
            const std::size_t originalStart = clip->startFrame;
            const std::size_t originalLength = yaee::audioClipLength(*clip);
            const std::size_t originalEnd = originalStart + originalLength;
            if (edgeDrag_ == EdgeDrag::Left) {
                const std::size_t minimumStart = clip->sourceOffsetFrames < originalStart
                    ? originalStart - clip->sourceOffsetFrames
                    : 0;
                const std::size_t maximumStart = originalEnd == 0 ? 0 : originalEnd - 1;
                const std::size_t newStart = std::max(minimumStart, std::min(frame, maximumStart));
                trimStartFrame_ = newStart;
                trimLengthFrames_ = originalEnd - newStart;
            } else {
                const std::size_t maximumLength = clip->sourceOffsetFrames <= clip->buffer.frameCount()
                    ? clip->buffer.frameCount() - clip->sourceOffsetFrames
                    : 1;
                const std::size_t desiredLength = frame > originalStart ? frame - originalStart : 1;
                trimStartFrame_ = originalStart;
                trimLengthFrames_ = std::max<std::size_t>(1, std::min(desiredLength, maximumLength));
            }
            update();
            event->accept();
            return;
        }
    }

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
    if (event->button() != Qt::LeftButton) {
        QWidget::mouseReleaseEvent(event);
        return;
    }

    if (selecting_) {
        const std::size_t currentFrame = frameAt(event->pos().x());
        selectionStartFrame_ = std::min(selectionAnchorFrame_, currentFrame);
        selectionEndFrame_ = std::max(selectionAnchorFrame_, currentFrame);
        selecting_ = false;
        emit selectionChanged(track_->id, draggedClipId_, selectionStartFrame_, selectionEndFrame_);
        update();
        event->accept();
        return;
    }

    if (volumeDragging_) {
        const bool shouldMove = dragMoved_;
        const yaee::AudioClip* clip = findClip(draggedClipId_);
        const std::size_t pointIndex = volumePointIndex_;
        const std::size_t sourceFrame = dragVolumeFrame_;
        const float gain = dragVolumeGain_;
        volumeDragging_ = false;
        dragMoved_ = false;
        if (clip != nullptr && shouldMove) {
            emit clipVolumePointChanged(track_->id, draggedClipId_, pointIndex, sourceFrame, gain);
        }
        update();
        event->accept();
        return;
    }

    if (edgeDrag_ != EdgeDrag::None) {
        const bool shouldMove = dragMoved_;
        const yaee::AudioClip* clip = findClip(draggedClipId_);
        const std::size_t startFrame = trimStartFrame_;
        const std::size_t lengthFrames = trimLengthFrames_;
        edgeDrag_ = EdgeDrag::None;
        dragMoved_ = false;
        if (clip != nullptr && shouldMove) {
            emit clipTrimmed(track_->id, draggedClipId_, startFrame, lengthFrames);
        }
        update();
        event->accept();
        return;
    }

    if (dragging_) {
        const bool shouldMove = dragMoved_;
        const std::size_t releaseFrame = frameAt(event->pos().x());
        dragging_ = false;
        dragMoved_ = false;
        const yaee::AudioClip* clip = findClip(draggedClipId_);
        if (clip != nullptr && shouldMove) {
            emit clipMoved(track_->id, draggedClipId_, dragStartFrame_);
        } else if (clip != nullptr) {
            emit playheadRequested(releaseFrame);
        }
        update();
        event->accept();
        return;
    }
    QWidget::mouseReleaseEvent(event);
}

void ClipLane::mouseDoubleClickEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton && track_ != nullptr && track_->type == yaee::TrackType::Audio) {
        const std::size_t frame = frameAt(event->pos().x());
        const std::uint64_t clipId = clipAt(frame);
        if (clipId != 0) {
            const yaee::AudioClip* clip = findClip(clipId);
            if (clip == nullptr || !envelopeLineAt(*clip, event->pos())) {
                QWidget::mouseDoubleClickEvent(event);
                return;
            }
            const QRect clipRect = clipRectangle(*clip, clip->startFrame);
            const float gain = static_cast<float>(clipRect.bottom() - event->pos().y())
                / std::max(1, clipRect.height() - 1);
            const std::size_t sourceFrame = clip->sourceOffsetFrames + (frame - clip->startFrame);
            selectedClipId_ = clipId;
            emit clipSelected(track_->id, clipId);
            emit clipVolumePointAdded(track_->id, clipId, sourceFrame, std::clamp(gain, 0.0F, 1.0F));
            update();
            event->accept();
            return;
        }
    }
    QWidget::mouseDoubleClickEvent(event);
}

void ClipLane::contextMenuEvent(QContextMenuEvent* event)
{
    if (track_ != nullptr && track_->type == yaee::TrackType::Audio) {
        const std::size_t frame = frameAt(event->pos().x());
        const std::uint64_t clipId = clipAt(frame);
        if (clipId != 0) {
            selectedClipId_ = clipId;
            emit clipSelected(track_->id, clipId);
            QMenu menu(this);
            QAction* splitAction = menu.addAction(tr("Diviser le clip ici"));
            QAction* deleteAction = menu.addAction(tr("Supprimer le clip"));
            QAction* chosen = menu.exec(event->globalPos());
            if (chosen == splitAction) {
                emit clipSplitRequested(track_->id, clipId, frame);
            } else if (chosen == deleteAction) {
                emit clipDeleteRequested(track_->id, clipId);
            }
            event->accept();
            return;
        }
    }
    QWidget::contextMenuEvent(event);
}

void ClipLane::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Delete && selectedClipId_ != 0) {
        emit clipDeleteRequested(track_->id, selectedClipId_);
        event->accept();
        return;
    }
    if (event->key() == Qt::Key_S && selectedClipId_ != 0) {
        const yaee::AudioClip* clip = findClip(selectedClipId_);
        if (clip != nullptr && playheadFrame_ > clip->startFrame
            && playheadFrame_ - clip->startFrame < yaee::audioClipLength(*clip)) {
            emit clipSplitRequested(track_->id, selectedClipId_, playheadFrame_);
            event->accept();
            return;
        }
    }
    QWidget::keyPressEvent(event);
}

std::size_t ClipLane::frameAt(int x) const
{
    if (width() <= 0) {
        return viewStartFrame_;
    }
    const double ratio = std::clamp(static_cast<double>(x) / width(), 0.0, 1.0);
    const std::size_t offset = std::min(durationFrames_, static_cast<std::size_t>(ratio * durationFrames_));
    return viewStartFrame_ + offset;
}

int ClipLane::xForFrame(std::size_t frame) const
{
    if (width() <= 1) {
        return 0;
    }
    if (frame <= viewStartFrame_) {
        return 0;
    }
    if (frame >= viewStartFrame_ + durationFrames_) {
        return width() - 1;
    }
    const double ratio = static_cast<double>(frame - viewStartFrame_) / durationFrames_;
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
