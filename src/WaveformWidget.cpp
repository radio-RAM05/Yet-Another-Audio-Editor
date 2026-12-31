#include "WaveformWidget.h"

#include <QMouseEvent>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QPainter>
#include <QPaintEvent>
#include <QPalette>
#include <QResizeEvent>
#include <QSizePolicy>
#include <QString>
#include <QWheelEvent>
#include <QUrl>

#include <algorithm>
#include <cmath>
#include <limits>

WaveformWidget::WaveformWidget(QWidget* parent)
    : QWidget(parent)
{
    setMinimumHeight(220);
    setMouseTracking(true);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setAcceptDrops(true);
}

void WaveformWidget::dragEnterEvent(QDragEnterEvent* event)
{
    if (event->mimeData()->hasUrls()) {
        event->acceptProposedAction();
        return;
    }
    QWidget::dragEnterEvent(event);
}

void WaveformWidget::dragMoveEvent(QDragMoveEvent* event)
{
    if (event->mimeData()->hasUrls()) {
        event->acceptProposedAction();
        return;
    }
    QWidget::dragMoveEvent(event);
}

void WaveformWidget::dropEvent(QDropEvent* event)
{
    if (event->mimeData()->hasUrls()) {
        QStringList paths;
        for (const QUrl& url : event->mimeData()->urls()) {
            if (url.isLocalFile()) {
                paths.push_back(url.toLocalFile());
            }
        }
        if (!paths.isEmpty()) {
            emit filesDropped(paths);
            event->acceptProposedAction();
            return;
        }
    }
    QWidget::dropEvent(event);
}

void WaveformWidget::setBuffer(const yaee::AudioBuffer* buffer)
{
    buffer_ = buffer;
    selectionStart_ = 0;
    selectionEnd_ = 0;
    dragging_ = false;
    volumeDragging_ = false;
    viewStartFrame_ = 0;
    viewFrameCount_ = buffer != nullptr ? buffer->frameCount() : 0;
    peaksCache_.clear();
    peaksCacheStart_ = 0;
    peaksCacheCount_ = 0;
    peaksCacheWidth_ = 0;
    update();
}

void WaveformWidget::setDisplayBuffer(const yaee::AudioBuffer* buffer)
{
    buffer_ = buffer;
    if (buffer_ == nullptr) {
        selectionStart_ = 0;
        selectionEnd_ = 0;
        viewStartFrame_ = 0;
        viewFrameCount_ = 0;
    } else {
        const std::size_t frames = buffer_->frameCount();
        selectionStart_ = std::min(selectionStart_, frames);
        selectionEnd_ = std::min(selectionEnd_, frames);
        if (viewFrameCount_ == 0 || viewFrameCount_ > frames) {
            viewFrameCount_ = frames;
        }
        viewStartFrame_ = std::min(viewStartFrame_, frames - viewFrameCount_);
    }
    peaksCache_.clear();
    peaksCacheStart_ = 0;
    peaksCacheCount_ = 0;
    peaksCacheWidth_ = 0;
    update();
}

void WaveformWidget::setSelection(std::size_t start, std::size_t end)
{
    if (buffer_ != nullptr) {
        start = std::min(start, buffer_->frameCount());
        end = std::min(end, buffer_->frameCount());
    }
    if (start > end) {
        std::swap(start, end);
    }
    selectionStart_ = start;
    selectionEnd_ = end;
    update();
}

void WaveformWidget::setVolumeEnvelope(const std::vector<yaee::VolumePoint>& envelope)
{
    volumeEnvelope_ = envelope;
    update();
}

const std::vector<yaee::VolumePoint>& WaveformWidget::volumeEnvelope() const
{
    return volumeEnvelope_;
}

void WaveformWidget::setPlayheadFrame(std::size_t frame)
{
    if (playheadFrame_ == frame) {
        return;
    }
    playheadFrame_ = frame;
    update();
}

void WaveformWidget::setViewRange(std::size_t startFrame, std::size_t frames)
{
    if (buffer_ == nullptr || buffer_->isEmpty()) {
        viewStartFrame_ = 0;
        viewFrameCount_ = 0;
        peaksCache_.clear();
        update();
        return;
    }
    const std::size_t total = buffer_->frameCount();
    const std::size_t newCount = frames == 0 ? total : std::min(frames, total);
    const std::size_t newStart = newCount >= total ? 0 : std::min(startFrame, total - newCount);
    if (newStart == viewStartFrame_ && newCount == viewFrameCount_) {
        return;
    }
    viewStartFrame_ = newStart;
    viewFrameCount_ = newCount;
    peaksCache_.clear();
    update();
}

void WaveformWidget::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    if (event->size().width() != event->oldSize().width()) {
        peaksCache_.clear();
    }
}

