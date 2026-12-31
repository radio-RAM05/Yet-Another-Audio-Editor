#include "LimiterDialog.h"

#include <QCheckBox>
#include <QColor>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLineEdit>
#include <QPalette>
#include <QPushButton>
#include <QSettings>
#include <QVBoxLayout>

#include <algorithm>
#include <utility>

LimiterDialog::LimiterDialog(const yaee::LimiterSettings& settings, bool enabled, QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Limiter"));
    resize(540, 430);
    QPalette palette;
    palette.setColor(QPalette::Window, QColor(35, 35, 35));
    palette.setColor(QPalette::WindowText, QColor(230, 230, 230));
    palette.setColor(QPalette::Base, QColor(24, 24, 24));
    palette.setColor(QPalette::Text, QColor(230, 230, 230));
    palette.setColor(QPalette::Button, QColor(45, 45, 45));
    palette.setColor(QPalette::ButtonText, QColor(230, 230, 230));
    setPalette(palette);
    setStyleSheet(QStringLiteral(
        "QDialog, QLabel, QCheckBox { background-color: #232323; color: #e6e6e6; }"
        "QDoubleSpinBox, QComboBox, QLineEdit { background-color: #181818; color: #e6e6e6;"
        " selection-background-color: #0078d7; selection-color: #ffffff; }"
        "QPushButton { background-color: #2d2d2d; color: #e6e6e6; border: 1px solid #555555; padding: 5px; }"
        "QPushButton:hover { background-color: #0078d7; }"));

    auto* layout = new QVBoxLayout(this);
    enabledCheckBox_ = new QCheckBox(tr("Activer le limiter"), this);
    enabledCheckBox_->setChecked(enabled);
    layout->addWidget(enabledCheckBox_);

    auto* form = new QFormLayout;
    thresholdSpinBox_ = new QDoubleSpinBox(this);
    thresholdSpinBox_->setRange(-60.0, 0.0);
    thresholdSpinBox_->setDecimals(1);
    thresholdSpinBox_->setSuffix(QStringLiteral(" dB"));
    form->addRow(tr("Seuil :"), thresholdSpinBox_);

    ratioSpinBox_ = new QDoubleSpinBox(this);
    ratioSpinBox_->setRange(1.0, 20.0);
    ratioSpinBox_->setDecimals(2);
    ratioSpinBox_->setSuffix(QStringLiteral(":1"));
    form->addRow(tr("Ratio :"), ratioSpinBox_);

    attackSpinBox_ = new QDoubleSpinBox(this);
    attackSpinBox_->setRange(0.1, 1000.0);
    attackSpinBox_->setDecimals(1);
    attackSpinBox_->setSuffix(QStringLiteral(" ms"));
    form->addRow(tr("Attack :"), attackSpinBox_);

    releaseSpinBox_ = new QDoubleSpinBox(this);
    releaseSpinBox_->setRange(1.0, 1000.0);
    releaseSpinBox_->setDecimals(1);
    releaseSpinBox_->setSuffix(QStringLiteral(" ms"));
    form->addRow(tr("Release :"), releaseSpinBox_);

    makeupSpinBox_ = new QDoubleSpinBox(this);
    makeupSpinBox_->setRange(-24.0, 24.0);
    makeupSpinBox_->setDecimals(1);
    makeupSpinBox_->setSuffix(QStringLiteral(" dB"));
    form->addRow(tr("Gain de makeup :"), makeupSpinBox_);
    layout->addLayout(form);
    applySettings(settings);

    auto* presetLayout = new QHBoxLayout;
    presetComboBox_ = new QComboBox(this);
    presetComboBox_->setToolTip(tr("Préréglages du limiter"));
    auto* savePresetButton = new QPushButton(tr("Enregistrer..."), this);
    auto* deletePresetButton = new QPushButton(tr("Supprimer"), this);
    presetLayout->addWidget(presetComboBox_, 1);
    presetLayout->addWidget(savePresetButton);
    presetLayout->addWidget(deletePresetButton);
    layout->addLayout(presetLayout);

    connect(presetComboBox_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int index) {
        if (index >= 0 && index < static_cast<int>(presets_.size())) {
            applySettings(presets_[static_cast<std::size_t>(index)].settings);
        }
    });
    connect(savePresetButton, &QPushButton::clicked, this, [this] { savePreset(); });
    connect(deletePresetButton, &QPushButton::clicked, this, [this] { deletePreset(); });

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &LimiterDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &LimiterDialog::reject);
    layout->addWidget(buttons);
    loadPresets();
}

yaee::LimiterSettings LimiterDialog::settingsFromControls() const
{
    yaee::LimiterSettings settings;
    settings.thresholdDb = static_cast<float>(thresholdSpinBox_->value());
    settings.ratio = static_cast<float>(ratioSpinBox_->value());
    settings.attackMs = static_cast<float>(attackSpinBox_->value());
    settings.releaseMs = static_cast<float>(releaseSpinBox_->value());
    settings.makeupGainDb = static_cast<float>(makeupSpinBox_->value());
    return settings;
}

yaee::LimiterSettings LimiterDialog::settings() const
{
    return settingsFromControls();
}

