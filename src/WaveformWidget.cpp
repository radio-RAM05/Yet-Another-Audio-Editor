#include "WaveformWidget.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPaintEvent>
#include <QPalette>
#include <QSizePolicy>

#include <algorithm>
#include <cmath>

WaveformWidget::WaveformWidget(QWidget* parent)
    : QWidget(parent)
{
    setMinimumHeight(220);
    setMouseTracking(true);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void WaveformWidget::setBuffer(const yaee::AudioBuffer* buffer)
{
    buffer_ = buffer;
    selectionStart_ = 0;
    selectionEnd_ = 0;
    dragging_ = false;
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

    if (selectionEnd_ > selectionStart_) {
        const int startX = xForFrame(selectionStart_);
        const int endX = xForFrame(selectionEnd_);
        painter.fillRect(QRect(startX, 0, std::max(1, endX - startX), height()),
                         palette().color(QPalette::Highlight));
    }

    painter.setPen(palette().color(QPalette::Text));
    const auto toY = [this](float value) {
        const float clamped = std::clamp(value, -1.0F, 1.0F);
        return static_cast<int>((1.0F - (clamped + 1.0F) * 0.5F) * (height() - 1));
    };

    for (int x = 0; x < width(); ++x) {
        const std::size_t frameCount = buffer_->frameCount();
        std::size_t start = static_cast<std::size_t>(static_cast<double>(x) / width() * frameCount);
        std::size_t end = static_cast<std::size_t>(static_cast<double>(x + 1) / width() * frameCount);
        start = std::min(start, frameCount - 1);
        end = std::max(start + 1, std::min(end, frameCount));

        float minimum = 1.0F;
        float maximum = -1.0F;
        for (std::size_t frame = start; frame < end; ++frame) {
            for (std::uint16_t channel = 0; channel < buffer_->channels(); ++channel) {
                const float value = buffer_->sample(frame, channel);
                minimum = std::min(minimum, value);
                maximum = std::max(maximum, value);
            }
        }
        painter.drawLine(x, toY(maximum), x, toY(minimum));
    }
}

void WaveformWidget::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton && buffer_ != nullptr && !buffer_->isEmpty()) {
        dragging_ = true;
        dragAnchor_ = frameAt(event->pos().x());
        setSelection(dragAnchor_, dragAnchor_);
        emit selectionChanged(dragAnchor_, dragAnchor_);
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

void WaveformWidget::mouseMoveEvent(QMouseEvent* event)
{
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
    if (dragging_ && event->button() == Qt::LeftButton) {
        const std::size_t current = frameAt(event->pos().x());
        setSelection(std::min(dragAnchor_, current), std::max(dragAnchor_, current));
        emit selectionChanged(selectionStart_, selectionEnd_);
        dragging_ = false;
        event->accept();
        return;
    }
    QWidget::mouseReleaseEvent(event);
}

std::size_t WaveformWidget::frameAt(int x) const
{
    if (buffer_ == nullptr || buffer_->isEmpty() || width() <= 0) {
        return 0;
    }
    const double ratio = std::clamp(static_cast<double>(x) / width(), 0.0, 1.0);
    return std::min(buffer_->frameCount(), static_cast<std::size_t>(ratio * buffer_->frameCount()));
}

int WaveformWidget::xForFrame(std::size_t frame) const
{
    if (buffer_ == nullptr || buffer_->isEmpty() || width() <= 1) {
        return 0;
    }
    const double ratio = static_cast<double>(frame) / buffer_->frameCount();
    return static_cast<int>(std::lround(ratio * (width() - 1)));
}