int WaveformWidget::envelopeY(float gain) const
{
    const float clamped = std::clamp(gain, 0.0F, 1.0F);
    return height() - 1 - static_cast<int>(clamped * std::max(1, height() - 1));
}

std::size_t WaveformWidget::volumePointAt(const QPoint& position) const
{
    for (std::size_t index = 0; index < volumeEnvelope_.size(); ++index) {
        const yaee::VolumePoint& point = volumeEnvelope_[index];
        const int x = xForFrame(point.frame);
        const int y = envelopeY(point.gain);
        if (std::abs(position.x() - x) <= 6 && std::abs(position.y() - y) <= 6) {
            return index;
        }
    }
    return std::numeric_limits<std::size_t>::max();
}

bool WaveformWidget::envelopeLineAt(const QPoint& position) const
{
    if (buffer_ == nullptr || buffer_->isEmpty() || volumeEnvelope_.empty()) {
        return false;
    }
    const std::size_t frame = frameAt(position.x());
    if (frame >= buffer_->frameCount()) {
        return false;
    }
    const float gain = yaee::volumeGainAt(volumeEnvelope_, frame, 1.0F);
    return std::abs(position.y() - envelopeY(gain)) <= 5;
}

void WaveformWidget::updateVolumeTooltip(const QPoint& position)
{
    float gain = 0.0F;
    if (volumeDragging_) {
        gain = dragVolumeGain_;
    } else {
        const std::size_t index = volumePointAt(position);
        if (index == std::numeric_limits<std::size_t>::max()) {
            setToolTip(QString());
            return;
        }
        gain = volumeEnvelope_[index].gain;
    }
    const QString level = gain <= 0.0F
        ? QStringLiteral("-∞")
        : QString::number(20.0 * std::log10(static_cast<double>(gain)), 'f', 1);
    setToolTip(tr("Niveau : %1 dB").arg(level));
}

const std::vector<yaee::AudioPeak>& WaveformWidget::ensurePeaksCache()
{
    const int w = std::max(1, width());
    if (buffer_ == nullptr || buffer_->isEmpty() || w <= 0) {
        peaksCache_.clear();
        return peaksCache_;
    }
    const std::size_t total = buffer_->frameCount();
    const std::size_t viewStart = std::min(viewStartFrame_, total);
    const std::size_t viewCount = viewFrameCount_ == 0
        ? total : std::min(viewFrameCount_, total - viewStart);
    if (viewCount == 0) {
        peaksCache_.clear();
        return peaksCache_;
    }
    if (peaksCacheWidth_ == w && peaksCacheStart_ == viewStart && peaksCacheCount_ == viewCount
        && peaksCache_.size() == static_cast<std::size_t>(w)) {
        return peaksCache_;
    }
    peaksCache_ = yaee::computeAudioPeaks(*buffer_, static_cast<std::size_t>(w), viewStart, viewCount);
    peaksCacheStart_ = viewStart;
    peaksCacheCount_ = viewCount;
    peaksCacheWidth_ = w;
    return peaksCache_;
}

