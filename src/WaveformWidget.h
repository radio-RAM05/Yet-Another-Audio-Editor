#pragma once

#include "audio/AudioBuffer.h"

#include <QtGlobal>
#include <QWidget>

#include <cstddef>

class WaveformWidget : public QWidget
{
    Q_OBJECT

public:
    explicit WaveformWidget(QWidget* parent = nullptr);

    void setBuffer(const yaee::AudioBuffer* buffer);
    void setSelection(std::size_t start, std::size_t end);

signals:
    void selectionChanged(quint64 start, quint64 end);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

private:
    std::size_t frameAt(int x) const;
    int xForFrame(std::size_t frame) const;

    const yaee::AudioBuffer* buffer_ = nullptr;
    std::size_t selectionStart_ = 0;
    std::size_t selectionEnd_ = 0;
    std::size_t dragAnchor_ = 0;
    bool dragging_ = false;
};
