#pragma once

#include <QtGlobal>
#include <QWidget>

#include <cstddef>
#include <cstdint>

class TimelineRuler : public QWidget
{
    Q_OBJECT

public:
    explicit TimelineRuler(QWidget* parent = nullptr);

    void setDurationFrames(std::size_t frames);
    void setViewRange(std::size_t startFrame, std::size_t frames);
    void setSampleRate(std::uint32_t sampleRate);
    void setPlayheadFrame(std::size_t frame);

signals:
    void zoomRequested(int delta, quint64 anchorFrame);

protected:
    void paintEvent(QPaintEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;

private:
    std::size_t frameAt(int x) const;
    int xForFrame(std::size_t frame) const;

    std::size_t viewStartFrame_ = 0;
    std::size_t durationFrames_ = 1;
    std::uint32_t sampleRate_ = 44100;
    std::size_t playheadFrame_ = 0;
};