void WaveformWidget::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);

    QPainter painter(this);
    painter.fillRect(rect(), palette().color(QPalette::Base));

    if (buffer_ == nullptr || buffer_->isEmpty() || width() <= 0 || height() <= 0) {
        painter.setPen(palette().color(QPalette::Text));
        painter.drawText(rect(), Qt::AlignCenter, tr("Ouvrez un fichier WAV pour commencer"));
        return;
    }

    const std::size_t totalFrames = buffer_->frameCount();
    const std::size_t viewStart = std::min(viewStartFrame_, totalFrames);
    const std::size_t viewCount = viewFrameCount_ == 0
        ? totalFrames : std::min(viewFrameCount_, totalFrames - viewStart);

    if (selectionEnd_ > selectionStart_) {
        const int startX = xForFrame(selectionStart_);
        const int endX = xForFrame(selectionEnd_);
        painter.fillRect(QRect(startX, 0, std::max(1, endX - startX), height()),
                         palette().color(QPalette::Highlight));
    }

    const auto& peaks = ensurePeaksCache();
    painter.setPen(palette().color(QPalette::Text));
    const auto toY = [this](float value) {
        const float clamped = std::clamp(value, -1.0F, 1.0F);
        return static_cast<int>((1.0F - (clamped + 1.0F) * 0.5F) * (height() - 1));
    };

    const int w = std::max(1, width());
    for (int x = 0; x < w; ++x) {
        float minimum = 1.0F;
        float maximum = -1.0F;
        if (x < static_cast<int>(peaks.size())) {
            minimum = peaks[static_cast<std::size_t>(x)].minimum;
            maximum = peaks[static_cast<std::size_t>(x)].maximum;
        }
        painter.drawLine(x, toY(maximum), x, toY(minimum));
    }

    const float referenceGain = std::pow(10.0F, -3.0F / 20.0F);
    painter.setPen(QPen(QColor(130, 130, 130, 180), 1, Qt::DashLine));
    const int referenceTop = toY(referenceGain);
    const int referenceBottom = toY(-referenceGain);
    painter.drawLine(0, referenceTop, w, referenceTop);
    painter.drawLine(0, referenceBottom, w, referenceBottom);

    if (!volumeEnvelope_.empty()) {
        const std::size_t viewEnd = viewStart + viewCount;
        painter.setPen(QPen(QColor(255, 200, 80), 2));
        for (std::size_t index = 1; index < volumeEnvelope_.size(); ++index) {
            const yaee::VolumePoint& previous = volumeEnvelope_[index - 1];
            const yaee::VolumePoint& point = volumeEnvelope_[index];
            const double of1 = static_cast<double>(previous.frame);
            const double of2 = static_cast<double>(point.frame);
            const double og1 = previous.gain;
            const double og2 = point.gain;
            if (of2 < static_cast<double>(viewStart) || of1 > static_cast<double>(viewEnd)) {
                continue;
            }
            double f1 = of1;
            double f2 = of2;
            double g1 = og1;
            double g2 = og2;
            if (of1 < static_cast<double>(viewStart)) {
                const double t = of2 > of1 ? (static_cast<double>(viewStart) - of1) / (of2 - of1) : 0.0;
                g1 = og1 + (og2 - og1) * t;
                f1 = static_cast<double>(viewStart);
            }
            if (of2 > static_cast<double>(viewEnd)) {
                const double t = of2 > of1 ? (static_cast<double>(viewEnd) - of1) / (of2 - of1) : 0.0;
                g2 = og1 + (og2 - og1) * t;
                f2 = static_cast<double>(viewEnd);
            }
            const int x1 = xForFrame(static_cast<std::size_t>(f1));
            const int x2 = xForFrame(static_cast<std::size_t>(f2));
            if (x1 < 0 || x2 < 0) {
                continue;
            }
            painter.drawLine(x1, envelopeY(static_cast<float>(g1)), x2, envelopeY(static_cast<float>(g2)));
        }
        painter.setPen(QPen(QColor(255, 220, 120), 1));
        painter.setBrush(QColor(255, 200, 80));
        for (const yaee::VolumePoint& point : volumeEnvelope_) {
            const int x = xForFrame(point.frame);
            if (x < -10 || x > width() + 10) {
                continue;
            }
            const int y = envelopeY(point.gain);
            painter.drawRect(x - 3, y - 3, 6, 6);
        }
        painter.setBrush(Qt::NoBrush);
    }

    painter.setPen(QColor(240, 80, 80));
    const int playheadX = xForFrame(std::min(playheadFrame_, totalFrames));
    if (playheadX >= 0 && playheadX <= width()) {
        painter.drawLine(playheadX, 0, playheadX, height());
    }
}

void WaveformWidget::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton || buffer_ == nullptr || buffer_->isEmpty()) {
        QWidget::mousePressEvent(event);
        return;
    }

    const std::size_t pointIndex = volumePointAt(event->pos());
    if (pointIndex != std::numeric_limits<std::size_t>::max()) {
        volumeDragging_ = true;
        volumePointIndex_ = pointIndex;
        dragVolumeFrame_ = volumeEnvelope_[pointIndex].frame;
        dragVolumeGain_ = volumeEnvelope_[pointIndex].gain;
        dragOrigin_ = event->pos();
        update();
        event->accept();
        return;
    }

    if (envelopeLineAt(event->pos())) {
        const std::size_t frame = frameAt(event->pos().x());
        const float gain = yaee::volumeGainAt(volumeEnvelope_, frame, 1.0F);
        const auto point = std::lower_bound(volumeEnvelope_.begin(), volumeEnvelope_.end(), frame,
                                            [](const yaee::VolumePoint& item, std::size_t value) {
            return item.frame < value;
        });
        if (point != volumeEnvelope_.end() && point->frame == frame) {
            point->gain = gain;
            volumePointIndex_ = static_cast<std::size_t>(point - volumeEnvelope_.begin());
        } else {
            volumePointIndex_ = static_cast<std::size_t>(volumeEnvelope_.insert(point,
                yaee::VolumePoint{frame, gain}) - volumeEnvelope_.begin());
        }
        volumeDragging_ = true;
        dragVolumeFrame_ = frame;
        dragVolumeGain_ = gain;
        dragOrigin_ = event->pos();
        update();
        event->accept();
        return;
    }

    const std::size_t clickedFrame = frameAt(event->pos().x());
    emit playheadRequested(clickedFrame);
    dragging_ = true;
    dragAnchor_ = clickedFrame;
    setSelection(dragAnchor_, dragAnchor_);
    emit selectionChanged(dragAnchor_, dragAnchor_);
    event->accept();
}

