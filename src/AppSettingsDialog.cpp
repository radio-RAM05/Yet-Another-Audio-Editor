#include "AppSettingsDialog.h"

#include "audio/AudioDevices.h"

#include <QAction>
#include <QAbstractItemView>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHeaderView>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

#include <exception>

AppSettingsDialog::AppSettingsDialog(int inputDeviceIndex, int outputDeviceIndex,
                                     const std::vector<ShortcutBinding>& shortcuts, QWidget* parent)
    : QDialog(parent),
      shortcuts_(shortcuts)
{
    setWindowTitle(tr("Réglages"));
    resize(720, 520);

    auto* layout = new QVBoxLayout(this);
    auto* devicesGroup = new QGroupBox(tr("Périphériques audio"), this);
    auto* devicesLayout = new QFormLayout(devicesGroup);
    inputDeviceCombo_ = new QComboBox(devicesGroup);
    outputDeviceCombo_ = new QComboBox(devicesGroup);
    devicesLayout->addRow(tr("Entrée :"), inputDeviceCombo_);
    devicesLayout->addRow(tr("Sortie :"), outputDeviceCombo_);
    layout->addWidget(devicesGroup);
    populateDevices(inputDeviceIndex, outputDeviceIndex);

    auto* shortcutsGroup = new QGroupBox(tr("Raccourcis clavier"), this);
    auto* shortcutsLayout = new QVBoxLayout(shortcutsGroup);
    auto* hint = new QLabel(tr("Cliquez dans une case, puis appuyez sur la nouvelle combinaison."), shortcutsGroup);
    hint->setWordWrap(true);
    shortcutsLayout->addWidget(hint);

    auto* table = new QTableWidget(static_cast<int>(shortcuts_.size()), 2, shortcutsGroup);
    table->setHorizontalHeaderLabels({tr("Action"), tr("Raccourci")});
    table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    table->verticalHeader()->setVisible(false);
    table->setSelectionMode(QAbstractItemView::NoSelection);
    for (std::size_t index = 0; index < shortcuts_.size(); ++index) {
        auto* name = new QTableWidgetItem(shortcuts_[index].name);
        name->setFlags(name->flags() & ~Qt::ItemIsEditable);
        table->setItem(static_cast<int>(index), 0, name);
        auto* edit = new QKeySequenceEdit(shortcutsGroup);
        if (shortcuts_[index].action != nullptr) {
            edit->setKeySequence(shortcuts_[index].action->shortcut());
        }
        table->setCellWidget(static_cast<int>(index), 1, edit);
        shortcutEdits_.push_back(edit);
    }
    shortcutsLayout->addWidget(table, 1);
    layout->addWidget(shortcutsGroup, 1);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &AppSettingsDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &AppSettingsDialog::reject);
    layout->addWidget(buttons);
}

void AppSettingsDialog::populateDevices(int inputDeviceIndex, int outputDeviceIndex)
{
    const auto populate = [this](QComboBox* combo, int selectedIndex, bool input) {
        combo->addItem(tr("Périphérique par défaut"), -1);
#ifdef YAEE_HAS_PORTAUDIO
        try {
            const std::vector<yaee::AudioDeviceInfo> devices = input
                ? yaee::AudioDevices::inputs()
                : yaee::AudioDevices::outputs();
            for (const yaee::AudioDeviceInfo& device : devices) {
                combo->addItem(QString::fromStdString(device.name), device.index);
            }
        } catch (const std::exception&) {
            combo->setToolTip(tr("Impossible d’énumérer les périphériques audio."));
        }
#else
        static_cast<void>(input);
        combo->setToolTip(tr("Installez PortAudio pour activer la sélection des périphériques."));
#endif
        const int row = combo->findData(selectedIndex);
        combo->setCurrentIndex(row >= 0 ? row : 0);
    };
    populate(inputDeviceCombo_, inputDeviceIndex, true);
    populate(outputDeviceCombo_, outputDeviceIndex, false);
}

int AppSettingsDialog::inputDeviceIndex() const
{
    return inputDeviceCombo_ == nullptr ? -1 : inputDeviceCombo_->currentData().toInt();
}

int AppSettingsDialog::outputDeviceIndex() const
{
    return outputDeviceCombo_ == nullptr ? -1 : outputDeviceCombo_->currentData().toInt();
}

void AppSettingsDialog::accept()
{
    for (std::size_t index = 0; index < shortcuts_.size() && index < shortcutEdits_.size(); ++index) {
        if (shortcuts_[index].action != nullptr) {
            shortcuts_[index].action->setShortcut(shortcutEdits_[index]->keySequence());
        }
    }
    QDialog::accept();
}
