#pragma once

#include "audio/Compressor.h"
#include "audio/GraphicEq.h"

#include <QDialog>

class QCheckBox;
class QDoubleSpinBox;

class CompressionDialog : public QDialog
{
    Q_OBJECT

public:
    explicit CompressionDialog(const yaee::CompressorSettings& settings, bool enabled,
                               QWidget* parent = nullptr);

    yaee::CompressorSettings settings() const;
    bool enabled() const;

private:
    QCheckBox* enableCheckBox_ = nullptr;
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
    explicit EqualizerDialog(const yaee::GraphicEq& equalizer, bool enabled, QWidget* parent = nullptr);

    yaee::GraphicEq equalizer() const;
    bool enabled() const;

private:
    QCheckBox* enableCheckBox_ = nullptr;
    std::array<QDoubleSpinBox*, yaee::GraphicEq::bandCount> bandSpinBoxes_{};
};
