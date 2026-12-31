#include "MainWindow.h"

#include "HoverPopupButton.h"
#include "WaveformWidget.h"

#include <QAction>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QKeySequence>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QToolButton>
#include <QVBoxLayout>
#include <QToolBar>
#include <QWidget>

#include <cstddef>
#include <algorithm>
#include <string>
#include <utility>

MainWindow::MainWindow(QWidget* parent)
    : QWidget(parent)
{
    const QString darkStyle = QStringLiteral(
        "QToolBar { background-color: #2d2d2d; border: none; spacing: 4px; }"
        "QToolBar QToolButton { color: #e6e6e6; background-color: #2d2d2d; border: none; padding: 4px; }"
        "QToolBar QToolButton:hover { background-color: #0078d7; color: #ffffff; }"
        "QToolBar QToolButton:disabled { color: #707070; }"
        "QToolBar QLabel { color: #e6e6e6; background-color: transparent; }"
        "QLabel { color: #e6e6e6; }"
        "QDoubleSpinBox { background-color: #181818; color: #e6e6e6; border: 1px solid #454545; padding: 2px; }"
        "QPushButton { background-color: #2d2d2d; color: #e6e6e6; border: 1px solid #454545; padding: 4px 10px; }"
        "QPushButton:hover { background-color: #0078d7; }"
        "QMenu { background-color: #232323; color: #e6e6e6; }"
        "QMenu::item { background-color: #232323; color: #e6e6e6; padding: 4px 20px; }"
        "QMenu::item:selected { background-color: #0078d7; color: #ffffff; }");

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    toolBar_ = new QToolBar(tr("Édition"), this);
    toolBar_->setMovable(false);
    toolBar_->setStyleSheet(darkStyle);
    layout->addWidget(toolBar_);

    saveAction_ = new QAction(tr("&Enregistrer..."), this);
    saveAction_->setShortcut(QKeySequence::Save);
    connect(saveAction_, &QAction::triggered, this, [this] { saveFile(); });
    addAction(saveAction_);

    cutAction_ = new QAction(tr("Co&uper"), this);
    cutAction_->setShortcut(QKeySequence::Cut);
    connect(cutAction_, &QAction::triggered, this, [this] {
        undoOps_.push_back({false, {}});
        redoOps_.clear();
        engine_.cut();
        dirty_ = true;
        refresh();
    });
    addAction(cutAction_);

    copyAction_ = new QAction(tr("Cop&ier"), this);
    copyAction_->setShortcut(QKeySequence::Copy);
    connect(copyAction_, &QAction::triggered, this, [this] {
        engine_.copy();
        updateActions();
    });
    addAction(copyAction_);

    pasteAction_ = new QAction(tr("Col&ler"), this);
    pasteAction_->setShortcut(QKeySequence::Paste);
    connect(pasteAction_, &QAction::triggered, this, [this] {
        undoOps_.push_back({false, {}});
        redoOps_.clear();
        engine_.paste();
        dirty_ = true;
        refresh();
    });
    addAction(pasteAction_);

    selectAllAction_ = new QAction(tr("Tout sélectionner"), this);
    selectAllAction_->setShortcut(QKeySequence::SelectAll);
    connect(selectAllAction_, &QAction::triggered, this, [this] {
        if (engine_.hasBuffer()) {
            engine_.setSelection(0, engine_.buffer().frameCount());
            refresh();
        }
    });
    addAction(selectAllAction_);

    auto* normContent = new QWidget(nullptr, Qt::Popup);
    normContent->setStyleSheet(darkStyle);
    auto* normLayout = new QVBoxLayout(normContent);
    auto* normSpinBox = new QDoubleSpinBox(normContent);
    normSpinBox->setRange(-60.0, 0.0);
    normSpinBox->setDecimals(1);
    normSpinBox->setValue(-3.0);
    normSpinBox->setSuffix(QStringLiteral(" dB"));
    normSpinBox->setToolTip(tr("Niveau de crête recherché après normalisation"));
    normLayout->addWidget(new QLabel(tr("Cible :"), normContent));
    normLayout->addWidget(normSpinBox);
    auto* applyButton = new QPushButton(tr("Appliquer"), normContent);
    normLayout->addWidget(applyButton);
    normalizationButton_ = new HoverPopupButton(normContent, tr("Normalisation"), this);
    normalizationButton_->setStyleSheet(darkStyle);
    toolBar_->addWidget(normalizationButton_);
    connect(applyButton, &QPushButton::clicked, this, [this, normSpinBox, normContent] {
        if (engine_.hasBuffer()) {
            undoOps_.push_back({false, {}});
            redoOps_.clear();
            engine_.normalize(static_cast<float>(normSpinBox->value()));
            dirty_ = true;
            refresh();
        }
        normContent->hide();
    });

    auto* limiterMenu = new QMenu();
    limiterMenu->setStyleSheet(darkStyle);
    struct LimiterPreset
    {
        const char* label;
        float thresholdDb;
        float makeupGainDb;
    };
    const LimiterPreset limiterPresets[] = {
        { "Limit -1 dB, gain 0 dB", -1.0F, 0.0F },
        { "Limit -3 dB, gain -2 dB", -3.0F, -2.0F },
        { "Limit -3 dB, gain -1 dB", -3.0F, -1.0F },
        { "Limit -3 dB, gain 0 dB", -3.0F, 0.0F },
    };
    for (const LimiterPreset& preset : limiterPresets) {
        QAction* presetAction = limiterMenu->addAction(tr(preset.label));
        connect(presetAction, &QAction::triggered, this, [this, preset, limiterMenu] {
            emit limiterPresetSelected(preset.thresholdDb, preset.makeupGainDb);
            limiterMenu->hide();
        });
    }
    limiterMenu->addSeparator();
    QAction* disableLimiterAction = limiterMenu->addAction(tr("Désactiver le limiter"));
    connect(disableLimiterAction, &QAction::triggered, this, [this, limiterMenu] {
        emit limiterDisabled();
        limiterMenu->hide();
    });
    limiterHoverButton_ = new HoverPopupButton(limiterMenu, tr("Limiter"), this);
    limiterHoverButton_->setStyleSheet(darkStyle);
    toolBar_->addWidget(limiterHoverButton_);

    auto* compressionButton = new QToolButton(this);
    compressionButton->setText(tr("Compression"));
    compressionButton->setStyleSheet(darkStyle);
    connect(compressionButton, &QToolButton::clicked, this, [this] { emit compressorRequested(); });
    toolBar_->addWidget(compressionButton);

    auto* equalizerButton = new QToolButton(this);
    equalizerButton->setText(tr("EQ graphique"));
    equalizerButton->setStyleSheet(darkStyle);
    connect(equalizerButton, &QToolButton::clicked, this, [this] { emit equalizerRequested(); });
    toolBar_->addWidget(equalizerButton);

    auto* vstButton = new QToolButton(this);
    vstButton->setText(tr("VST"));
    vstButton->setStyleSheet(darkStyle);
    connect(vstButton, &QToolButton::clicked, this, [this] { emit vstRequested(); });
    toolBar_->addWidget(vstButton);

    toolBar_->addSeparator();
    playbackRateSpinBox_ = new QDoubleSpinBox(this);
    playbackRateSpinBox_->setRange(0.25, 4.0);
    playbackRateSpinBox_->setDecimals(2);
    playbackRateSpinBox_->setSingleStep(0.05);
    playbackRateSpinBox_->setValue(1.0);
    playbackRateSpinBox_->setSuffix(QStringLiteral("x"));
    playbackRateSpinBox_->setToolTip(tr("Vitesse de lecture en vue monopiste"));
    playbackRateSpinBox_->setStyleSheet(darkStyle);
    toolBar_->addWidget(new QLabel(tr("Vitesse :"), this));
    toolBar_->addWidget(playbackRateSpinBox_);
    connect(playbackRateSpinBox_, &QDoubleSpinBox::valueChanged, this, [this](double value) {
        emit playbackRateChanged(value);
    });

    waveform_ = new WaveformWidget(this);
    layout->addWidget(waveform_, 1);

    infoLabel_ = new QLabel(tr("Aucun fichier ouvert"), this);
    infoLabel_->setStyleSheet(darkStyle);
    layout->addWidget(infoLabel_);

    connect(waveform_, &WaveformWidget::selectionChanged, this,
            [this](quint64 start, quint64 end) {
                engine_.setSelection(static_cast<std::size_t>(start), static_cast<std::size_t>(end));
                updateActions();
            });
    connect(waveform_, &WaveformWidget::selectionCommitted, this, [this] {
        if (compressorEnabled_ || equalizerEnabled_ || limiterEnabled_ || vstProcessor_) {
            displayBuffer_ = processedBuffer();
            waveform_->setDisplayBuffer(displayBuffer_.isEmpty() ? nullptr : &displayBuffer_);
        }
    });
    connect(waveform_, &WaveformWidget::volumeEnvelopeChanged, this, [this] {
        volumeEnvelope_ = waveform_->volumeEnvelope();
        dirty_ = true;
        emit contentChanged();
    });
    connect(waveform_, &WaveformWidget::zoomRequested, this, [this](int delta, quint64 anchorFrame) {
        emit zoomRequested(delta, anchorFrame);
    });
    connect(waveform_, &WaveformWidget::playheadRequested, this, [this](quint64 frame) {
        emit playheadRequested(frame);
    });
    connect(waveform_, &WaveformWidget::filesDropped, this, [this](const QStringList& paths) {
        emit filesDropped(paths);
    });

    refresh();
}

