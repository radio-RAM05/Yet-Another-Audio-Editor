#include "VuMeterWidget.h"

#include <QPaintEvent>
#include <QPainter>
#include <QPalette>
#include <QSizePolicy>

#include <algorithm>

VuMeterWidget::VuMeterWidget(QWidget* parent)
    : QWidget(parent)
{
    setMinimumWidth(36);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
    QPalette darkPalette;
    darkPalette.setColor(QPalette::Base, QColor(20, 20, 20));
    setPalette(darkPalette);
    setAutoFillBackground(true);
}

void VuMeterWidget::setLevel(float level)
{
    level_ = std::clamp(level, 0.0F, 1.0F);
    update();
}

void VuMeterWidget::paintEvent(QPaintEvent* event)
{
    Q_UNUSED(event);

    QPainter painter(this);
    painter.fillRect(rect(), palette().color(QPalette::Base));
    const QRect trackRect(8, 8, width() - 16, height() - 16);
    if (trackRect.width() <= 0 || trackRect.height() <= 0) {
        return;
    }

    painter.setPen(QColor(70, 70, 70));
    painter.drawRect(trackRect);

    const int fillHeight = static_cast<int>(trackRect.height() * level_);
    if (fillHeight > 0) {
        const QColor color = level_ > 0.85F
            ? QColor(240, 80, 80)
            : (level_ > 0.65F ? QColor(240, 200, 60) : QColor(80, 200, 120));
        painter.fillRect(QRect(trackRect.x() + 2,
                               trackRect.y() + trackRect.height() - fillHeight,
                               trackRect.width() - 4,
                               fillHeight),
                         color);
    }

    painter.setPen(QColor(100, 100, 100));
    for (int index = 1; index < 4; ++index) {
        const int y = trackRect.y() + trackRect.height() * index / 4;
        painter.drawLine(trackRect.x(), y, trackRect.x() + 4, y);
    }
}
