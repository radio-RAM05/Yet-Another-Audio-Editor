#include "EffectDialogs.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QLabel>
#include <QVBoxLayout>

CompressionDialog::CompressionDialog(const yaee::CompressorSettings& settings, bool enabled,
                                     QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Compression"));
    auto* layout = new QVBoxLayout(this);
    enableCheckBox_ = new QCheckBox(tr("Activer la compression"), this);
    enableCheckBox_->setChecked(enabled);
    layout->addWidget(enableCheckBox_);
    auto* form = new QFormLayout;

    thresholdSpinBox_ = new QDoubleSpinBox(this);
    thresholdSpinBox_->setRange(-60.0, 0.0);
    thresholdSpinBox_->setDecimals(1);
    thresholdSpinBox_->setSuffix(QStringLiteral(" dB"));
    thresholdSpinBox_->setValue(settings.thresholdDb);
    form->addRow(tr("Seuil :"), thresholdSpinBox_);

    ratioSpinBox_ = new QDoubleSpinBox(this);
    ratioSpinBox_->setRange(1.0, 20.0);
    ratioSpinBox_->setDecimals(2);
    ratioSpinBox_->setSuffix(QStringLiteral(":1"));
    ratioSpinBox_->setValue(settings.ratio);
    form->addRow(tr("Ratio :"), ratioSpinBox_);

    attackSpinBox_ = new QDoubleSpinBox(this);
    attackSpinBox_->setRange(0.1, 1000.0);
    attackSpinBox_->setDecimals(1);
    attackSpinBox_->setSuffix(QStringLiteral(" ms"));
    attackSpinBox_->setValue(settings.attackMs);
    form->addRow(tr("Attack :"), attackSpinBox_);

    releaseSpinBox_ = new QDoubleSpinBox(this);
    releaseSpinBox_->setRange(1.0, 1000.0);
    releaseSpinBox_->setDecimals(1);
    releaseSpinBox_->setSuffix(QStringLiteral(" ms"));
    releaseSpinBox_->setValue(settings.releaseMs);
    form->addRow(tr("Release :"), releaseSpinBox_);

    makeupSpinBox_ = new QDoubleSpinBox(this);
    makeupSpinBox_->setRange(-24.0, 24.0);
    makeupSpinBox_->setDecimals(1);
    makeupSpinBox_->setSuffix(QStringLiteral(" dB"));
    makeupSpinBox_->setValue(settings.makeupGainDb);
    form->addRow(tr("Gain de makeup :"), makeupSpinBox_);
    layout->addLayout(form);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);
}

yaee::CompressorSettings CompressionDialog::settings() const
{
    yaee::CompressorSettings value;
    value.thresholdDb = static_cast<float>(thresholdSpinBox_->value());
    value.ratio = static_cast<float>(ratioSpinBox_->value());
    value.attackMs = static_cast<float>(attackSpinBox_->value());
    value.releaseMs = static_cast<float>(releaseSpinBox_->value());
    value.makeupGainDb = static_cast<float>(makeupSpinBox_->value());
    return value;
}

bool CompressionDialog::enabled() const
{
    return enableCheckBox_->isChecked();
}

EqualizerDialog::EqualizerDialog(const yaee::GraphicEq& equalizer, bool enabled, QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Equaliseur graphique 16 bandes"));
    auto* layout = new QVBoxLayout(this);
    enableCheckBox_ = new QCheckBox(tr("Activer l'égalisation"), this);
    enableCheckBox_->setChecked(enabled);
    layout->addWidget(enableCheckBox_);
    auto* grid = new QGridLayout;
    for (std::size_t band = 0; band < yaee::GraphicEq::bandCount; ++band) {
        const int row = static_cast<int>(band % 8);
        const int column = static_cast<int>(band / 8) * 2;
        auto* frequencyLabel = new QLabel(QStringLiteral("%1 Hz").arg(equalizer.frequency(band)), this);
        auto* spinBox = new QDoubleSpinBox(this);
        spinBox->setRange(-12.0, 12.0);
        spinBox->setDecimals(1);
        spinBox->setSuffix(QStringLiteral(" dB"));
        spinBox->setValue(equalizer.gain(band));
        bandSpinBoxes_[band] = spinBox;
        grid->addWidget(frequencyLabel, row, column);
        grid->addWidget(spinBox, row, column + 1);
    }
    layout->addLayout(grid);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);
}

yaee::GraphicEq EqualizerDialog::equalizer() const
{
    yaee::GraphicEq value;
    for (std::size_t band = 0; band < yaee::GraphicEq::bandCount; ++band) {
        value.setGain(band, static_cast<float>(bandSpinBoxes_[band]->value()));
    }
    return value;
}

bool EqualizerDialog::enabled() const
{
    return enableCheckBox_->isChecked();
}