void WaveformWidget::mouseMoveEvent(QMouseEvent* event)
{
    if (volumeDragging_ && buffer_ != nullptr && volumePointIndex_ < volumeEnvelope_.size()) {
        std::size_t lowerFrame = 0;
        std::size_t upperFrame = buffer_->frameCount();
        if (volumePointIndex_ > 0) {
            const std::size_t previous = volumeEnvelope_[volumePointIndex_ - 1].frame;
            lowerFrame = previous < upperFrame ? previous + 1 : previous;
        }
        if (volumePointIndex_ + 1 < volumeEnvelope_.size()) {
            const std::size_t next = volumeEnvelope_[volumePointIndex_ + 1].frame;
            upperFrame = std::min(upperFrame, next == 0 ? 0 : next - 1);
        }
        const std::size_t frame = frameAt(event->pos().x());
        dragVolumeFrame_ = lowerFrame <= upperFrame
            ? std::clamp(frame, lowerFrame, upperFrame) : volumeEnvelope_[volumePointIndex_].frame;
        const float gain = static_cast<float>(height() - 1 - event->pos().y()) / std::max(1, height() - 1);
        dragVolumeGain_ = std::clamp(gain, 0.0F, 1.0F);
        volumeEnvelope_[volumePointIndex_].frame = dragVolumeFrame_;
        volumeEnvelope_[volumePointIndex_].gain = dragVolumeGain_;
        updateVolumeTooltip(event->pos());
        update();
        event->accept();
        return;
    }

    if (!dragging_) {
        updateVolumeTooltip(event->pos());
    }
    if (dragging_) {
        const std::size_t current = frameAt(event->pos().x());
        setSelection(std::min(dragAnchor_, current), std::max(dragAnchor_, current));
        emit selectionChanged(selectionStart_, selectionEnd_);
        event->accept();
        return;
    }
    QWidget::mouseMoveEvent(event);
}

void WaveformWidget::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton && volumeDragging_) {
        volumeDragging_ = false;
        emit volumeEnvelopeChanged();
        updateVolumeTooltip(event->pos());
        update();
        event->accept();
        return;
    }
    if (dragging_ && event->button() == Qt::LeftButton) {
        const std::size_t current = frameAt(event->pos().x());
        setSelection(std::min(dragAnchor_, current), std::max(dragAnchor_, current));
        emit selectionChanged(selectionStart_, selectionEnd_);
        emit selectionCommitted(selectionStart_, selectionEnd_);
        dragging_ = false;
        event->accept();
        return;
    }
    QWidget::mouseReleaseEvent(event);
}

void WaveformWidget::wheelEvent(QWheelEvent* event)
{
    if (buffer_ == nullptr || buffer_->isEmpty()) {
        QWidget::wheelEvent(event);
        return;
    }
    const int delta = event->angleDelta().y();
    if (delta == 0) {
        QWidget::wheelEvent(event);
        return;
    }
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    const std::size_t anchorFrame = frameAt(event->position().x());
#else
    const std::size_t anchorFrame = frameAt(event->pos().x());
#endif
    emit zoomRequested(delta > 0 ? 1 : -1, anchorFrame);
    event->accept();
}

std::size_t WaveformWidget::frameAt(int x) const
{
    if (buffer_ == nullptr || buffer_->isEmpty() || width() <= 0) {
        return 0;
    }
    const std::size_t totalFrames = buffer_->frameCount();
    const std::size_t viewStart = std::min(viewStartFrame_, totalFrames);
    const std::size_t viewCount = viewFrameCount_ == 0
        ? totalFrames : std::min(viewFrameCount_, totalFrames - viewStart);
    const double ratio = std::clamp(static_cast<double>(x) / width(), 0.0, 1.0);
    return std::min(totalFrames, viewStart + static_cast<std::size_t>(ratio * viewCount));
}

int WaveformWidget::xForFrame(std::size_t frame) const
{
    if (buffer_ == nullptr || buffer_->isEmpty() || width() <= 1) {
        return 0;
    }
    const std::size_t totalFrames = buffer_->frameCount();
    const std::size_t viewStart = std::min(viewStartFrame_, totalFrames);
    const std::size_t viewCount = viewFrameCount_ == 0
        ? totalFrames : std::min(viewFrameCount_, totalFrames - viewStart);
    if (viewCount == 0 || frame < viewStart || frame > viewStart + viewCount) {
        return -1;
    }
    const double ratio = static_cast<double>(frame - viewStart) / viewCount;
    return static_cast<int>(std::lround(ratio * (width() - 1)));
}
