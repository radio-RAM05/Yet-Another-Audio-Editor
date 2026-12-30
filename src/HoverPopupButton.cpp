#include "HoverPopupButton.h"

#include <QEvent>
#include <QTimer>

HoverPopupButton::HoverPopupButton(QWidget* popupContent, const QString& text, QWidget* parent)
    : QToolButton(parent)
    , openTimer_(new QTimer(this))
    , closeTimer_(new QTimer(this))
{
    setText(text);
    setPopupContent(popupContent);
    openTimer_->setSingleShot(true);
    openTimer_->setInterval(350);
    closeTimer_->setSingleShot(true);
    closeTimer_->setInterval(600);
    connect(openTimer_, &QTimer::timeout, this, [this] { openPopup(); });
    connect(closeTimer_, &QTimer::timeout, this, [this] { hidePopup(); });
}

void HoverPopupButton::setPopupContent(QWidget* content)
{
    if (popupContent_ != nullptr) {
        popupContent_->removeEventFilter(this);
    }
    popupContent_ = content;
    if (popupContent_ != nullptr) {
        popupContent_->installEventFilter(this);
    }
}

QWidget* HoverPopupButton::popupContent() const
{
    return popupContent_;
}

void HoverPopupButton::hidePopup()
{
    openTimer_->stop();
    closeTimer_->stop();
    if (popupContent_ != nullptr && popupContent_->isVisible()) {
        popupContent_->hide();
    }
}

bool HoverPopupButton::popupVisible() const
{
    return popupContent_ != nullptr && popupContent_->isVisible();
}

void HoverPopupButton::scheduleOpen()
{
    closeTimer_->stop();
    if (!popupVisible()) {
        openTimer_->start();
    }
}

void HoverPopupButton::scheduleClose()
{
    openTimer_->stop();
    if (popupVisible()) {
        closeTimer_->start();
    }
}

void HoverPopupButton::openPopup()
{
    if (popupContent_ == nullptr || popupContent_->isVisible()) {
        return;
    }
    popupContent_->adjustSize();
    const QPoint globalPos = mapToGlobal(QPoint(0, height()));
    popupContent_->move(globalPos);
    popupContent_->show();
    popupContent_->raise();
}

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
void HoverPopupButton::enterEvent(QEnterEvent* event)
#else
void HoverPopupButton::enterEvent(QEvent* event)
#endif
{
    QToolButton::enterEvent(event);
    scheduleOpen();
}

void HoverPopupButton::leaveEvent(QEvent* event)
{
    QToolButton::leaveEvent(event);
    scheduleClose();
}

bool HoverPopupButton::event(QEvent* event)
{
    if (event->type() == QEvent::Hide || event->type() == QEvent::WindowDeactivate
        || event->type() == QEvent::DisabledChange) {
        hidePopup();
    }
    return QToolButton::event(event);
}

bool HoverPopupButton::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == popupContent_) {
        if (event->type() == QEvent::Enter) {
            closeTimer_->stop();
        } else if (event->type() == QEvent::Leave) {
            scheduleClose();
        } else if (event->type() == QEvent::Hide) {
            openTimer_->stop();
            closeTimer_->stop();
        }
    }
    return QToolButton::eventFilter(watched, event);
}