bool LimiterDialog::enabled() const
{
    return enabledCheckBox_->isChecked();
}

void LimiterDialog::applySettings(const yaee::LimiterSettings& settings)
{
    thresholdSpinBox_->setValue(settings.thresholdDb);
    ratioSpinBox_->setValue(settings.ratio);
    attackSpinBox_->setValue(settings.attackMs);
    releaseSpinBox_->setValue(settings.releaseMs);
    makeupSpinBox_->setValue(settings.makeupGainDb);
}

void LimiterDialog::loadPresets()
{
    presets_.clear();
    QSettings settings(QStringLiteral("YetAnotherAudioEditor"), QStringLiteral("YetAnotherAudioEditor"));
    const int count = settings.beginReadArray(QStringLiteral("limiter/presets"));
    for (int index = 0; index < count; ++index) {
        settings.setArrayIndex(index);
        LimiterPreset preset;
        preset.name = settings.value(QStringLiteral("name")).toString();
        auto& value = preset.settings;
        value.thresholdDb = settings.value(QStringLiteral("thresholdDb"), value.thresholdDb).toFloat();
        value.ratio = settings.value(QStringLiteral("ratio"), value.ratio).toFloat();
        value.attackMs = settings.value(QStringLiteral("attackMs"), value.attackMs).toFloat();
        value.releaseMs = settings.value(QStringLiteral("releaseMs"), value.releaseMs).toFloat();
        value.makeupGainDb = settings.value(QStringLiteral("makeupGainDb"), value.makeupGainDb).toFloat();
        presets_.push_back(std::move(preset));
    }
    settings.endArray();
    refreshPresetList();
}

void LimiterDialog::savePresets()
{
    QSettings settings(QStringLiteral("YetAnotherAudioEditor"), QStringLiteral("YetAnotherAudioEditor"));
    settings.remove(QStringLiteral("limiter/presets"));
    settings.beginWriteArray(QStringLiteral("limiter/presets"));
    for (std::size_t index = 0; index < presets_.size(); ++index) {
        settings.setArrayIndex(static_cast<int>(index));
        const LimiterPreset& preset = presets_[index];
        settings.setValue(QStringLiteral("name"), preset.name);
        settings.setValue(QStringLiteral("thresholdDb"), preset.settings.thresholdDb);
        settings.setValue(QStringLiteral("ratio"), preset.settings.ratio);
        settings.setValue(QStringLiteral("attackMs"), preset.settings.attackMs);
        settings.setValue(QStringLiteral("releaseMs"), preset.settings.releaseMs);
        settings.setValue(QStringLiteral("makeupGainDb"), preset.settings.makeupGainDb);
    }
    settings.endArray();
    settings.sync();
}

void LimiterDialog::savePreset()
{
    bool accepted = false;
    const QString name = QInputDialog::getText(this, tr("Préréglage du limiter"), tr("Nom :"),
                                                QLineEdit::Normal, tr("Mon préréglage"), &accepted).trimmed();
    if (!accepted || name.isEmpty()) {
        return;
    }
    const LimiterPreset preset{name, settingsFromControls()};
    const auto existing = std::find_if(presets_.begin(), presets_.end(), [&name](const LimiterPreset& item) {
        return item.name.compare(name, Qt::CaseInsensitive) == 0;
    });
    if (existing == presets_.end()) {
        presets_.push_back(preset);
    } else {
        *existing = preset;
    }
    savePresets();
    refreshPresetList(name);
}

void LimiterDialog::deletePreset()
{
    const int index = presetComboBox_->currentIndex();
    if (index < 0 || index >= static_cast<int>(presets_.size())) {
        return;
    }
    presets_.erase(presets_.begin() + index);
    savePresets();
    refreshPresetList();
}

void LimiterDialog::refreshPresetList(const QString& selectedName)
{
    const bool blocked = presetComboBox_->blockSignals(true);
    presetComboBox_->clear();
    for (const LimiterPreset& preset : presets_) {
        presetComboBox_->addItem(preset.name);
    }
    const int index = presetComboBox_->findText(selectedName, Qt::MatchExactly);
    presetComboBox_->setCurrentIndex(index >= 0 ? index : (presetComboBox_->count() > 0 ? 0 : -1));
    presetComboBox_->blockSignals(blocked);
}

void LimiterDialog::accept()
{
    const yaee::LimiterSettings value = settingsFromControls();
    QSettings settings(QStringLiteral("YetAnotherAudioEditor"), QStringLiteral("YetAnotherAudioEditor"));
    settings.setValue(QStringLiteral("limiter/enabled"), enabledCheckBox_->isChecked());
    settings.setValue(QStringLiteral("limiter/current/thresholdDb"), value.thresholdDb);
    settings.setValue(QStringLiteral("limiter/current/ratio"), value.ratio);
    settings.setValue(QStringLiteral("limiter/current/attackMs"), value.attackMs);
    settings.setValue(QStringLiteral("limiter/current/releaseMs"), value.releaseMs);
    settings.setValue(QStringLiteral("limiter/current/makeupGainDb"), value.makeupGainDb);
    settings.sync();
    QDialog::accept();
}
