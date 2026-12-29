#include "MainWindow.h"

#include "WaveformWidget.h"

#include <QAction>
#include <QFileDialog>
#include <QKeySequence>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QVBoxLayout>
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

    QMenu* fileMenu = menuBar()->addMenu(tr("&Fichier"));
    QAction* openAction = fileMenu->addAction(tr("&Ouvrir..."));
    openAction->setShortcut(QKeySequence::Open);
    connect(openAction, &QAction::triggered, this, [this] { openFile(); });

    saveAction_ = fileMenu->addAction(tr("&Enregistrer..."));
    saveAction_->setShortcut(QKeySequence::Save);
    connect(saveAction_, &QAction::triggered, this, [this] { saveFile(); });

    fileMenu->addSeparator();
    QAction* quitAction = fileMenu->addAction(tr("&Quitter"));
    quitAction->setShortcut(QKeySequence::Quit);
    connect(quitAction, &QAction::triggered, this, &QWidget::close);

    QMenu* editMenu = menuBar()->addMenu(tr("&Édition"));
    cutAction_ = editMenu->addAction(tr("Co&uper"));
    cutAction_->setShortcut(QKeySequence::Cut);
    connect(cutAction_, &QAction::triggered, this, [this] {
        engine_.cut();
        refresh();
    });

    copyAction_ = editMenu->addAction(tr("Cop&ier"));
    copyAction_->setShortcut(QKeySequence::Copy);
    connect(copyAction_, &QAction::triggered, this, [this] {
        engine_.copy();
        updateActions();
    });

    pasteAction_ = editMenu->addAction(tr("Col&ler"));
    pasteAction_->setShortcut(QKeySequence::Paste);
    connect(pasteAction_, &QAction::triggered, this, [this] {
        engine_.paste();
        refresh();
    });

    editMenu->addSeparator();
    undoAction_ = editMenu->addAction(tr("Ann&uler"));
    undoAction_->setShortcut(QKeySequence::Undo);
    connect(undoAction_, &QAction::triggered, this, [this] {
        engine_.undo();
        refresh();
    });

    redoAction_ = editMenu->addAction(tr("Rétabli&r"));
    redoAction_->setShortcut(QKeySequence::Redo);
    connect(redoAction_, &QAction::triggered, this, [this] {
        engine_.redo();
        refresh();
    });

    editMenu->addSeparator();
    selectAllAction_ = editMenu->addAction(tr("Tout sélectionner"));
    selectAllAction_->setShortcut(QKeySequence::SelectAll);
    connect(selectAllAction_, &QAction::triggered, this, [this] {
        if (engine_.hasBuffer()) {
            engine_.setSelection(0, engine_.buffer().frameCount());
            refresh();
        }
    });

    QMenu* effectsMenu = menuBar()->addMenu(tr("&Effets"));
    fadeInAction_ = effectsMenu->addAction(tr("Fondu entran&t"));
    connect(fadeInAction_, &QAction::triggered, this, [this] {
        engine_.fadeIn();
        refresh();
    });

    fadeOutAction_ = effectsMenu->addAction(tr("Fondu sor&tant"));
    connect(fadeOutAction_, &QAction::triggered, this, [this] {
        engine_.fadeOut();
        refresh();
    });

    normalizeAction_ = effectsMenu->addAction(tr("&Normaliser"));
    connect(normalizeAction_, &QAction::triggered, this, [this] {
        engine_.normalize();
        refresh();
    });

    connect(waveform_, &WaveformWidget::selectionChanged, this,
            [this](quint64 start, quint64 end) {
                engine_.setSelection(static_cast<std::size_t>(start), static_cast<std::size_t>(end));
                updateActions();
            });

    refresh();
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
}
