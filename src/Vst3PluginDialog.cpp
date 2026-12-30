#include "Vst3PluginDialog.h"

#include <QAbstractItemView>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFutureWatcher>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>
#include <QtConcurrent/QtConcurrentRun>

#include <string>
#include <utility>

Vst3PluginDialog::Vst3PluginDialog(std::shared_ptr<yaee::Vst3Host> host, QWidget* parent)
    : QDialog(parent),
      host_(std::move(host))
{
    setWindowTitle(tr("Plugins VST3"));
    setModal(true);
    resize(820, 540);

    auto* layout = new QVBoxLayout(this);
    auto* buttons = new QHBoxLayout;
    scanDefaultButton_ = new QPushButton(tr("Dossiers VST3 standard"), this);
    scanDirectoryButton_ = new QPushButton(tr("Scanner un dossier..."), this);
    loadButton_ = new QPushButton(tr("Charger"), this);
    unloadButton_ = new QPushButton(tr("Décharger"), this);
    buttons->addWidget(scanDefaultButton_);
    buttons->addWidget(scanDirectoryButton_);
    buttons->addWidget(loadButton_);
    buttons->addWidget(unloadButton_);
    buttons->addStretch();
    layout->addLayout(buttons);

    pluginList_ = new QListWidget(this);
    pluginList_->setSelectionMode(QAbstractItemView::SingleSelection);
    layout->addWidget(pluginList_, 1);

    parameterTable_ = new QTableWidget(0, 4, this);
    parameterTable_->setHorizontalHeaderLabels({tr("Paramètre"), tr("Valeur"), tr("Unité"), tr("ID")});
    parameterTable_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    parameterTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    parameterTable_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    parameterTable_->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    parameterTable_->verticalHeader()->setVisible(false);
    parameterTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    layout->addWidget(parameterTable_, 1);

    statusLabel_ = new QLabel(this);
    statusLabel_->setWordWrap(true);
    layout->addWidget(statusLabel_);

    connect(scanDefaultButton_, &QPushButton::clicked, this, [this] { scanDefault(); });
    connect(scanDirectoryButton_, &QPushButton::clicked, this, [this] { scanDirectory(); });
    connect(loadButton_, &QPushButton::clicked, this, [this] { loadSelected(); });
    connect(unloadButton_, &QPushButton::clicked, this, [this] { unloadPlugin(); });

    scanDefault();
}

void Vst3PluginDialog::scanDefault()
{
    startScan(true, {});
}

void Vst3PluginDialog::scanDirectory()
{
    const QString directory = QFileDialog::getExistingDirectory(
        this, tr("Sélectionner un dossier VST3"), QString());
    if (directory.isEmpty()) {
        return;
    }
    startScan(false, directory.toStdString());
}

void Vst3PluginDialog::startScan(bool defaultDirectory, const std::string& directory)
{
    if (scanInProgress_) {
        return;
    }
    setScanInProgress(true);
    statusLabel_->setText(tr("Scan des plugins VST3 en cours..."));

    auto* watcher = new QFutureWatcher<Vst3ScanResult>(this);
    scanWatcher_ = watcher;
    connect(watcher, &QFutureWatcher<Vst3ScanResult>::finished, this, [this, watcher] {
        Vst3ScanResult result = watcher->result();
        plugins_ = std::move(result.plugins);
        refreshPluginList();
        refreshParameters();
        if (!result.error.empty()) {
            statusLabel_->setText(QString::fromStdString(result.error));
        }
        setScanInProgress(false);
        scanWatcher_ = nullptr;
        watcher->deleteLater();
    });

    std::shared_ptr<yaee::Vst3Host> host = host_;
    watcher->setFuture(QtConcurrent::run([host, defaultDirectory, directory]() {
        Vst3ScanResult result;
        if (defaultDirectory) {
            result.plugins = host->scanDefault(&result.error);
        } else {
            result.plugins = host->scanDirectory(directory, &result.error);
        }
        return result;
    }));
}

void Vst3PluginDialog::setScanInProgress(bool inProgress)
{
    scanInProgress_ = inProgress;
    scanDefaultButton_->setEnabled(!inProgress);
    scanDirectoryButton_->setEnabled(!inProgress);
    loadButton_->setEnabled(!inProgress);
    unloadButton_->setEnabled(!inProgress);
}