void MainWindow::setBuffer(const yaee::AudioBuffer& buffer, const QString& name)
{
    const bool contentChanged = name != fileName_
        || buffer.frameCount() != engine_.buffer().frameCount();
    if (!name.isEmpty()) {
        fileName_ = name;
    }
    engine_.setBuffer(buffer);
    volumeEnvelope_ = yaee::makeVolumeEnvelope(buffer.frameCount(), 1.0F);
    dirty_ = false;
    if (contentChanged) {
        undoOps_.clear();
        redoOps_.clear();
        compressorEnabled_ = false;
        equalizerEnabled_ = false;
        limiterEnabled_ = false;
    }
    bufferReloaded_ = true;
    refresh();
}

void MainWindow::applyBuffer(const yaee::AudioBuffer& buffer)
{
    engine_.replaceBuffer(buffer);
    dirty_ = true;
    bufferReloaded_ = true;
    refresh();
}

const yaee::AudioBuffer& MainWindow::buffer() const
{
    return engine_.buffer();
}

yaee::AudioBuffer MainWindow::bufferWithEnvelope() const
{
    const yaee::AudioBuffer source = processedBuffer();
    if (source.isEmpty()) {
        return {};
    }
    std::vector<float> samples = source.samples();
    const std::size_t frames = source.frameCount();
    const std::uint16_t channels = source.channels();
    for (std::size_t frame = 0; frame < frames; ++frame) {
        const float gain = yaee::volumeGainAt(volumeEnvelope_, frame, 1.0F);
        for (std::uint16_t channel = 0; channel < channels; ++channel) {
            samples[frame * channels + channel] *= gain;
        }
    }
    return yaee::AudioBuffer(source.sampleRate(), channels, std::move(samples));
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

void MainWindow::setViewRange(std::size_t startFrame, std::size_t frameCount)
{
    waveform_->setViewRange(startFrame, frameCount);
}

void MainWindow::setCompressor(const yaee::CompressorSettings& settings, bool enabled)
{
    compressorSettings_ = settings;
    compressorEnabled_ = enabled;
    refresh();
}

void MainWindow::setGraphicEq(const yaee::GraphicEq& equalizer, bool enabled)
{
    graphicEq_ = equalizer;
    equalizerEnabled_ = enabled;
    refresh();
}

void MainWindow::setLimiter(const yaee::HardLimiterSettings& settings, bool enabled)
{
    hardLimiterSettings_ = settings;
    limiterEnabled_ = enabled;
    refresh();
}

void MainWindow::setVstProcessor(std::function<yaee::AudioBuffer(const yaee::AudioBuffer&)> processor)
{
    vstProcessor_ = std::move(processor);
    refresh();
}

MainWindow::EffectsState MainWindow::captureEffects() const
{
    EffectsState state;
    state.compressorSettings = compressorSettings_;
    state.compressorEnabled = compressorEnabled_;
    state.graphicEq = graphicEq_;
    state.equalizerEnabled = equalizerEnabled_;
    state.limiterSettings = hardLimiterSettings_;
    state.limiterEnabled = limiterEnabled_;
    state.vstProcessor = vstProcessor_;
    return state;
}

void MainWindow::applyEffects(const EffectsState& state)
{
    compressorSettings_ = state.compressorSettings;
    compressorEnabled_ = state.compressorEnabled;
    graphicEq_ = state.graphicEq;
    equalizerEnabled_ = state.equalizerEnabled;
    hardLimiterSettings_ = state.limiterSettings;
    limiterEnabled_ = state.limiterEnabled;
    vstProcessor_ = state.vstProcessor;
    refresh();
}

void MainWindow::pushEffectsHistory()
{
    undoOps_.push_back({true, captureEffects()});
    redoOps_.clear();
    updateActions();
    emit historyChanged();
}

yaee::AudioBuffer MainWindow::processedBuffer() const
{
    if (!engine_.hasBuffer()) {
        return {};
    }
    const yaee::AudioBuffer& source = engine_.buffer();
    const std::size_t totalFrames = source.frameCount();
    const std::size_t start = engine_.hasSelection() ? engine_.selection().first : 0;
    const std::size_t end = engine_.hasSelection() ? engine_.selection().second : totalFrames;
    const bool anyEffect = compressorEnabled_ || equalizerEnabled_ || limiterEnabled_
        || static_cast<bool>(vstProcessor_);
    if (!anyEffect || end <= start) {
        return source;
    }

    const std::size_t segmentFrames = end - start;
    const std::uint16_t channels = source.channels();
    std::vector<float> segmentSamples(segmentFrames * channels);
    for (std::size_t frame = 0; frame < segmentFrames; ++frame) {
        for (std::uint16_t channel = 0; channel < channels; ++channel) {
            segmentSamples[frame * channels + channel] = source.sample(start + frame, channel);
        }
    }
    yaee::AudioBuffer segment(source.sampleRate(), channels, std::move(segmentSamples));

    if (compressorEnabled_) {
        yaee::Compressor compressor(compressorSettings_);
        segment = compressor.process(segment);
    }
    if (equalizerEnabled_) {
        segment = graphicEq_.process(segment);
    }
    if (vstProcessor_) {
        segment = vstProcessor_(segment);
    }
    if (limiterEnabled_) {
        yaee::HardLimiter limiter(hardLimiterSettings_);
        segment = limiter.process(segment);
    }

    std::vector<float> outputSamples = source.samples();
    for (std::size_t frame = 0; frame < segmentFrames; ++frame) {
        for (std::uint16_t channel = 0; channel < channels; ++channel) {
            outputSamples[(start + frame) * channels + channel] = segment.sample(frame, channel);
        }
    }
    return yaee::AudioBuffer(source.sampleRate(), channels, std::move(outputSamples));
}

QString MainWindow::fileName() const
{
    return fileName_;
}

void MainWindow::undo()
{
    if (!undoOps_.empty() && undoOps_.back().effects) {
        const HistoryOp op = undoOps_.back();
        undoOps_.pop_back();
        redoOps_.push_back({true, captureEffects()});
        applyEffects(op.state);
        return;
    }
    if (!undoOps_.empty()) {
        undoOps_.pop_back();
        redoOps_.push_back({false, {}});
    }
    const std::size_t previousFrames = engine_.buffer().frameCount();
    engine_.undo();
    dirty_ = true;
    bufferReloaded_ = engine_.buffer().frameCount() != previousFrames;
    refresh();
}

void MainWindow::redo()
{
    if (!redoOps_.empty() && redoOps_.back().effects) {
        const HistoryOp op = redoOps_.back();
        redoOps_.pop_back();
        undoOps_.push_back({true, captureEffects()});
        applyEffects(op.state);
        return;
    }
    if (!redoOps_.empty()) {
        redoOps_.pop_back();
        undoOps_.push_back({false, {}});
    }
    const std::size_t previousFrames = engine_.buffer().frameCount();
    engine_.redo();
    dirty_ = true;
    bufferReloaded_ = engine_.buffer().frameCount() != previousFrames;
    refresh();
}

bool MainWindow::canUndo() const
{
    return !undoOps_.empty() || engine_.canUndo();
}

bool MainWindow::canRedo() const
{
    return !redoOps_.empty() || engine_.canRedo();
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
    undoOps_.clear();
    redoOps_.clear();
    compressorEnabled_ = false;
    equalizerEnabled_ = false;
    limiterEnabled_ = false;
    bufferReloaded_ = true;
    emit fileOpened(fileName_);
    refresh();
}

bool MainWindow::saveFile()
{
    if (!engine_.hasBuffer()) {
        return false;
    }

    QString selectedFilter;
    QString path = QFileDialog::getSaveFileName(this,
                                                tr("Enregistrer le fichier audio"),
                                                QString(),
                                                tr("Fichiers WAV (*.wav);;Fichiers MP3 (*.mp3)"),
                                                &selectedFilter);
    if (path.isEmpty()) {
        return false;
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
        return false;
    }
    dirty_ = false;
    return true;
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
    displayBuffer_ = processedBuffer();
    if (bufferReloaded_) {
        waveform_->setBuffer(displayBuffer_.isEmpty() ? nullptr : &displayBuffer_);
        bufferReloaded_ = false;
    } else {
        waveform_->setDisplayBuffer(displayBuffer_.isEmpty() ? nullptr : &displayBuffer_);
    }
    waveform_->setVolumeEnvelope(volumeEnvelope_);
    const auto selection = engine_.selection();
    waveform_->setSelection(selection.first, selection.second);

    if (engine_.hasBuffer()) {
        float peak = 0.0F;
        for (const float sample : displayBuffer_.samples()) {
            peak = std::max(peak, std::abs(sample));
        }
        const QString peakDb = peak > 0.0F
            ? QString::number(20.0 * std::log10(static_cast<double>(peak)), 'f', 1)
            : QStringLiteral("-∞");
        infoLabel_->setText(tr("%1 frames, %2 Hz, %3 channel(s) — crête : %4 dB")
                                .arg(static_cast<qulonglong>(engine_.buffer().frameCount()))
                                .arg(static_cast<qulonglong>(engine_.buffer().sampleRate()))
                                .arg(static_cast<qulonglong>(engine_.buffer().channels()))
                                .arg(peakDb));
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
    const bool notEmpty = hasBuffer && !engine_.buffer().isEmpty();
    saveAction_->setEnabled(hasBuffer);
    cutAction_->setEnabled(hasSelection);
    copyAction_->setEnabled(hasSelection);
    pasteAction_->setEnabled(hasBuffer && engine_.hasClipboard());
    selectAllAction_->setEnabled(notEmpty);
    if (normalizationButton_ != nullptr) {
        normalizationButton_->setEnabled(notEmpty);
    }
    if (limiterHoverButton_ != nullptr) {
        limiterHoverButton_->setEnabled(hasBuffer);
    }
}
