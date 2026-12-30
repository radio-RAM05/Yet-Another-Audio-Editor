#include "MainWindow.h"

#include "WaveformWidget.h"

#include <QAction>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QKeySequence>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QVBoxLayout>
#include <QToolBar>
#include <QWidget>

#include <cstddef>
#include <string>

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("Yet Another Audio Editor"));
    resize(900, 500);

    auto* central = new QWidget(this);
    auto* layout = new QVBoxLayout(central);
    waveform_ = new WaveformWidget(central);
    infoLabel_ = new QLabel(tr("Aucun fichier ouvert"), central);
    layout->addWidget(waveform_);
    layout->addWidget(infoLabel_);
    setCentralWidget(central);

    auto* toolBar = addToolBar(tr("Édition"));
    toolBar->setMovable(false);
    openAction_ = toolBar->addAction(tr("&Ouvrir..."));
    openAction_->setShortcut(QKeySequence::Open);
    connect(openAction_, &QAction::triggered, this, [this] { openFile(); });

    saveAction_ = toolBar->addAction(tr("&Enregistrer..."));
    saveAction_->setShortcut(QKeySequence::Save);
    connect(saveAction_, &QAction::triggered, this, [this] { saveFile(); });
    toolBar->addSeparator();

    cutAction_ = toolBar->addAction(tr("Co&uper"));
    cutAction_->setShortcut(QKeySequence::Cut);
    connect(cutAction_, &QAction::triggered, this, [this] {
        engine_.cut();
        dirty_ = true;
        refresh();
    });

    copyAction_ = toolBar->addAction(tr("Cop&ier"));
    copyAction_->setShortcut(QKeySequence::Copy);
    connect(copyAction_, &QAction::triggered, this, [this] {
        engine_.copy();
        updateActions();
    });

    pasteAction_ = toolBar->addAction(tr("Col&ler"));
    pasteAction_->setShortcut(QKeySequence::Paste);
    connect(pasteAction_, &QAction::triggered, this, [this] {
        engine_.paste();
        dirty_ = true;
        refresh();
    });

    toolBar->addSeparator();
    undoAction_ = toolBar->addAction(tr("Ann&uler"));
    undoAction_->setShortcut(QKeySequence::Undo);
    connect(undoAction_, &QAction::triggered, this, [this] { undo(); });

    redoAction_ = toolBar->addAction(tr("Rétabli&r"));
    redoAction_->setShortcut(QKeySequence::Redo);
    connect(redoAction_, &QAction::triggered, this, [this] { redo(); });

    toolBar->addSeparator();
    selectAllAction_ = toolBar->addAction(tr("Tout sélectionner"));
    selectAllAction_->setShortcut(QKeySequence::SelectAll);
    connect(selectAllAction_, &QAction::triggered, this, [this] {
        if (engine_.hasBuffer()) {
            engine_.setSelection(0, engine_.buffer().frameCount());
            refresh();
        }
    });

    toolBar->addSeparator();
    fadeInAction_ = toolBar->addAction(tr("Fondu entran&t"));
    connect(fadeInAction_, &QAction::triggered, this, [this] {
        engine_.fadeIn();
        dirty_ = true;
        refresh();
    });

    fadeOutAction_ = toolBar->addAction(tr("Fondu sor&tant"));
    connect(fadeOutAction_, &QAction::triggered, this, [this] {
        engine_.fadeOut();
        dirty_ = true;
        refresh();
    });

    normalizationSpinBox_ = new QDoubleSpinBox(this);
    normalizationSpinBox_->setRange(-60.0, 0.0);
    normalizationSpinBox_->setDecimals(1);
    normalizationSpinBox_->setValue(-3.0);
    normalizationSpinBox_->setSuffix(QStringLiteral(" dB"));
    normalizationSpinBox_->setToolTip(tr("Niveau de crête recherché après normalisation"));
    toolBar->addWidget(new QLabel(tr("Cible :"), this));
    toolBar->addWidget(normalizationSpinBox_);
    normalizeAction_ = toolBar->addAction(tr("&Normaliser"));
    connect(normalizeAction_, &QAction::triggered, this, [this] {
        engine_.normalize(static_cast<float>(normalizationSpinBox_->value()));
        dirty_ = true;
        refresh();
    });

    connect(waveform_, &WaveformWidget::selectionChanged, this,
            [this](quint64 start, quint64 end) {
                engine_.setSelection(static_cast<std::size_t>(start), static_cast<std::size_t>(end));
                updateActions();
            });

    refresh();
}

void MainWindow::setEmbedded(bool embedded)
{
    menuBar()->setVisible(!embedded);
    if (embedded) {
        openAction_->setShortcut(QKeySequence());
        undoAction_->setShortcut(QKeySequence());
        redoAction_->setShortcut(QKeySequence());
    } else {
        openAction_->setShortcut(QKeySequence::Open);
        undoAction_->setShortcut(QKeySequence::Undo);
        redoAction_->setShortcut(QKeySequence::Redo);
    }
}