void Vst3PluginDialog::loadSelected()
{
    const int row = pluginList_->currentRow();
    if (row < 0 || row >= static_cast<int>(plugins_.size())) {
        statusLabel_->setText(tr("Sélectionnez d’abord un plugin VST3."));
        return;
    }

    std::string error;
    if (!host_->load(plugins_[static_cast<std::size_t>(row)], &error)) {
        statusLabel_->setText(QString::fromStdString(error));
        QMessageBox::warning(this, tr("Erreur VST3"), QString::fromStdString(error));
        return;
    }

    const yaee::Vst3PluginInfo loaded = host_->loadedPlugin();
    statusLabel_->setText(tr("Plugin chargé : %1").arg(QString::fromStdString(loaded.name)));
    refreshParameters();
}

void Vst3PluginDialog::unloadPlugin()
{
    host_->unload();
    statusLabel_->setText(tr("Plugin VST3 déchargé."));
    refreshParameters();
}

void Vst3PluginDialog::refreshPluginList()
{
    pluginList_->clear();
    for (std::size_t index = 0; index < plugins_.size(); ++index) {
        const yaee::Vst3PluginInfo& plugin = plugins_[index];
        QString text = QString::fromStdString(plugin.name);
        if (!plugin.vendor.empty()) {
            text += QStringLiteral(" — ") + QString::fromStdString(plugin.vendor);
        }
        if (!plugin.modulePath.empty()) {
            text += QStringLiteral(" (") + QString::fromStdString(plugin.modulePath) + QStringLiteral(")");
        }
        auto* item = new QListWidgetItem(text, pluginList_);
        item->setData(Qt::UserRole, static_cast<int>(index));
        item->setToolTip(QString::fromStdString(plugin.modulePath));
    }
    if (pluginList_->count() > 0) {
        pluginList_->setCurrentRow(0);
    }
    statusLabel_->setText(tr("%1 plugin(s) VST3 trouvé(s).")
                              .arg(static_cast<qulonglong>(plugins_.size())));
}

void Vst3PluginDialog::refreshParameters()
{
    parameterTable_->setRowCount(0);
    if (!host_->isLoaded()) {
        return;
    }

    const std::vector<yaee::Vst3ParameterInfo> parameters = host_->parameters();
    parameterTable_->setRowCount(static_cast<int>(parameters.size()));
    for (std::size_t row = 0; row < parameters.size(); ++row) {
        const yaee::Vst3ParameterInfo& parameter = parameters[row];
        auto* title = new QTableWidgetItem(QString::fromStdString(parameter.title));
        title->setFlags(title->flags() & ~Qt::ItemIsEditable);
        parameterTable_->setItem(static_cast<int>(row), 0, title);

        auto* value = new QDoubleSpinBox(parameterTable_);
        value->setRange(0.0, 1.0);
        value->setDecimals(4);
        value->setSingleStep(0.01);
        value->setValue(parameter.currentNormalizedValue);
        value->setEnabled(!parameter.readOnly && !parameter.hidden);
        QString toolTip = QString::fromStdString(parameter.valueText);
        if (!parameter.units.empty()) {
            toolTip += QStringLiteral(" ") + QString::fromStdString(parameter.units);
        }
        value->setToolTip(toolTip);
        const std::uint32_t parameterId = parameter.id;
        connect(value, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this,
                [this, parameterId](double normalizedValue) {
                    std::string error;
                    if (!host_->setParameter(parameterId, normalizedValue, &error)) {
                        statusLabel_->setText(QString::fromStdString(error));
                    }
                });
        parameterTable_->setCellWidget(static_cast<int>(row), 1, value);

        auto* units = new QTableWidgetItem(QString::fromStdString(parameter.units));
        units->setFlags(units->flags() & ~Qt::ItemIsEditable);
        parameterTable_->setItem(static_cast<int>(row), 2, units);
        auto* id = new QTableWidgetItem(QString::number(parameter.id));
        id->setFlags(id->flags() & ~Qt::ItemIsEditable);
        parameterTable_->setItem(static_cast<int>(row), 3, id);
    }
}
