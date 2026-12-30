#pragma once

#include "audio/Compressor.h"
#include "audio/GraphicEq.h"

#include <QDialog>

class QDoubleSpinBox;

class CompressionDialog : public QDialog
{
    Q_OBJECT

public:
    explicit CompressionDialog(const yaee::CompressorSettings& settings, QWidget* parent = nullptr);

    yaee::CompressorSettings settings() const;

private:
    QDoubleSpinBox* thresholdSpinBox_ = nullptr;
    QDoubleSpinBox* ratioSpinBox_ = nullptr;
    QDoubleSpinBox* attackSpinBox_ = nullptr;
    QDoubleSpinBox* releaseSpinBox_ = nullptr;
    QDoubleSpinBox* makeupSpinBox_ = nullptr;
};

class EqualizerDialog : public QDialog
{
    Q_OBJECT

public:
    explicit EqualizerDialog(const yaee::GraphicEq& equalizer, QWidget* parent = nullptr);

    yaee::GraphicEq equalizer() const;

private:
    std::array<QDoubleSpinBox*, yaee::GraphicEq::bandCount> bandSpinBoxes_{};
};
