#pragma once

#include <QToolButton>

class QTimer;

class HoverPopupButton : public QToolButton
{
    Q_OBJECT

public:
    explicit HoverPopupButton(QWidget* popupContent, const QString& text, QWidget* parent = nullptr);

    void setPopupContent(QWidget* content);
    QWidget* popupContent() const;
    void hidePopup();

protected:
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    void enterEvent(QEnterEvent* event) override;
#else
    void enterEvent(QEvent* event) override;
#endif
    void leaveEvent(QEvent* event) override;
    bool event(QEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void scheduleOpen();
    void scheduleClose();
    void openPopup();
    bool popupVisible() const;

    QWidget* popupContent_ = nullptr;
    QTimer* openTimer_ = nullptr;
    QTimer* closeTimer_ = nullptr;
    bool hoverOnButton_ = false;
    bool hoverOnPopup_ = false;
};