void MainWindow::setBuffer(const yaee::AudioBuffer& buffer)
{
    engine_.setBuffer(buffer);
    dirty_ = false;
    refresh();
}

const yaee::AudioBuffer& MainWindow::buffer() const
{
    return engine_.buffer();
}

bool MainWindow::hasBuffer() const
{
    return engine_.hasBuffer();
}

bool MainWindow::isDirty() const
{
    return dirty_;
}

void MainWindow::undo()
{
    engine_.undo();
    dirty_ = true;
    refresh();
}

void MainWindow::redo()
{
    engine_.redo();
    dirty_ = true;
    refresh();
}

bool MainWindow::canUndo() const
{
    return engine_.canUndo();
}

bool MainWindow::canRedo() const
{
    return engine_.canRedo();
}

void MainWindow::openFile()
{
    QString selectedFilter;
    const QString path = QFileDialog::getOpenFileName(this,
                                                      tr("Ouvrir un fichier audio"),
                                                      QString(),
                                                      tr("Fichiers audio (*.wav *.mp3);;Fichiers WAV (*.wav);;Fichiers MP3 (*.mp3)"),
                                                      &selectedFilter);
    if (path.isEmpty()) {
        return;
    }

    const bool wavExtension = path.endsWith(QStringLiteral(".wav"), Qt::CaseInsensitive);
    const bool mp3Extension = path.endsWith(QStringLiteral(".mp3"), Qt::CaseInsensitive);
    const bool mp3 = mp3Extension
        || (!wavExtension && selectedFilter.contains(QStringLiteral("MP3"), Qt::CaseInsensitive));

    std::string error;
    const bool loaded = mp3
        ? engine_.loadMp3(path.toStdString(), &error)
        : engine_.loadWav(path.toStdString(), &error);
    if (!loaded) {
        QMessageBox::warning(this, tr("Erreur"), QString::fromStdString(error));
        return;
    }
    dirty_ = true;
    refresh();
}

void MainWindow::saveFile()
{
    if (!engine_.hasBuffer()) {
        return;
    }

    QString selectedFilter;
    QString path = QFileDialog::getSaveFileName(this,
                                                tr("Enregistrer le fichier audio"),
                                                QString(),
                                                tr("Fichiers WAV (*.wav);;Fichiers MP3 (*.mp3)"),
                                                &selectedFilter);
    if (path.isEmpty()) {
        return;
    }

    const bool wavExtension = path.endsWith(QStringLiteral(".wav"), Qt::CaseInsensitive);
    const bool mp3Extension = path.endsWith(QStringLiteral(".mp3"), Qt::CaseInsensitive);
    const bool mp3 = mp3Extension
        || (!wavExtension && selectedFilter.contains(QStringLiteral("MP3"), Qt::CaseInsensitive));
    if (!wavExtension && !mp3Extension) {
        path += mp3 ? QStringLiteral(".mp3") : QStringLiteral(".wav");
    }

    std::string error;
    const bool saved = mp3
        ? engine_.saveMp3(path.toStdString(), &error)
        : engine_.saveWav(path.toStdString(), &error);
    if (!saved) {
        QMessageBox::warning(this, tr("Erreur"), QString::fromStdString(error));
    }
}

void MainWindow::refresh()
{
    waveform_->setBuffer(engine_.hasBuffer() ? &engine_.buffer() : nullptr);
    const auto selection = engine_.selection();
    waveform_->setSelection(selection.first, selection.second);

    if (engine_.hasBuffer()) {
        infoLabel_->setText(tr("%1 frames, %2 Hz, %3 channel(s)")
                                .arg(static_cast<qulonglong>(engine_.buffer().frameCount()))
                                .arg(static_cast<qulonglong>(engine_.buffer().sampleRate()))
                                .arg(static_cast<qulonglong>(engine_.buffer().channels())));
    } else {
        infoLabel_->setText(tr("Aucun fichier ouvert"));
    }
    updateActions();
    emit historyChanged();
}

void MainWindow::updateActions()
{
    const bool hasBuffer = engine_.hasBuffer();
    const bool hasSelection = engine_.hasSelection();
    saveAction_->setEnabled(hasBuffer);
    cutAction_->setEnabled(hasSelection);
    copyAction_->setEnabled(hasSelection);
    pasteAction_->setEnabled(hasBuffer && engine_.hasClipboard());
    undoAction_->setEnabled(engine_.canUndo());
    redoAction_->setEnabled(engine_.canRedo());
    selectAllAction_->setEnabled(hasBuffer && !engine_.buffer().isEmpty());
    fadeInAction_->setEnabled(hasBuffer && !engine_.buffer().isEmpty());
    fadeOutAction_->setEnabled(hasBuffer && !engine_.buffer().isEmpty());
    normalizeAction_->setEnabled(hasBuffer && !engine_.buffer().isEmpty());
    normalizationSpinBox_->setEnabled(hasBuffer && !engine_.buffer().isEmpty());
}
