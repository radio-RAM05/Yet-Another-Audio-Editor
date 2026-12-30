#pragma once

#include "audio/Limiter.h"

#include <QDialog>
#include <QString>

#include <vector>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;

struct LimiterPreset
{
    QString name;
    yaee::LimiterSettings settings;
};

class LimiterDialog : public QDialog
{
    Q_OBJECT

public:
    LimiterDialog(const yaee::LimiterSettings& settings, bool enabled, QWidget* parent = nullptr);

    yaee::LimiterSettings settings() const;
    bool enabled() const;

public slots:
    void accept() override;

private:
    yaee::LimiterSettings settingsFromControls() const;
    void applySettings(const yaee::LimiterSettings& settings);
    void loadPresets();
    void savePresets();
    void savePreset();
    void deletePreset();
    void refreshPresetList(const QString& selectedName = QString());

    std::vector<LimiterPreset> presets_;
    QCheckBox* enabledCheckBox_ = nullptr;
    QDoubleSpinBox* thresholdSpinBox_ = nullptr;
    QDoubleSpinBox* ratioSpinBox_ = nullptr;
    QDoubleSpinBox* attackSpinBox_ = nullptr;
    QDoubleSpinBox* releaseSpinBox_ = nullptr;
    QDoubleSpinBox* makeupSpinBox_ = nullptr;
    QComboBox* presetComboBox_ = nullptr;
};
