#include "TimelineRuler.h"

#include <QColor>
#include <QPaintEvent>
#include <QPainter>
#include <QPalette>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

TimelineRuler::TimelineRuler(QWidget* parent)
    : QWidget(parent)
{
    setMinimumHeight(38);
    QPalette darkPalette;
    darkPalette.setColor(QPalette::Base, QColor(30, 30, 30));
    darkPalette.setColor(QPalette::Text, QColor(220, 220, 220));
    setPalette(darkPalette);
    setAutoFillBackground(true);
}

void TimelineRuler::setDurationFrames(std::size_t frames)
{
    setViewRange(0, frames);
}

void TimelineRuler::setViewRange(std::size_t startFrame, std::size_t frames)
{
    viewStartFrame_ = startFrame;
    durationFrames_ = std::max<std::size_t>(1, frames);
    update();
}

void TimelineRuler::setSampleRate(std::uint32_t sampleRate)
{
    sampleRate_ = sampleRate == 0 ? 1 : sampleRate;
    update();
}

void TimelineRuler::setPlayheadFrame(std::size_t frame)
{
    if (playheadFrame_ == frame) {
        return;
    }
    playheadFrame_ = frame;
    update();
}

void TimelineRuler::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);

    QPainter painter(this);
    painter.fillRect(rect(), palette().color(QPalette::Base));
    if (width() <= 0 || height() <= 0) {
        return;
    }

    painter.setPen(palette().color(QPalette::Text));
    for (int index = 0; index <= 10; ++index) {
        const std::size_t frame = viewStartFrame_ + durationFrames_ * static_cast<std::size_t>(index) / 10U;
        const int x = xForFrame(frame);
        painter.drawLine(x, 0, x, height());
        const double seconds = static_cast<double>(frame) / sampleRate_;
        const int wholeSeconds = static_cast<int>(seconds);
        const QString label = QStringLiteral("%1:%2")
                                  .arg(wholeSeconds / 60)
                                  .arg(wholeSeconds % 60, 2, 10, QLatin1Char('0'));
        painter.drawText(QRect(x + 4, 4, 80, 18), label);
    }

    if (playheadFrame_ >= viewStartFrame_ && playheadFrame_ <= viewStartFrame_ + durationFrames_) {
        const int playheadX = xForFrame(playheadFrame_);
        painter.setPen(QColor(240, 80, 80));
        painter.drawLine(playheadX, 0, playheadX, height());
    }
}

void TimelineRuler::wheelEvent(QWheelEvent* event)
{
    const int delta = event->angleDelta().y();
    if (delta != 0) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
        const int x = event->position().toPoint().x();
#else
        const int x = event->pos().x();
#endif
        emit zoomRequested(delta, frameAt(x));
    }
    event->accept();
}

std::size_t TimelineRuler::frameAt(int x) const
{
    if (width() <= 0) {
        return viewStartFrame_;
    }
    const double ratio = std::clamp(static_cast<double>(x) / width(), 0.0, 1.0);
    return viewStartFrame_ + static_cast<std::size_t>(ratio * durationFrames_);
}

int TimelineRuler::xForFrame(std::size_t frame) const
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
