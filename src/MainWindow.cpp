#include "MainWindow.h"

#include "WaveformWidget.h"

#include <QAction>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QKeySequence>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QVBoxLayout>
#include <QToolBar>
#include <QWidget>

#include <cstddef>
#include <algorithm>
#include <string>
#include <utility>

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

    auto* limiterButton = toolBar->addAction(tr("Limiter..."));
    connect(limiterButton, &QAction::triggered, this, [this] { emit limiterRequested(); });
    auto* compressorButton = toolBar->addAction(tr("Compression..."));
    connect(compressorButton, &QAction::triggered, this, [this] { emit compressorRequested(); });
    auto* equalizerButton = toolBar->addAction(tr("Equaliseur 16 bandes..."));
    connect(equalizerButton, &QAction::triggered, this, [this] { emit equalizerRequested(); });
    auto* vstButton = toolBar->addAction(tr("Plugin VST3..."));
    connect(vstButton, &QAction::triggered, this, [this] { emit vstRequested(); });

    connect(waveform_, &WaveformWidget::selectionChanged, this,
            [this](quint64 start, quint64 end) {
                engine_.setSelection(static_cast<std::size_t>(start), static_cast<std::size_t>(end));
                updateActions();
            });
    connect(waveform_, &WaveformWidget::volumeEnvelopeChanged, this, [this] {
        volumeEnvelope_ = waveform_->volumeEnvelope();
        dirty_ = true;
        emit contentChanged();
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

void MainWindow::setBuffer(const yaee::AudioBuffer& buffer, const QString& name)
{
    if (!name.isEmpty()) {
        fileName_ = name;
    }
    engine_.setBuffer(buffer);
    volumeEnvelope_ = yaee::makeVolumeEnvelope(buffer.frameCount(), 1.0F);
    dirty_ = false;
    refresh();
}

void MainWindow::applyBuffer(const yaee::AudioBuffer& buffer)
{
    engine_.replaceBuffer(buffer);
    dirty_ = true;
    refresh();
}

const yaee::AudioBuffer& MainWindow::buffer() const
{
    return engine_.buffer();
}

yaee::AudioBuffer MainWindow::bufferWithEnvelope() const
{
    if (!hasBuffer()) {
        return {};
    }
    std::vector<float> samples = engine_.buffer().samples();
    const std::size_t frames = engine_.buffer().frameCount();
    const std::uint16_t channels = engine_.buffer().channels();
    for (std::size_t frame = 0; frame < frames; ++frame) {
        const float gain = yaee::volumeGainAt(volumeEnvelope_, frame, 1.0F);
        for (std::uint16_t channel = 0; channel < channels; ++channel) {
            samples[frame * channels + channel] *= gain;
        }
    }
    return yaee::AudioBuffer(engine_.buffer().sampleRate(), channels, std::move(samples));
}

bool MainWindow::hasBuffer() const
{
    return engine_.hasBuffer();
}

bool MainWindow::isDirty() const
{
    return dirty_;
}

void MainWindow::setVolumeEnvelope(const std::vector<yaee::VolumePoint>& envelope)
{
    volumeEnvelope_ = envelope;
    fitVolumeEnvelope();
    waveform_->setVolumeEnvelope(volumeEnvelope_);
}

const std::vector<yaee::VolumePoint>& MainWindow::volumeEnvelope() const
{
    return volumeEnvelope_;
}

void MainWindow::setPlayheadFrame(std::size_t frame)
{
    waveform_->setPlayheadFrame(frame);
}

QString MainWindow::fileName() const
{
    return fileName_;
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
    fileName_ = QFileInfo(path).fileName();
    volumeEnvelope_ = yaee::makeVolumeEnvelope(engine_.buffer().frameCount(), 1.0F);
    dirty_ = true;
    emit fileOpened(fileName_);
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
    yaee::EditorEngine output;
    output.setBuffer(bufferWithEnvelope());
    const bool saved = mp3
        ? output.saveMp3(path.toStdString(), &error)
        : output.saveWav(path.toStdString(), &error);
    if (!saved) {
        QMessageBox::warning(this, tr("Erreur"), QString::fromStdString(error));
    }
}

void MainWindow::fitVolumeEnvelope()
{
    const std::size_t frames = engine_.buffer().frameCount();
    if (frames == 0) {
        volumeEnvelope_.clear();
        return;
    }
    if (volumeEnvelope_.empty()) {
        volumeEnvelope_ = yaee::makeVolumeEnvelope(frames, 1.0F);
        return;
    }
    for (yaee::VolumePoint& point : volumeEnvelope_) {
        point.frame = std::min(point.frame, frames);
        point.gain = std::clamp(point.gain, 0.0F, 1.0F);
    }
    std::sort(volumeEnvelope_.begin(), volumeEnvelope_.end(), [](const yaee::VolumePoint& left,
                                                                  const yaee::VolumePoint& right) {
        return left.frame < right.frame;
    });
    if (volumeEnvelope_.front().frame > 0) {
        volumeEnvelope_.insert(volumeEnvelope_.begin(), yaee::VolumePoint{0, volumeEnvelope_.front().gain});
    }
    if (volumeEnvelope_.back().frame < frames) {
        volumeEnvelope_.push_back(yaee::VolumePoint{frames, volumeEnvelope_.back().gain});
    }
}

void MainWindow::refresh()
{
    fitVolumeEnvelope();
    waveform_->setBuffer(engine_.hasBuffer() ? &engine_.buffer() : nullptr);
    waveform_->setVolumeEnvelope(volumeEnvelope_);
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
    emit contentChanged();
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
    normalizeAction_->setEnabled(hasBuffer && !engine_.buffer().isEmpty());
    normalizationSpinBox_->setEnabled(hasBuffer && !engine_.buffer().isEmpty());
}
