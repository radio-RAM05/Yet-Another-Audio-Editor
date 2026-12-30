#include "Vst3PluginDialog.h"

#include "vst/Vst3EditorView.h"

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
#include <QResizeEvent>
#include <QStackedWidget>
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
    openEditorButton_ = new QPushButton(tr("Interface"), this);
    parametersButton_ = new QPushButton(tr("Paramètres"), this);
    parametersButton_->setEnabled(false);
    buttons->addWidget(scanDefaultButton_);
    buttons->addWidget(scanDirectoryButton_);
    buttons->addWidget(loadButton_);
    buttons->addWidget(unloadButton_);
    buttons->addWidget(openEditorButton_);
    buttons->addWidget(parametersButton_);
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

    detailsStack_ = new QStackedWidget(this);
    detailsStack_->addWidget(parameterTable_);
    editorContainer_ = new QWidget(detailsStack_);
    editorContainer_->setAttribute(Qt::WA_NativeWindow);
    editorContainer_->installEventFilter(this);
    detailsStack_->addWidget(editorContainer_);
    layout->addWidget(detailsStack_, 1);

    statusLabel_ = new QLabel(this);
    statusLabel_->setWordWrap(true);
    layout->addWidget(statusLabel_);

    connect(scanDefaultButton_, &QPushButton::clicked, this, [this] { scanDefault(); });
    connect(scanDirectoryButton_, &QPushButton::clicked, this, [this] { scanDirectory(); });
    connect(loadButton_, &QPushButton::clicked, this, [this] { loadSelected(); });
    connect(unloadButton_, &QPushButton::clicked, this, [this] { unloadPlugin(); });
    connect(openEditorButton_, &QPushButton::clicked, this, [this] { openEditor(); });
    connect(parametersButton_, &QPushButton::clicked, this, [this] { showParameters(); });

    scanDefault();
}

Vst3PluginDialog::~Vst3PluginDialog()
{
    closeEditor();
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
    closeEditor();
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
    openEditorButton_->setEnabled(!inProgress && host_ && host_->isLoaded());
    parametersButton_->setEnabled(false);
}

void Vst3PluginDialog::loadSelected()
{
    const int row = pluginList_->currentRow();
    if (row < 0 || row >= static_cast<int>(plugins_.size())) {
        statusLabel_->setText(tr("Sélectionnez d’abord un plugin VST3."));
        return;
    }

    closeEditor();
    std::string error;
    if (!host_->load(plugins_[static_cast<std::size_t>(row)], &error)) {
        statusLabel_->setText(QString::fromStdString(error));
        QMessageBox::warning(this, tr("Erreur VST3"), QString::fromStdString(error));
        refreshParameters();
        return;
    }

    const yaee::Vst3PluginInfo loaded = host_->loadedPlugin();
    statusLabel_->setText(tr("Plugin chargé : %1").arg(QString::fromStdString(loaded.name)));
    refreshParameters();
}

void Vst3PluginDialog::unloadPlugin()
{
    closeEditor();
    host_->unload();
    statusLabel_->setText(tr("Plugin VST3 déchargé."));
    refreshParameters();
}

void Vst3PluginDialog::openEditor()
{
    if (scanInProgress_) {
        return;
    }
    if (editorView_ && editorView_->isAttached()) {
        detailsStack_->setCurrentWidget(editorContainer_);
        openEditorButton_->setEnabled(false);
        parametersButton_->setEnabled(true);
        return;
    }

    closeEditor();
    std::string error;
    std::shared_ptr<yaee::Vst3EditorView> view = host_->createEditorView(&error);
    if (!view || !view->isValid()) {
        if (error.empty()) {
            error = "Cette interface VST3 n’est pas disponible.";
        }
        statusLabel_->setText(QString::fromStdString(error));
        QMessageBox::warning(this, tr("Interface VST3"), QString::fromStdString(error));
        refreshParameters();
        return;
    }

    editorView_ = std::move(view);
    editorView_->setResizeHandler([this](int width, int height) {
        if (editorContainer_ != nullptr) {
            editorContainer_->resize(width, height);
        }
    });

    int width = 640;
    int height = 480;
    if (!editorView_->size(width, height) || width <= 0 || height <= 0) {
        width = 640;
        height = 480;
    }
    editorContainer_->resize(width, height);
    detailsStack_->setCurrentWidget(editorContainer_);
    editorContainer_->show();

    void* parent = reinterpret_cast<void*>(editorContainer_->winId());
    if (!editorView_->attach(parent, yaee::Vst3EditorView::nativePlatformType(), &error)) {
        statusLabel_->setText(QString::fromStdString(error));
        QMessageBox::warning(this, tr("Interface VST3"), QString::fromStdString(error));
        closeEditor();
        return;
    }

    openEditorButton_->setEnabled(false);
    parametersButton_->setEnabled(true);
    editorContainer_->setFocus();
}

void Vst3PluginDialog::showParameters()
{
    closeEditor();
}

void Vst3PluginDialog::closeEditor()
{
    if (editorView_) {
        editorView_->detach();
        editorView_.reset();
    }
    if (detailsStack_ != nullptr && parameterTable_ != nullptr) {
        detailsStack_->setCurrentWidget(parameterTable_);
    }
    if (openEditorButton_ != nullptr) {
        openEditorButton_->setEnabled(!scanInProgress_ && host_ && host_->isLoaded());
    }
    if (parametersButton_ != nullptr) {
        parametersButton_->setEnabled(false);
    }
}

bool Vst3PluginDialog::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == editorContainer_ && event->type() == QEvent::Resize && editorView_
        && editorView_->isAttached()) {
        const auto* resizeEvent = static_cast<QResizeEvent*>(event);
        editorView_->resize(resizeEvent->size().width(), resizeEvent->size().height());
    }
    return QDialog::eventFilter(watched, event);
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
    const bool loaded = host_->isLoaded();
    const bool editorAttached = editorView_ && editorView_->isAttached();
    if (openEditorButton_ != nullptr) {
        openEditorButton_->setEnabled(!scanInProgress_ && loaded && !editorAttached);
    }
    if (parametersButton_ != nullptr) {
        parametersButton_->setEnabled(editorAttached);
    }
    if (!loaded) {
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
