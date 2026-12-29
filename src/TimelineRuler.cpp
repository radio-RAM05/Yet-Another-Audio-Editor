#include "TimelineRuler.h"

#include <QColor>
#include <QPaintEvent>
#include <QPainter>
#include <QPalette>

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
        const std::size_t frame = durationFrames_ * static_cast<std::size_t>(index) / 10U;
        const int x = xForFrame(frame);
        painter.drawLine(x, 0, x, height());
        const double seconds = static_cast<double>(frame) / sampleRate_;
        const int wholeSeconds = static_cast<int>(seconds);
        const QString label = QStringLiteral("%1:%2")
                                  .arg(wholeSeconds / 60)
                                  .arg(wholeSeconds % 60, 2, 10, QLatin1Char('0'));
        painter.drawText(QRect(x + 4, 4, 80, 18), label);
    }

    const int playheadX = xForFrame(playheadFrame_);
    painter.setPen(QColor(240, 80, 80));
    painter.drawLine(playheadX, 0, playheadX, height());
}

int TimelineRuler::xForFrame(std::size_t frame) const
{
    if (width() <= 1) {
        return 0;
    }
    const double ratio = std::clamp(static_cast<double>(frame) / durationFrames_, 0.0, 1.0);
    return static_cast<int>(std::lround(ratio * (width() - 1)));
}
