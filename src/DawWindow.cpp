#include "DawWindow.h"

#include "AppSettingsDialog.h"
#include "ClipLane.h"
#include "EffectDialogs.h"
#include "FileListWidget.h"
#include "LimiterDialog.h"
#include "MainWindow.h"
#include "TimelineRuler.h"
#include "VuMeterWidget.h"
#include "audio/AudioDevices.h"
#include "audio/EditorEngine.h"
#include "audio/PlaybackEngine.h"
#include "audio/RecordEngine.h"

#ifdef YAEE_HAS_VST3
#include "Vst3PluginDialog.h"
#include "vst/Vst3Host.h"
#endif

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QColor>
#include <QComboBox>
#include <QCursor>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QFutureWatcher>
#include <QIcon>
#include <QKeySequence>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPalette>
#include <QPainter>
#include <QPixmap>
#include <QProgressDialog>
#include <QPushButton>
#include <QRect>
#include <QScrollArea>
#include <QSettings>
#include <QSlider>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTabWidget>
#include <QStyle>
#include <QTimer>
#include <QToolBar>
#include <QVBoxLayout>
#include <QWidget>
#include <QtConcurrent/QtConcurrentRun>

#include <algorithm>
#include <exception>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace {

constexpr int headerWidth = 240;

QPalette dawPalette()
{
    QPalette palette;
    palette.setColor(QPalette::Window, QColor(35, 35, 35));
    palette.setColor(QPalette::WindowText, QColor(230, 230, 230));
    palette.setColor(QPalette::Base, QColor(24, 24, 24));
    palette.setColor(QPalette::Text, QColor(230, 230, 230));
    palette.setColor(QPalette::Button, QColor(45, 45, 45));
    palette.setColor(QPalette::ButtonText, QColor(230, 230, 230));
    palette.setColor(QPalette::Highlight, QColor(0, 120, 215));
    palette.setColor(QPalette::HighlightedText, Qt::white);
    return palette;
}

QIcon recordIcon()
{
    QPixmap pixmap(16, 16);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(220, 50, 50));
    painter.drawEllipse(2, 2, 12, 12);
    return QIcon(pixmap);
}

}

DawWindow::DawWindow(QWidget* parent)
    : QMainWindow(parent)
{
    setWindowTitle(QStringLiteral("Yet Another Audio Editor — DAW"));
    resize(1200, 700);
#ifdef YAEE_HAS_VST3
    vst3Host_ = std::make_shared<yaee::Vst3Host>();
#endif
    setPalette(dawPalette());
    QApplication::setPalette(dawPalette());

    auto* central = new QWidget(this);
    auto* outerLayout = new QHBoxLayout(central);
    auto* mainLayout = new QVBoxLayout;
    outerLayout->addLayout(mainLayout, 1);
    auto* transportWidget = new QWidget(this);
    auto* transportLayout = new QHBoxLayout(transportWidget);

    playButton_ = new QPushButton(tr("Lecture"), transportWidget);
    playButton_->setIcon(style()->standardIcon(QStyle::SP_MediaPlay));
    connect(playButton_, &QPushButton::clicked, this, [this] { togglePlay(); });
    transportLayout->addWidget(playButton_);

    auto* stopButton = new QPushButton(tr("Stop"), transportWidget);
    stopButton->setIcon(style()->standardIcon(QStyle::SP_MediaStop));
    connect(stopButton, &QPushButton::clicked, this, [this] { stopPlayback(); });
    transportLayout->addWidget(stopButton);

    recordButton_ = new QPushButton(tr("Enregistrer"), transportWidget);
    recordButton_->setIcon(recordIcon());
#ifdef YAEE_HAS_PORTAUDIO
    recordEngine_ = new yaee::RecordEngine();
#endif
    recordButton_->setEnabled(recordEngine_ != nullptr);
    recordButton_->setToolTip(recordEngine_ != nullptr
        ? tr("Démarrer ou arrêter l’enregistrement audio.")
        : tr("Installez PortAudio pour activer l’enregistrement."));
    connect(recordButton_, &QPushButton::clicked, this, [this] { toggleRecording(); });
    transportLayout->addWidget(recordButton_);

    playAction_ = new QAction(tr("Lecture / Pause"), this);
    playAction_->setShortcut(QKeySequence(Qt::Key_Space));
    connect(playAction_, &QAction::triggered, this, [this] { togglePlay(); });
    addAction(playAction_);

    stopAction_ = new QAction(tr("Arrêt"), this);
    stopAction_->setShortcut(QKeySequence(Qt::Key_Escape));
    connect(stopAction_, &QAction::triggered, this, [this] { stopPlayback(); });
    addAction(stopAction_);

    recordAction_ = new QAction(tr("Enregistrer"), this);
    recordAction_->setShortcut(QKeySequence(Qt::Key_R));
    recordAction_->setEnabled(recordEngine_ != nullptr);
    connect(recordAction_, &QAction::triggered, this, [this] { toggleRecording(); });
    addAction(recordAction_);

    splitClipAction_ = new QAction(tr("Diviser le clip"), this);
    splitClipAction_->setIcon(style()->standardIcon(QStyle::SP_FileDialogNewFolder));
    splitClipAction_->setToolTip(tr("Diviser le clip sélectionné à la tête de lecture"));
    splitClipAction_->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+S")));
    connect(splitClipAction_, &QAction::triggered, this, [this] { splitSelectedClip(); });
    addAction(splitClipAction_);

    deleteClipAction_ = new QAction(tr("Supprimer le clip"), this);
    deleteClipAction_->setIcon(style()->standardIcon(QStyle::SP_DialogCancelButton));
    deleteClipAction_->setToolTip(tr("Supprimer le clip sélectionné"));
    deleteClipAction_->setShortcut(QKeySequence::Delete);
    connect(deleteClipAction_, &QAction::triggered, this, [this] { deleteSelectedClip(); });
    addAction(deleteClipAction_);

    limiterAction_ = new QAction(tr("Limiter..."), this);
    limiterAction_->setIcon(style()->standardIcon(QStyle::SP_DialogApplyButton));
    limiterAction_->setToolTip(tr("Régler le limiter et ses préréglages"));
    limiterAction_->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+L")));
    connect(limiterAction_, &QAction::triggered, this, [this] { openLimiter(); });
    addAction(limiterAction_);

    viewModeAction_ = new QAction(tr("Vue monopiste"), this);
    viewModeAction_->setCheckable(true);
    viewModeAction_->setToolTip(tr("Basculer entre les vues monopiste et multipiste"));
    connect(viewModeAction_, &QAction::triggered, this, [this] { toggleViewMode(); });
    addAction(viewModeAction_);

    loopCheckBox_ = new QCheckBox(tr("Boucle"), transportWidget);
    transportLayout->addWidget(loopCheckBox_);

    const int transportControlsWidth = transportLayout->sizeHint().width();
    transportLayout->addStretch(1);
    timeCounter_ = new QLabel(QStringLiteral("00:00.000"), transportWidget);
    QFont counterFont = timeCounter_->font();
    counterFont.setPointSize(20);
    counterFont.setBold(true);
    timeCounter_->setFont(counterFont);
    timeCounter_->setAlignment(Qt::AlignCenter);
    timeCounter_->setMinimumWidth(220);
    transportLayout->addWidget(timeCounter_, 0, Qt::AlignCenter);
    transportLayout->addStretch(1);
    auto* counterRightSpacer = new QWidget(transportWidget);
    counterRightSpacer->setFixedWidth(transportControlsWidth);
    transportLayout->addWidget(counterRightSpacer);

    initializeAudioDevices();

    auto* scrollArea = new QScrollArea(central);
    scrollArea->setWidgetResizable(true);
    auto* tracksContainer = new QWidget(scrollArea);
    tracksLayout_ = new QVBoxLayout(tracksContainer);
    scrollArea->setWidget(tracksContainer);
    mainLayout->addWidget(scrollArea, 1);

    vuMeter_ = new VuMeterWidget(this);
    vuMeter_->setFixedWidth(42);

    meterTimer_ = new QTimer(this);
    meterTimer_->setInterval(50);
    connect(meterTimer_, &QTimer::timeout, this, [this] { updateVuMeter(); });
    meterTimer_->start();

    multiTrackView_ = central;
    viewStack_ = new QStackedWidget(this);
    viewStack_->addWidget(multiTrackView_);
    singleTrackView_ = new MainWindow(viewStack_);
    connect(singleTrackView_, &MainWindow::historyChanged, this, [this] {
        updateUndoActions();
        updateSaveActions();
    });
    connect(singleTrackView_, &MainWindow::contentChanged, this, [this] {
        onSingleTrackContentChanged();
    });
    connect(singleTrackView_, &MainWindow::fileOpened, this, [this](const QString& name) {
        onSingleTrackFileOpened(name);
    });
    connect(singleTrackView_, &MainWindow::limiterPresetSelected, this,
            [this](float thresholdDb, float makeupGainDb) {
                applyLimiterPreset(thresholdDb, makeupGainDb);
            });
    connect(singleTrackView_, &MainWindow::limiterDisabled, this, [this] {
        disableLimiter();
    });
    connect(singleTrackView_, &MainWindow::compressorRequested, this, [this] {
        openCompressorDialog();
    });
    connect(singleTrackView_, &MainWindow::equalizerRequested, this, [this] {
        openEqualizerDialog();
    });
    connect(singleTrackView_, &MainWindow::vstRequested, this, [this] {
        openVstDialog();
    });
    connect(singleTrackView_, &MainWindow::zoomRequested, this, [this](int delta, quint64 anchorFrame) {
        zoomTimeline(delta, anchorFrame);
    });
    connect(singleTrackView_, &MainWindow::playheadRequested, this, [this](quint64 frame) {
        requestPlayhead(static_cast<std::size_t>(frame));
    });
    connect(singleTrackView_, &MainWindow::filesDropped, this, [this](const QStringList& paths) {
        if (paths.size() == 1) {
            importFileToSingleTrack(paths.first());
        } else {
            importFilesToLibrary(paths);
            if (!paths.isEmpty()) {
                importFileToSingleTrack(paths.first());
            }
        }
    });
    connect(singleTrackView_, &MainWindow::playbackRateChanged, this, [this](double rate) {
        monopistePlaybackRate_ = rate;
    });
    viewStack_->addWidget(singleTrackView_);
    
    ruler_ = new TimelineRuler(this);
    connect(ruler_, &TimelineRuler::zoomRequested, this, &DawWindow::zoomTimeline);
    
    auto* windowCentral = new QWidget(this);
    auto* windowLayout = new QHBoxLayout(windowCentral);
    windowLayout->setContentsMargins(0, 0, 0, 0);
    windowLayout->setSpacing(0);
    windowLayout->addWidget(createSidePanel());
    auto* rightLayout = new QVBoxLayout;
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->setSpacing(0);
    auto* rulerRow = new QHBoxLayout;
    rulerRow->setContentsMargins(0, 0, 0, 0);
    auto* rulerSpacer = new QWidget(this);
    rulerSpacer->setFixedWidth(headerWidth);
    rulerRow->addWidget(rulerSpacer);
    rulerRow->addWidget(ruler_, 1);
    rightLayout->addLayout(rulerRow);
    auto* viewsRow = new QHBoxLayout;
    viewsRow->setContentsMargins(0, 0, 0, 0);
    viewsRow->setSpacing(0);
    viewsRow->addWidget(viewStack_, 1);
    viewsRow->addWidget(vuMeter_);
    rightLayout->addLayout(viewsRow, 1);
    rightLayout->addWidget(transportWidget);
    windowLayout->addLayout(rightLayout, 1);
    setCentralWidget(windowCentral);

    playTimer_ = new QTimer(this);
    playTimer_->setInterval(30);
    connect(playTimer_, &QTimer::timeout, this, [this] { advancePlayhead(); });

    QMenu* fileMenu = menuBar()->addMenu(tr("&Fichier"));
    importAction_ = fileMenu->addAction(tr("&Importer audio..."));
    importAction_->setShortcut(QKeySequence::Open);
    connect(importAction_, &QAction::triggered, this, [this] { importAudio(); });

    closeFileAction_ = fileMenu->addAction(tr("&Fermer le clip"));
    closeFileAction_->setShortcut(QKeySequence(QStringLiteral("Ctrl+W")));
    connect(closeFileAction_, &QAction::triggered, this, [this] { closeCurrentFile(); });

    saveClipAction_ = fileMenu->addAction(tr("Sauver le clip..."));
    saveClipAction_->setShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+C")));
    connect(saveClipAction_, &QAction::triggered, this, [this] { saveClip(); });

    saveMixAction_ = fileMenu->addAction(tr("Sauver le mixage..."));
    saveMixAction_->setShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+M")));
    connect(saveMixAction_, &QAction::triggered, this, [this] { saveMix(); });

    saveSelectionAction_ = fileMenu->addAction(tr("Sauver la sélection..."));
    saveSelectionAction_->setShortcut(QKeySequence(QStringLiteral("Ctrl+Alt+S")));
    connect(saveSelectionAction_, &QAction::triggered, this, [this] { saveSelection(); });

    QAction* addAudioAction = fileMenu->addAction(tr("Ajouter une &piste audio"));
    connect(addAudioAction, &QAction::triggered, this, [this] { addAudioTrack(); });

    QAction* addMidiAction = fileMenu->addAction(tr("Ajouter une piste &MIDI"));
    connect(addMidiAction, &QAction::triggered, this, [this] { addMidiTrack(); });

    settingsAction_ = fileMenu->addAction(tr("Réglages..."));
    settingsAction_->setShortcut(QKeySequence(QStringLiteral("Ctrl+,")));
    connect(settingsAction_, &QAction::triggered, this, [this] { openSettings(); });

    fileMenu->addSeparator();
    quitAction_ = fileMenu->addAction(tr("&Quitter"));
    quitAction_->setShortcut(QKeySequence::Quit);
    connect(quitAction_, &QAction::triggered, this, &QWidget::close);

    QMenu* editMenu = menuBar()->addMenu(tr("&Édition"));
    undoAction_ = editMenu->addAction(tr("Ann&uler"));
    undoAction_->setShortcut(QKeySequence::Undo);
    connect(undoAction_, &QAction::triggered, this, [this] { undo(); });
    redoAction_ = editMenu->addAction(tr("Rétabli&r"));
    redoAction_->setShortcut(QKeySequence::Redo);
    connect(redoAction_, &QAction::triggered, this, [this] { redo(); });
    editMenu->addSeparator();
    editMenu->addAction(viewModeAction_);

    QMenu* pluginsMenu = menuBar()->addMenu(tr("&Plugins"));
    QAction* vst3Action = pluginsMenu->addAction(tr("Plugins &VST3..."));
    connect(vst3Action, &QAction::triggered, this, [this] {
        openVstDialog();
    });

    importAction_->setIcon(style()->standardIcon(QStyle::SP_DialogOpenButton));
    importAction_->setToolTip(tr("Importer un fichier audio"));
    recordAction_->setIcon(recordIcon());
    recordAction_->setToolTip(tr("Démarrer ou arrêter l’enregistrement audio"));
    saveClipAction_->setIcon(style()->standardIcon(QStyle::SP_DialogSaveButton));
    saveClipAction_->setToolTip(tr("Sauver le clip sélectionné"));
    saveMixAction_->setIcon(style()->standardIcon(QStyle::SP_DialogSaveButton));
    saveMixAction_->setToolTip(tr("Sauver le mixage complet"));
    saveSelectionAction_->setIcon(style()->standardIcon(QStyle::SP_DialogSaveButton));
    saveSelectionAction_->setToolTip(tr("Sauver la zone sélectionnée"));
    settingsAction_->setIcon(style()->standardIcon(QStyle::SP_FileDialogDetailedView));
    settingsAction_->setToolTip(tr("Ouvrir les réglages de l’application"));
    undoAction_->setIcon(style()->standardIcon(QStyle::SP_ArrowBack));
    undoAction_->setToolTip(tr("Annuler la dernière modification"));
    redoAction_->setIcon(style()->standardIcon(QStyle::SP_ArrowForward));
    redoAction_->setToolTip(tr("Rétablir la modification annulée"));

    auto* editToolBar = addToolBar(tr("Outils audio"));
    editToolBar->setObjectName(QStringLiteral("audioToolsToolBar"));
    editToolBar->setMovable(false);
    editToolBar->setIconSize(QSize(20, 20));
    editToolBar->addAction(importAction_);
    editToolBar->addAction(recordAction_);
    editToolBar->addAction(splitClipAction_);
    editToolBar->addAction(deleteClipAction_);
    editToolBar->addAction(undoAction_);
    editToolBar->addAction(redoAction_);
    editToolBar->addSeparator();
    editToolBar->addAction(saveClipAction_);
    editToolBar->addAction(saveMixAction_);
    editToolBar->addAction(saveSelectionAction_);
    editToolBar->addSeparator();
    editToolBar->addAction(limiterAction_);
    editToolBar->addAction(settingsAction_);
    editToolBar->addSeparator();
    editToolBar->addAction(viewModeAction_);

    const QString menuStyle = QStringLiteral(
        "QMenuBar { background-color: #232323; color: #e6e6e6; }"
        "QMenuBar::item { background-color: #232323; color: #e6e6e6; }"
        "QMenuBar::item:selected { background-color: #0078d7; color: #ffffff; }"
        "QMenu { background-color: #232323; color: #e6e6e6; }"
        "QMenu::item { background-color: #232323; color: #e6e6e6; }"
        "QMenu::item:selected { background-color: #0078d7; color: #ffffff; }");
    qApp->setStyleSheet(menuStyle);
    menuBar()->setPalette(dawPalette());
    fileMenu->setPalette(dawPalette());
    editMenu->setPalette(dawPalette());
    pluginsMenu->setPalette(dawPalette());

    session_.addAudioTrack(QStringLiteral("Piste 1").toStdString());
    session_.addAudioTrack(QStringLiteral("Piste 2").toStdString());
    session_.clearHistory();
    rebuildTracks();
    loadSettings();
    singleTrackView_->setLimiter(monopisteLimiterSettings_, monopisteLimiterEnabled_);
    singleTrackView_->setCompressor(compressorSettings_, compressorEnabled_);
    singleTrackView_->setGraphicEq(graphicEq_, equalizerEnabled_);
    updateMonopisteVst();
    viewStack_->setCurrentWidget(singleTrackView_);
    viewModeAction_->setChecked(true);
    viewModeAction_->setText(tr("Vue multipiste"));
    importAction_->setEnabled(!importInProgress_);
    updateUndoActions();
    updateSaveActions();
    refreshFileList();
    refreshActivePluginsList();
    statusBar()->showMessage(tr("Ouvrez un fichier audio en vue monopiste."));
}

DawWindow::~DawWindow()
{
#ifdef YAEE_HAS_PORTAUDIO
    delete playbackEngine_;
    delete recordEngine_;
#endif
#ifdef YAEE_HAS_VST3
    vst3Host_.reset();
#endif
}

void DawWindow::initializeAudioDevices()
{
    inputDeviceIndex_ = -1;
    outputDeviceIndex_ = -1;
#ifdef YAEE_HAS_PORTAUDIO
    try {
        inputDeviceIndex_ = yaee::AudioDevices::defaultInput();
        outputDeviceIndex_ = yaee::AudioDevices::defaultOutput();
    } catch (const std::exception& exception) {
        statusBar()->showMessage(QString::fromStdString(exception.what()));
    }
#else
    statusBar()->showMessage(tr("Installez PortAudio pour activer la sélection des périphériques."));
#endif
}

void DawWindow::importAudio()
{
    if (viewStack_ != nullptr && viewStack_->currentWidget() == singleTrackView_) {
        singleTrackView_->openFile();
        return;
    }
    if (importInProgress_) {
        statusBar()->showMessage(tr("Import en cours..."));
        return;
    }

    QString selectedFilter;
    const QString path = QFileDialog::getOpenFileName(this,
                                                      tr("Importer un fichier audio"),
                                                      QString(),
                                                      tr("Fichiers audio (*.wav *.mp3);;Fichiers WAV (*.wav);;Fichiers MP3 (*.mp3)"),
                                                      &selectedFilter);
    if (path.isEmpty()) {
        return;
    }

    const std::size_t startFrame = playheadFrame_;
    importInProgress_ = true;
    importAction_->setEnabled(false);
    const std::uint32_t targetRate = session_.contentDurationFrames() == 0 ? 0 : session_.sampleRate();
    loadFilesAsync({path}, targetRate, [this, startFrame](std::vector<AudioImportResult> results) {
        importInProgress_ = false;
        importAction_->setEnabled(true);
        if (results.empty() || !results[0].loaded || !results[0].buffer) {
            const QString message = results.empty() || results[0].error.empty()
                ? tr("Impossible d’importer ce fichier.")
                : QString::fromStdString(results[0].error);
            statusBar()->showMessage(message);
            QMessageBox::warning(this, tr("Erreur"), message);
            return;
        }
        AudioImportResult& result = results[0];

        std::uint64_t trackId = selectedTrackId_;
        yaee::Track* selectedTrack = session_.track(trackId);
        if (selectedTrack == nullptr || selectedTrack->type != yaee::TrackType::Audio) {
            trackId = 0;
            for (const yaee::Track& track : session_.tracks()) {
                if (track.type == yaee::TrackType::Audio) {
                    trackId = track.id;
                    break;
                }
            }
            if (trackId == 0) {
                trackId = session_.addAudioTrack("Piste audio");
            }
        }

        LoadedAudioFile libraryFile;
        libraryFile.id = nextFileId_++;
        libraryFile.name = QString::fromStdString(result.name);
        libraryFile.buffer = *result.buffer;
        if (result.mixBuffer) {
            libraryFile.mixBuffer = std::make_shared<yaee::AudioBuffer>(*result.mixBuffer);
        }
        libraryFile.waveform = std::move(result.waveform);
        libraryFile.volumeEnvelope = yaee::makeVolumeEnvelope(libraryFile.buffer.frameCount(), 1.0F);
        loadedFiles_.push_back(std::move(libraryFile));
        currentFileIndex_ = static_cast<int>(loadedFiles_.size()) - 1;
        refreshFileList();

        const std::size_t fileIndex = loadedFiles_.size() - 1;
        if (!addFileToMix(fileIndex, trackId, startFrame)) {
            QMessageBox::warning(this, tr("Erreur"), tr("Impossible d’ajouter le clip à cette piste."));
            return;
        }
        selectedTrackId_ = trackId;
        rebuildTracks();
        statusBar()->showMessage(tr("Clip importé."));
    });
}

void DawWindow::closeCurrentFile()
{
    if (viewStack_ == nullptr || viewStack_->currentWidget() != singleTrackView_) {
        statusBar()->showMessage(tr("Basculez en vue monopiste pour fermer un clip."));
        return;
    }
    if (singleTrackView_ == nullptr || !singleTrackView_->hasBuffer()) {
        return;
    }

    if (singleTrackView_->isDirty()) {
        QMessageBox box(QMessageBox::Warning, tr("Fermer le clip"),
                        tr("« %1 » a été modifié. Sauvegarder les modifications ?")
                            .arg(singleTrackView_->fileName()),
                        QMessageBox::NoButton, this);
        QPushButton* saveButton = box.addButton(tr("Sauver"), QMessageBox::AcceptRole);
        box.addButton(tr("Fermer sans sauver"), QMessageBox::DestructiveRole);
        QPushButton* cancelButton = box.addButton(tr("Annuler"), QMessageBox::RejectRole);
        box.exec();
        if (box.clickedButton() == cancelButton || box.clickedButton() == nullptr) {
            return;
        }
        if (box.clickedButton() == saveButton && !singleTrackView_->saveFile()) {
            return;
        }
    }

    if (currentFileIndex_ >= 0 && currentFileIndex_ < static_cast<int>(loadedFiles_.size())) {
        loadedFiles_.erase(loadedFiles_.begin() + currentFileIndex_);
    }
    loadingFile_ = true;
    singleTrackView_->setBuffer(yaee::AudioBuffer());
    loadingFile_ = false;
    if (loadedFiles_.empty()) {
        currentFileIndex_ = -1;
    } else {
        currentFileIndex_ = std::min(currentFileIndex_, static_cast<int>(loadedFiles_.size()) - 1);
        const auto& file = loadedFiles_[currentFileIndex_];
        loadingFile_ = true;
        singleTrackView_->setBuffer(file.buffer, file.name);
        singleTrackView_->setVolumeEnvelope(file.volumeEnvelope);
        loadingFile_ = false;
    }
    viewStartFrame_ = 0;
    timelineZoom_ = 1.0;
    refreshFileList();
    updateTimelineView();
    updateSaveActions();
    statusBar()->showMessage(tr("Clip fermé."));
}

void DawWindow::addAudioTrack()
{
    session_.addAudioTrack("Piste audio");
    rebuildTracks();
}

void DawWindow::addMidiTrack()
{
    session_.addMidiTrack("Piste MIDI");
    rebuildTracks();
}

void DawWindow::splitSelectedClip()
{
    yaee::Track* track = session_.track(selectedTrackId_);
    if (track == nullptr) {
        return;
    }
    const auto clip = std::find_if(track->clips.begin(), track->clips.end(), [this](const yaee::AudioClip& item) {
        return item.id == selectedClipId_;
    });
    if (clip == track->clips.end()
        || playheadFrame_ <= clip->startFrame
        || playheadFrame_ - clip->startFrame >= yaee::audioClipLength(*clip)) {
        statusBar()->showMessage(tr("Placez la tête de lecture à l’intérieur du clip sélectionné."));
        return;
    }
    if (session_.splitClip(selectedTrackId_, selectedClipId_, playheadFrame_)) {
        refreshClipLanes();
        statusBar()->showMessage(tr("Clip divisé."));
    }
}

void DawWindow::deleteSelectedClip()
{
    if (selectedClipId_ == 0 || !session_.removeClip(selectedTrackId_, selectedClipId_)) {
        return;
    }
    selectedClipId_ = 0;
    hasSelection_ = false;
    refreshClipLanes();
    statusBar()->showMessage(tr("Clip supprimé."));
}

void DawWindow::undo()
{
    if (viewStack_ != nullptr && viewStack_->currentWidget() == singleTrackView_) {
        singleTrackView_->undo();
        return;
    }
    if (!session_.undo()) {
        return;
    }
    if (playing_) {
        stopPlayback();
    }
    selectedTrackId_ = 0;
    selectedClipId_ = 0;
    hasSelection_ = false;
    rebuildTracks();
    refreshPlayhead();
    statusBar()->showMessage(tr("Dernière modification annulée."));
}

void DawWindow::redo()
{
    if (viewStack_ != nullptr && viewStack_->currentWidget() == singleTrackView_) {
        singleTrackView_->redo();
        return;
    }
    if (!session_.redo()) {
        return;
    }
    if (playing_) {
        stopPlayback();
    }
    selectedTrackId_ = 0;
    selectedClipId_ = 0;
    hasSelection_ = false;
    rebuildTracks();
    refreshPlayhead();
    statusBar()->showMessage(tr("Modification rétablie."));
}

void DawWindow::updateUndoActions()
{
    const bool multiTrack = viewStack_ == nullptr || viewStack_->currentWidget() == multiTrackView_;
    const bool canUndo = multiTrack ? session_.canUndo()
        : (singleTrackView_ != nullptr && singleTrackView_->canUndo());
    const bool canRedo = multiTrack ? session_.canRedo()
        : (singleTrackView_ != nullptr && singleTrackView_->canRedo());
    if (undoAction_ != nullptr) {
        undoAction_->setEnabled(canUndo);
    }
    if (redoAction_ != nullptr) {
        redoAction_->setEnabled(canRedo);
    }
}

void DawWindow::removeTrack(std::uint64_t trackId)
{
    if (!session_.removeTrack(trackId)) {
        return;
    }
    if (selectedTrackId_ == trackId) {
        selectedTrackId_ = 0;
        selectedClipId_ = 0;
    }
    rebuildTracks();
}

void DawWindow::toggleViewMode()
{
    if (viewStack_ == nullptr || multiTrackView_ == nullptr || singleTrackView_ == nullptr) {
        return;
    }
    if (recording_) {
        statusBar()->showMessage(tr("Arrêtez l’enregistrement avant de changer de vue."));
        return;
    }

    if (viewStack_->currentWidget() == multiTrackView_) {
        if (playing_) {
            stopPlayback();
        }
        viewStartFrame_ = 0;
        timelineZoom_ = 1.0;
        if (currentFileIndex_ >= 0 && currentFileIndex_ < static_cast<int>(loadedFiles_.size())) {
            const auto& file = loadedFiles_[currentFileIndex_];
            loadingFile_ = true;
            singleTrackView_->setBuffer(file.buffer, file.name);
            singleTrackView_->setVolumeEnvelope(file.volumeEnvelope);
            loadingFile_ = false;
            if (ruler_ != nullptr) {
                ruler_->setDurationFrames(file.buffer.frameCount());
                ruler_->setSampleRate(file.buffer.sampleRate());
                ruler_->setPlayheadFrame(playheadFrame_);
            }
        } else {
            singleTrackView_->setBuffer(yaee::AudioBuffer());
            if (ruler_ != nullptr) {
                ruler_->setDurationFrames(0);
            }
        }
        viewStack_->setCurrentWidget(singleTrackView_);
        viewModeAction_->setChecked(true);
        viewModeAction_->setText(tr("Vue multipiste"));
        importAction_->setEnabled(!importInProgress_);
        updateUndoActions();
        updateSaveActions();
        updateTimelineView();
        statusBar()->showMessage(tr("Vue monopiste."));
        return;
    }

    if (!applySingleTrackView()) {
        return;
    }
    viewStartFrame_ = 0;
    timelineZoom_ = 1.0;
    viewStack_->setCurrentWidget(multiTrackView_);
    viewModeAction_->setChecked(false);
    viewModeAction_->setText(tr("Vue monopiste"));
    importAction_->setEnabled(!importInProgress_);
    rebuildTracks();
    updateUndoActions();
    if (ruler_ != nullptr) {
        ruler_->setDurationFrames(durationFrames());
        ruler_->setSampleRate(session_.sampleRate());
        ruler_->setPlayheadFrame(playheadFrame_);
    }
    statusBar()->showMessage(tr("Vue multipiste."));
}

bool DawWindow::applySingleTrackView()
{
    if (singleTrackView_ == nullptr || !singleTrackView_->isDirty() || !singleTrackView_->hasBuffer()) {
        return true;
    }

    if (currentFileIndex_ >= 0 && currentFileIndex_ < static_cast<int>(loadedFiles_.size())) {
        auto& file = loadedFiles_[currentFileIndex_];
        file.buffer = singleTrackView_->buffer();
        file.waveform = yaee::computeAudioPeaks(file.buffer);
        file.volumeEnvelope = singleTrackView_->volumeEnvelope();
        refreshFileList();
    }
    return true;
}

void DawWindow::openLimiter()
{
    LimiterDialog dialog(limiterSettings_, limiterEnabled_, this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    limiterSettings_ = dialog.settings();
    limiterEnabled_ = dialog.enabled();
    statusBar()->showMessage(tr("Réglages du limiter appliqués."));
}

void DawWindow::applyLimiterPreset(float limitDb, float boostDb)
{
    monopisteLimiterSettings_.limitDb = limitDb;
    monopisteLimiterSettings_.boostDb = boostDb;
    monopisteLimiterSettings_.releaseMs = 100.0F;
    monopisteLimiterEnabled_ = true;
    if (singleTrackView_ != nullptr) {
        singleTrackView_->pushEffectsHistory();
        singleTrackView_->setLimiter(monopisteLimiterSettings_, true);
    }
    QSettings settings(QStringLiteral("YetAnotherAudioEditor"), QStringLiteral("YetAnotherAudioEditor"));
    settings.setValue(QStringLiteral("monopiste/limiter/enabled"), true);
    settings.setValue(QStringLiteral("monopiste/limiter/limitDb"), limitDb);
    settings.setValue(QStringLiteral("monopiste/limiter/boostDb"), boostDb);
    settings.sync();
    statusBar()->showMessage(tr("Hard limiter activé : limite %1 dB, boost %2 dB")
                                 .arg(limitDb, 0, 'f', 1)
                                 .arg(boostDb, 0, 'f', 1));
}

void DawWindow::disableLimiter()
{
    monopisteLimiterEnabled_ = false;
    if (singleTrackView_ != nullptr) {
        singleTrackView_->pushEffectsHistory();
        singleTrackView_->setLimiter(monopisteLimiterSettings_, false);
    }
    QSettings settings(QStringLiteral("YetAnotherAudioEditor"), QStringLiteral("YetAnotherAudioEditor"));
    settings.setValue(QStringLiteral("monopiste/limiter/enabled"), false);
    settings.sync();
    statusBar()->showMessage(tr("Hard limiter désactivé."));
}

void DawWindow::updateMonopisteVst()
{
    if (singleTrackView_ == nullptr) {
        return;
    }
#ifdef YAEE_HAS_VST3
    if (vst3Host_ != nullptr && vst3Host_->isLoaded()) {
        monopisteVstActive_ = true;
        singleTrackView_->setVstProcessor([this](const yaee::AudioBuffer& input) {
            yaee::AudioBuffer output;
            std::string error;
            if (!vst3Host_->processAudio(input, output, &error)) {
                return input;
            }
            return output;
        });
        return;
    }
#endif
    monopisteVstActive_ = false;
    singleTrackView_->setVstProcessor(nullptr);
}

void DawWindow::openSettings()
{
    std::vector<ShortcutBinding> bindings;
    bindings.push_back({tr("Importer audio"), importAction_});
    bindings.push_back({tr("Sauver le clip"), saveClipAction_});
    bindings.push_back({tr("Sauver le mixage"), saveMixAction_});
    bindings.push_back({tr("Sauver la sélection"), saveSelectionAction_});
    bindings.push_back({tr("Diviser le clip"), splitClipAction_});
    bindings.push_back({tr("Supprimer le clip"), deleteClipAction_});
    bindings.push_back({tr("Annuler"), undoAction_});
    bindings.push_back({tr("Rétablir"), redoAction_});
    bindings.push_back({tr("Limiter"), limiterAction_});
    bindings.push_back({tr("Lecture / Pause"), playAction_});
    bindings.push_back({tr("Arrêt"), stopAction_});
    bindings.push_back({tr("Enregistrer"), recordAction_});
    bindings.push_back({tr("Réglages"), settingsAction_});
    bindings.push_back({tr("Quitter"), quitAction_});

    AppSettingsDialog dialog(inputDeviceIndex_, outputDeviceIndex_, bindings, this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    inputDeviceIndex_ = dialog.inputDeviceIndex();
    outputDeviceIndex_ = dialog.outputDeviceIndex();

    QSettings settings(QStringLiteral("YetAnotherAudioEditor"), QStringLiteral("YetAnotherAudioEditor"));
    settings.setValue(QStringLiteral("audio/inputDevice"), inputDeviceIndex_);
    settings.setValue(QStringLiteral("audio/outputDevice"), outputDeviceIndex_);
    for (const ShortcutBinding& binding : bindings) {
        if (binding.action != nullptr) {
            settings.setValue(QStringLiteral("shortcuts/") + binding.name,
                              binding.action->shortcut().toString());
        }
    }
    settings.sync();
    statusBar()->showMessage(tr("Réglages appliqués."));
}

void DawWindow::loadSettings()
{
    QSettings settings(QStringLiteral("YetAnotherAudioEditor"), QStringLiteral("YetAnotherAudioEditor"));
    inputDeviceIndex_ = settings.value(QStringLiteral("audio/inputDevice"), inputDeviceIndex_).toInt();
    outputDeviceIndex_ = settings.value(QStringLiteral("audio/outputDevice"), outputDeviceIndex_).toInt();
    limiterEnabled_ = settings.value(QStringLiteral("limiter/enabled"), limiterEnabled_).toBool();
    limiterSettings_.thresholdDb = settings.value(QStringLiteral("limiter/current/thresholdDb"),
                                                  limiterSettings_.thresholdDb).toFloat();
    limiterSettings_.ratio = settings.value(QStringLiteral("limiter/current/ratio"), limiterSettings_.ratio).toFloat();
    limiterSettings_.attackMs = settings.value(QStringLiteral("limiter/current/attackMs"),
                                                limiterSettings_.attackMs).toFloat();
    limiterSettings_.releaseMs = settings.value(QStringLiteral("limiter/current/releaseMs"),
                                                 limiterSettings_.releaseMs).toFloat();
    limiterSettings_.makeupGainDb = settings.value(QStringLiteral("limiter/current/makeupGainDb"),
                                                    limiterSettings_.makeupGainDb).toFloat();
    monopisteLimiterEnabled_ = settings.value(QStringLiteral("monopiste/limiter/enabled"),
                                              monopisteLimiterEnabled_).toBool();
    monopisteLimiterSettings_.limitDb = settings.value(QStringLiteral("monopiste/limiter/limitDb"),
                                                       monopisteLimiterSettings_.limitDb).toFloat();
    monopisteLimiterSettings_.boostDb = settings.value(QStringLiteral("monopiste/limiter/boostDb"),
                                                       monopisteLimiterSettings_.boostDb).toFloat();

    const std::vector<std::pair<QString, QAction*>> actions = {
        {tr("Importer audio"), importAction_},
        {tr("Sauver le clip"), saveClipAction_},
        {tr("Sauver le mixage"), saveMixAction_},
        {tr("Sauver la sélection"), saveSelectionAction_},
        {tr("Diviser le clip"), splitClipAction_},
        {tr("Supprimer le clip"), deleteClipAction_},
        {tr("Annuler"), undoAction_},
        {tr("Rétablir"), redoAction_},
        {tr("Limiter"), limiterAction_},
        {tr("Lecture / Pause"), playAction_},
        {tr("Arrêt"), stopAction_},
        {tr("Enregistrer"), recordAction_},
        {tr("Réglages"), settingsAction_},
        {tr("Quitter"), quitAction_},
    };
    for (const auto& entry : actions) {
        if (entry.second == nullptr) {
            continue;
        }
        const QString key = QStringLiteral("shortcuts/") + entry.first;
        if (settings.contains(key)) {
            entry.second->setShortcut(QKeySequence::fromString(settings.value(key).toString()));
        }
    }
}

void DawWindow::updateSaveActions()
{
    const bool singleTrack = viewStack_ != nullptr && viewStack_->currentWidget() == singleTrackView_;
    if (closeFileAction_ != nullptr) {
        closeFileAction_->setEnabled(singleTrack && singleTrackView_ != nullptr
                                     && singleTrackView_->hasBuffer());
    }
    if (saveClipAction_ != nullptr) {
        saveClipAction_->setEnabled(singleTrack ? (singleTrackView_ != nullptr && singleTrackView_->hasBuffer())
                                                : selectedClipId_ != 0);
    }
    if (saveMixAction_ != nullptr) {
        saveMixAction_->setEnabled(!singleTrack && session_.contentDurationFrames() > 0);
    }
    if (saveSelectionAction_ != nullptr) {
        saveSelectionAction_->setEnabled(!singleTrack && hasSelection_);
    }
    if (splitClipAction_ != nullptr) {
        splitClipAction_->setEnabled(!singleTrack && selectedClipId_ != 0);
    }
    if (deleteClipAction_ != nullptr) {
        deleteClipAction_->setEnabled(!singleTrack && selectedClipId_ != 0);
    }
}

yaee::AudioBuffer DawWindow::renderClip(const yaee::AudioClip& clip) const
{
    const std::size_t frames = yaee::audioClipLength(clip);
    const std::uint16_t channels = clip.buffer.channels();
    if (frames == 0 || channels == 0 || clip.buffer.sampleRate() == 0) {
        return {};
    }

    std::vector<float> samples(frames * channels);
    for (std::size_t frame = 0; frame < frames; ++frame) {
        const std::size_t sourceFrame = clip.sourceOffsetFrames + frame;
        if (sourceFrame >= clip.buffer.frameCount()) {
            break;
        }
        const float gain = yaee::volumeGainAt(clip.volumeEnvelope, sourceFrame, clip.gain);
        for (std::uint16_t channel = 0; channel < channels; ++channel) {
            const float sample = clip.buffer.sample(sourceFrame, channel) * gain;
            samples[frame * channels + channel] = limiterEnabled_
                ? sample : std::clamp(sample, -1.0F, 1.0F);
        }
    }
    yaee::AudioBuffer result(clip.buffer.sampleRate(), channels, std::move(samples));
    if (limiterEnabled_) {
        yaee::Limiter limiter(limiterSettings_);
        return limiter.process(result);
    }
    return result;
}

yaee::AudioBuffer DawWindow::renderMix(std::size_t startFrame, std::size_t endFrame) const
{
    if (endFrame <= startFrame || session_.sampleRate() == 0) {
        return {};
    }
    const std::size_t frames = endFrame - startFrame;
    std::vector<float> mix(frames * 2U, 0.0F);
    bool anySolo = false;
    for (const yaee::Track& track : session_.tracks()) {
        if (track.solo) {
            anySolo = true;
            break;
        }
    }

    for (const yaee::Track& track : session_.tracks()) {
        if (track.muted || (anySolo && !track.solo)) {
            continue;
        }
        for (const yaee::AudioClip& clip : track.clips) {
            const std::size_t clipLength = yaee::audioClipLength(clip);
            const std::size_t clipEnd = clip.startFrame + clipLength;
            const std::size_t intersectionStart = std::max(startFrame, clip.startFrame);
            const std::size_t intersectionEnd = std::min(endFrame, clipEnd);
            for (std::size_t current = intersectionStart; current < intersectionEnd; ++current) {
                const std::size_t sourceFrame = clip.sourceOffsetFrames + (current - clip.startFrame);
                if (sourceFrame >= clip.buffer.frameCount()) {
                    continue;
                }
                float leftSample = 0.0F;
                float rightSample = 0.0F;
                if (clip.buffer.channels() == 1) {
                    leftSample = clip.buffer.sample(sourceFrame, 0);
                    rightSample = leftSample;
                } else {
                    leftSample = clip.buffer.sample(sourceFrame, 0);
                    rightSample = clip.buffer.sample(sourceFrame, 1);
                }
                const float gain = yaee::volumeGainAt(clip.volumeEnvelope, sourceFrame, clip.gain)
                    * track.volume;
                const float leftPan = track.pan <= 0.0F ? 1.0F : 1.0F - track.pan;
                const float rightPan = track.pan >= 0.0F ? 1.0F : 1.0F + track.pan;
                const std::size_t outputFrame = current - startFrame;
                mix[outputFrame * 2U] += leftSample * gain * leftPan;
                mix[outputFrame * 2U + 1U] += rightSample * gain * rightPan;
            }
        }
    }
    if (!limiterEnabled_) {
        for (float& sample : mix) {
            sample = std::clamp(sample, -1.0F, 1.0F);
        }
    }
    yaee::AudioBuffer result(session_.sampleRate(), 2, std::move(mix));
    if (limiterEnabled_) {
        yaee::Limiter limiter(limiterSettings_);
        return limiter.process(result);
    }
    return result;
}

void DawWindow::saveAudio(yaee::AudioBuffer buffer, const QString& suggestedName)
{
    if (buffer.isEmpty()) {
        QMessageBox::warning(this, tr("Sauvegarde"), tr("Il n’y a aucun audio à sauvegarder."));
        return;
    }

    QString selectedFilter;
    QString path = QFileDialog::getSaveFileName(this, tr("Sauver l’audio"), suggestedName,
                                                tr("Fichiers WAV (*.wav);;Fichiers MP3 (*.mp3)"), &selectedFilter);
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

    yaee::EditorEngine engine;
    engine.setBuffer(std::move(buffer));
    std::string error;
    const bool saved = mp3 ? engine.saveMp3(path.toStdString(), &error)
                           : engine.saveWav(path.toStdString(), &error);
    if (!saved) {
        QMessageBox::warning(this, tr("Erreur"), QString::fromStdString(error));
        return;
    }
    statusBar()->showMessage(tr("Audio sauvegardé : %1").arg(path));
}

void DawWindow::saveClip()
{
    if (viewStack_ != nullptr && viewStack_->currentWidget() == singleTrackView_) {
        singleTrackView_->saveFile();
        return;
    }
    const yaee::Track* track = session_.track(selectedTrackId_);
    if (track == nullptr) {
        return;
    }
    const auto clip = std::find_if(track->clips.begin(), track->clips.end(), [this](const yaee::AudioClip& item) {
        return item.id == selectedClipId_;
    });
    if (clip == track->clips.end()) {
        QMessageBox::warning(this, tr("Sauvegarde"), tr("Sélectionnez d’abord un clip."));
        return;
    }
    saveAudio(renderClip(*clip), QString::fromStdString(clip->name));
}

void DawWindow::saveMix()
{
    const std::size_t duration = session_.contentDurationFrames();
    if (duration == 0) {
        QMessageBox::warning(this, tr("Sauvegarde"), tr("Il n’y a aucun mixage à sauvegarder."));
        return;
    }
    saveAudio(renderMix(0, duration), tr("mixage"));
}

void DawWindow::saveSelection()
{
    if (!hasSelection_) {
        QMessageBox::warning(this, tr("Sauvegarde"),
                             tr("Sélectionnez une zone avec Maj + glisser de la souris."));
        return;
    }
    saveAudio(renderMix(selectionStartFrame_, selectionEndFrame_), tr("selection"));
}

void DawWindow::rebuildTracks()
{
    while (tracksLayout_->count() > 0) {
        QLayoutItem* item = tracksLayout_->takeAt(0);
        if (item->widget() != nullptr) {
            item->widget()->hide();
            item->widget()->deleteLater();
        }
        delete item;
    }
    lanes_.clear();

    ruler_->setDurationFrames(durationFrames());
    ruler_->setSampleRate(session_.sampleRate());
    ruler_->setPlayheadFrame(playheadFrame_);

    for (yaee::Track& track : session_.tracks()) {
        auto* row = new QWidget;
        auto* rowLayout = new QHBoxLayout(row);
        rowLayout->setContentsMargins(0, 0, 0, 0);

        auto* header = new QWidget(row);
        header->setFixedWidth(headerWidth);
        auto* headerLayout = new QVBoxLayout(header);
        headerLayout->addWidget(new QLabel(QString::fromStdString(track.name), header));
        headerLayout->addWidget(new QLabel(track.type == yaee::TrackType::Audio ? tr("Audio") : tr("MIDI"), header));

        auto* toggleLayout = new QHBoxLayout;
        auto* muteBox = new QCheckBox(tr("Muet"), header);
        muteBox->setChecked(track.muted);
        auto* soloBox = new QCheckBox(tr("Solo"), header);
        soloBox->setChecked(track.solo);
        toggleLayout->addWidget(muteBox);
        toggleLayout->addWidget(soloBox);
        headerLayout->addLayout(toggleLayout);

        auto* volumeSlider = new QSlider(Qt::Horizontal, header);
        volumeSlider->setRange(0, 200);
        volumeSlider->setValue(static_cast<int>(track.volume * 100.0F));
        volumeSlider->setToolTip(tr("Volume"));
        headerLayout->addWidget(new QLabel(tr("Volume"), header));
        headerLayout->addWidget(volumeSlider);

        auto* panSlider = new QSlider(Qt::Horizontal, header);
        panSlider->setRange(-100, 100);
        panSlider->setValue(static_cast<int>(track.pan * 100.0F));
        panSlider->setToolTip(tr("Panoramique"));
        headerLayout->addWidget(new QLabel(tr("Panoramique"), header));
        headerLayout->addWidget(panSlider);

        auto* removeButton = new QPushButton(tr("Supprimer"), header);
        headerLayout->addWidget(removeButton);
        rowLayout->addWidget(header);

        auto* lane = new ClipLane(row);
        rowLayout->addWidget(lane, 1);
        tracksLayout_->addWidget(row);
        lanes_.push_back(lane);

        lane->setTrack(&track);
        lane->setDurationFrames(durationFrames());
        lane->setFramesPerTick(framesPerTick());
        lane->setPlayheadFrame(playheadFrame_);

        const std::uint64_t trackId = track.id;
        connect(muteBox, &QCheckBox::toggled, this, [this, trackId](bool checked) {
            session_.setTrackMuted(trackId, checked);
            updateUndoActions();
        });
        connect(soloBox, &QCheckBox::toggled, this, [this, trackId](bool checked) {
            session_.setTrackSolo(trackId, checked);
            updateUndoActions();
        });
        connect(volumeSlider, &QSlider::valueChanged, this, [this, trackId](int value) {
            session_.setTrackVolume(trackId, value / 100.0F);
            updateUndoActions();
        });
        connect(panSlider, &QSlider::valueChanged, this, [this, trackId](int value) {
            session_.setTrackPan(trackId, value / 100.0F);
            updateUndoActions();
        });
        connect(removeButton, &QPushButton::clicked, this, [this, trackId] { removeTrack(trackId); });
        connect(lane, &ClipLane::clipSelected, this, [this](quint64 trackId, quint64 clipId) {
            selectedTrackId_ = trackId;
            selectedClipId_ = clipId;
            statusBar()->showMessage(clipId == 0 ? tr("Aucune sélection") : tr("Clip sélectionné"));
            updateSaveActions();
        });
        connect(lane, &ClipLane::playheadRequested, this, [this](quint64 frame) {
            requestPlayhead(static_cast<std::size_t>(frame));
        });
        connect(lane, &ClipLane::selectionChanged, this, [this](quint64 trackId, quint64 clipId,
                                                                 quint64 startFrame, quint64 endFrame) {
            updateSelection(trackId, clipId, static_cast<std::size_t>(startFrame),
                            static_cast<std::size_t>(endFrame));
        });
        connect(lane, &ClipLane::clipMoved, this, [this](quint64 sourceTrackId, quint64 clipId, quint64 startFrame) {
            const quint64 detectedTrackId = trackIdAtGlobalPosition(QCursor::pos());
            const quint64 targetTrackId = detectedTrackId == 0 ? sourceTrackId : detectedTrackId;
            const yaee::Track* targetTrack = session_.track(targetTrackId);
            if (targetTrack == nullptr || targetTrack->type != yaee::TrackType::Audio) {
                statusBar()->showMessage(tr("Déposez le clip sur une piste audio."));
                return;
            }

            const yaee::Track* sourceTrack = session_.track(sourceTrackId);
            if (sourceTrack == nullptr) {
                return;
            }
            const auto sourceClip = std::find_if(sourceTrack->clips.begin(), sourceTrack->clips.end(),
                                                  [clipId](const yaee::AudioClip& clip) {
                return clip.id == clipId;
            });
            if (sourceClip == sourceTrack->clips.end()) {
                return;
            }
            if (sourceTrackId == targetTrackId
                && sourceClip->startFrame == static_cast<std::size_t>(startFrame)) {
                return;
            }
            if (!session_.moveClip(sourceTrackId, clipId, targetTrackId,
                                   static_cast<std::size_t>(startFrame))) {
                statusBar()->showMessage(tr("Impossible de déplacer ce clip."));
                return;
            }

            selectedTrackId_ = targetTrackId;
            selectedClipId_ = clipId;
            const std::vector<yaee::Track>& tracks = session_.tracks();
            for (std::size_t index = 0; index < lanes_.size() && index < tracks.size(); ++index) {
                lanes_[index]->setSelectedClipId(tracks[index].id == targetTrackId ? clipId : 0);
            }
            updateTimelineView();
            updateUndoActions();
            statusBar()->showMessage(sourceTrackId == targetTrackId
                ? tr("Clip déplacé.")
                : tr("Clip déplacé vers une autre piste."));
        });
        connect(lane, &ClipLane::clipSplitRequested, this, [this](quint64 trackId, quint64 clipId, quint64 frame) {
            if (!session_.splitClip(trackId, clipId, static_cast<std::size_t>(frame))) {
                statusBar()->showMessage(tr("Impossible de diviser ce clip à cet endroit."));
                return;
            }
            selectedTrackId_ = trackId;
            selectedClipId_ = clipId;
            refreshClipLanes();
            statusBar()->showMessage(tr("Clip divisé."));
        });
        connect(lane, &ClipLane::clipDeleteRequested, this, [this](quint64 trackId, quint64 clipId) {
            if (!session_.removeClip(trackId, clipId)) {
                return;
            }
            if (selectedClipId_ == clipId) {
                selectedClipId_ = 0;
            }
            refreshClipLanes();
            statusBar()->showMessage(tr("Clip supprimé."));
        });
        connect(lane, &ClipLane::clipTrimmed, this, [this](quint64 trackId, quint64 clipId,
                                                           quint64 startFrame, quint64 lengthFrames) {
            if (!session_.trimClip(trackId, clipId, static_cast<std::size_t>(startFrame),
                                   static_cast<std::size_t>(lengthFrames))) {
                statusBar()->showMessage(tr("Impossible de rogner ce clip."));
                refreshClipLanes();
                return;
            }
            selectedTrackId_ = trackId;
            selectedClipId_ = clipId;
            refreshClipLanes();
            statusBar()->showMessage(tr("Bords du clip ajustés."));
        });
        connect(lane, &ClipLane::clipVolumePointAdded, this, [this](quint64 trackId, quint64 clipId,
                                                                    quint64 sourceFrame, float gain) {
            if (!session_.addClipVolumePoint(trackId, clipId, static_cast<std::size_t>(sourceFrame), gain)) {
                statusBar()->showMessage(tr("Impossible d’ajouter ce point d’enveloppe."));
                return;
            }
            selectedTrackId_ = trackId;
            selectedClipId_ = clipId;
            refreshClipLanes();
            statusBar()->showMessage(tr("Cliquez sur la ligne d’enveloppe pour ajouter un point."));
        });
        connect(lane, &ClipLane::clipVolumePointChanged, this, [this](quint64 trackId, quint64 clipId,
                                                                      quint64 pointIndex, quint64 sourceFrame, float gain) {
            if (!session_.moveClipVolumePoint(trackId, clipId, static_cast<std::size_t>(pointIndex),
                                              static_cast<std::size_t>(sourceFrame), gain)) {
                statusBar()->showMessage(tr("Impossible de modifier ce point d’enveloppe."));
                refreshClipLanes();
                return;
            }
            refreshClipLanes();
            statusBar()->showMessage(tr("Enveloppe de volume modifiée."));
        });
        connect(lane, &ClipLane::filesDropped, this, [this, trackId](const QStringList& paths, quint64 frame) {
            importFilesToTrack(paths, trackId, static_cast<std::size_t>(frame));
        });
        connect(lane, &ClipLane::fileIdDropped, this, [this, trackId](quint64 fileId, quint64 frame) {
            onFileIdDropped(fileId, trackId, static_cast<std::size_t>(frame));
        });
    }
    tracksLayout_->addStretch();
    updateTimelineView();
    updateSaveActions();
    updateUndoActions();
}

void DawWindow::updateSelection(std::uint64_t trackId, std::uint64_t clipId, std::size_t startFrame,
                                std::size_t endFrame)
{
    selectedTrackId_ = trackId;
    selectedClipId_ = clipId;
    selectionStartFrame_ = std::min(startFrame, endFrame);
    selectionEndFrame_ = std::max(startFrame, endFrame);
    hasSelection_ = selectionEndFrame_ > selectionStartFrame_;
    const std::vector<yaee::Track>& tracks = session_.tracks();
    for (std::size_t index = 0; index < lanes_.size() && index < tracks.size(); ++index) {
        if (tracks[index].id == trackId) {
            lanes_[index]->setSelection(selectionStartFrame_, selectionEndFrame_);
        } else {
            lanes_[index]->setSelection(0, 0);
        }
    }
    updateSaveActions();
}

void DawWindow::refreshClipLanes()
{
    const std::size_t duration = durationFrames();
    ruler_->setDurationFrames(duration);
    const std::vector<yaee::Track>& tracks = session_.tracks();
    for (std::size_t index = 0; index < lanes_.size() && index < tracks.size(); ++index) {
        lanes_[index]->setTrack(&tracks[index]);
        lanes_[index]->setDurationFrames(duration);
        lanes_[index]->setFramesPerTick(framesPerTick());
        lanes_[index]->setPlayheadFrame(playheadFrame_);
        lanes_[index]->setSelectedClipId(tracks[index].id == selectedTrackId_ ? selectedClipId_ : 0);
        if (tracks[index].id == selectedTrackId_ && hasSelection_) {
            lanes_[index]->setSelection(selectionStartFrame_, selectionEndFrame_);
        } else {
            lanes_[index]->setSelection(0, 0);
        }
    }
    updateTimelineView();
    updateSaveActions();
    updateUndoActions();
}

std::uint64_t DawWindow::trackIdAtGlobalPosition(const QPoint& position) const
{
    const std::vector<yaee::Track>& tracks = session_.tracks();
    const std::size_t count = std::min(lanes_.size(), tracks.size());
    for (std::size_t index = 0; index < count; ++index) {
        QWidget* row = lanes_[index]->parentWidget();
        QWidget* widget = row == nullptr ? lanes_[index] : row;
        const QRect geometry(widget->mapToGlobal(QPoint(0, 0)), widget->size());
        if (geometry.contains(position)) {
            return tracks[index].id;
        }
    }
    return 0;
}

void DawWindow::clearRecordingPreview()
{
    for (ClipLane* lane : lanes_) {
        lane->clearRecordingPreview();
    }
    recordingPeaks_.clear();
    recordingPreviewFrames_ = 0;
    recordingChannels_ = 0;
    recordingTrackId_ = 0;
}

void DawWindow::updateRecordingPreview()
{
#ifdef YAEE_HAS_PORTAUDIO
    if (!recording_ || recordEngine_ == nullptr || recordingChannels_ == 0) {
        return;
    }

    std::vector<float> samples;
    recordEngine_->readNewSamples(samples);
    if (samples.empty()) {
        return;
    }

    const std::size_t channels = recordingChannels_;
    const std::size_t firstFrame = recordingPreviewFrames_;
    const std::size_t frameCount = samples.size() / channels;
    for (std::size_t frame = 0; frame < frameCount; ++frame) {
        const std::size_t block = (firstFrame + frame) / recordingPeakBlockFrames_;
        if (recordingPeaks_.size() <= block) {
            recordingPeaks_.push_back({std::numeric_limits<float>::max(), std::numeric_limits<float>::lowest()});
        }
        yaee::AudioPeak& peak = recordingPeaks_[block];
        for (std::size_t channel = 0; channel < channels; ++channel) {
            const float value = samples[frame * channels + channel];
            peak.minimum = std::min(peak.minimum, value);
            peak.maximum = std::max(peak.maximum, value);
        }
    }
    recordingPreviewFrames_ += frameCount;
    playheadFrame_ = recordingStartFrame_ + recordingPreviewFrames_;

    const std::size_t visibleDuration = currentViewDuration();
    if (visibleDuration > 0 && playheadFrame_ >= viewStartFrame_ + visibleDuration) {
        viewStartFrame_ = playheadFrame_ >= visibleDuration ? playheadFrame_ - visibleDuration : 0;
    }
    updateTimelineView();
    refreshPlayhead();

    const std::vector<yaee::Track>& tracks = session_.tracks();
    for (std::size_t index = 0; index < lanes_.size() && index < tracks.size(); ++index) {
        lanes_[index]->setRecordingPreview(tracks[index].id, recordingStartFrame_, recordingPreviewFrames_,
                                           tracks[index].id == recordingTrackId_ ? &recordingPeaks_ : nullptr,
                                           recordingPeakBlockFrames_);
    }
#endif
}

void DawWindow::toggleRecording()
{
    if (recordEngine_ == nullptr) {
        return;
    }
#ifdef YAEE_HAS_PORTAUDIO
    if (recording_) {
        const std::uint64_t recordTrackId = recordingTrackId_;
        const std::size_t startFrame = recordingStartFrame_;
        yaee::AudioBuffer buffer;
        std::string error;
        if (!recordEngine_->stop(&buffer, &error)) {
            QMessageBox::warning(this, tr("Erreur"), QString::fromStdString(error));
            return;
        }
        recording_ = false;
        clearRecordingPreview();
        recordButton_->setText(tr("Enregistrer"));
        recordButton_->setIcon(recordIcon());
        recordAction_->setText(tr("Enregistrer"));
        recordAction_->setIcon(recordIcon());
        if (buffer.isEmpty()) {
            statusBar()->showMessage(tr("Aucun audio enregistré."));
            return;
        }

        std::uint64_t trackId = recordTrackId;
        yaee::Track* selectedTrack = session_.track(trackId);
        if (selectedTrack == nullptr || selectedTrack->type != yaee::TrackType::Audio) {
            trackId = 0;
            for (const yaee::Track& track : session_.tracks()) {
                if (track.type == yaee::TrackType::Audio) {
                    trackId = track.id;
                    break;
                }
            }
            if (trackId == 0) {
                trackId = session_.addAudioTrack("Piste audio");
            }
        }

        yaee::AudioClip clip;
        clip.name = "Enregistrement";
        clip.startFrame = startFrame;
        clip.waveform = yaee::computeAudioPeaks(buffer, std::min<std::size_t>(2048, buffer.frameCount()));
        clip.buffer = std::move(buffer);
        clip.volumeEnvelope = yaee::makeVolumeEnvelope(clip.buffer.frameCount(), clip.gain);
        const std::uint64_t clipId = session_.addClip(trackId, std::move(clip));
        if (clipId == 0) {
            QMessageBox::warning(this, tr("Erreur"), tr("Impossible d’ajouter l’enregistrement à cette piste."));
            return;
        }
        selectedTrackId_ = trackId;
        selectedClipId_ = clipId;
        rebuildTracks();
        statusBar()->showMessage(tr("Enregistrement ajouté comme clip."));
        return;
    }

    if (viewStack_ != nullptr && viewStack_->currentWidget() == singleTrackView_) {
        toggleViewMode();
        if (viewStack_->currentWidget() != multiTrackView_) {
            return;
        }
    }

    std::string error;
    bool started = recordEngine_->start(inputDeviceIndex_, session_.sampleRate(), 2, &error);
    const std::uint16_t channels = started ? 2 : 1;
    if (!started) {
        error.clear();
        started = recordEngine_->start(inputDeviceIndex_, session_.sampleRate(), 1, &error);
    }
    if (!started) {
        QMessageBox::warning(this, tr("Erreur"), QString::fromStdString(error));
        return;
    }

    clearRecordingPreview();
    recordingChannels_ = channels;
    recordingStartFrame_ = playheadFrame_;
    recordingTrackId_ = selectedTrackId_;
    yaee::Track* selectedTrack = session_.track(recordingTrackId_);
    if (selectedTrack == nullptr || selectedTrack->type != yaee::TrackType::Audio) {
        recordingTrackId_ = 0;
        for (const yaee::Track& track : session_.tracks()) {
            if (track.type == yaee::TrackType::Audio) {
                recordingTrackId_ = track.id;
                break;
            }
        }
        if (recordingTrackId_ == 0) {
            recordingTrackId_ = session_.addAudioTrack("Piste audio");
            rebuildTracks();
        }
    }
    recording_ = true;
    recordButton_->setText(tr("Arrêter"));
    recordButton_->setIcon(style()->standardIcon(QStyle::SP_MediaStop));
    recordAction_->setText(tr("Arrêter"));
    recordAction_->setIcon(style()->standardIcon(QStyle::SP_MediaStop));
    statusBar()->showMessage(tr("Enregistrement en cours..."));
    updateRecordingPreview();
#endif
}

void DawWindow::updateVuMeter()
{
    if (vuMeter_ == nullptr) {
        return;
    }

    float level = 0.0F;
#ifdef YAEE_HAS_PORTAUDIO
    if (playing_ && playbackEngine_ != nullptr) {
        level = playbackEngine_->takePeak();
    } else if (recording_ && recordEngine_ != nullptr) {
        level = recordEngine_->takePeak();
    }
#endif
    vuMeter_->setLevel(level);
    updateRecordingPreview();
}

void DawWindow::togglePlay()
{
    if (recording_) {
        statusBar()->showMessage(tr("Arrêtez l’enregistrement avant de lancer la lecture."));
        return;
    }
    if (playing_) {
        if (playbackEngine_ != nullptr) {
            playheadFrame_ = playbackEngine_->currentFrame();
            playbackEngine_->stop();
            delete playbackEngine_;
            playbackEngine_ = nullptr;
        }
        playing_ = false;
        playTimer_->stop();
        playButton_->setText(tr("Lecture"));
        playButton_->setIcon(style()->standardIcon(QStyle::SP_MediaPlay));
        refreshPlayhead();
        return;
    }

#ifndef YAEE_HAS_PORTAUDIO
    QMessageBox::warning(this, tr("Erreur"), tr("Installez PortAudio pour activer la lecture audio."));
    return;
#else
    if (playheadFrame_ >= durationFrames()) {
        playheadFrame_ = 0;
    }

    std::vector<yaee::PlaybackClip> clips;
    std::uint32_t playbackSampleRate = session_.sampleRate();
    const bool singleTrackMode = viewStack_ != nullptr && viewStack_->currentWidget() == singleTrackView_;
    
    if (singleTrackMode && singleTrackView_ != nullptr && singleTrackView_->hasBuffer()) {
        yaee::AudioBuffer buffer = singleTrackView_->bufferWithEnvelope();
        if (!buffer.isEmpty()) {
            yaee::PlaybackClip playbackClip;
            playbackClip.buffer = std::move(buffer);
            playbackClip.startFrame = 0;
            playbackClip.sourceOffsetFrames = 0;
            playbackClip.lengthFrames = playbackClip.buffer.frameCount();
            playbackClip.gain = 1.0F;
            playbackClip.pan = 0.0F;
            clips.push_back(std::move(playbackClip));
            playbackSampleRate = singleTrackView_->buffer().sampleRate();
        }
    } else {
        bool anySolo = false;
        for (const yaee::Track& track : session_.tracks()) {
            if (track.solo) {
                anySolo = true;
                break;
            }
        }
        for (const yaee::Track& track : session_.tracks()) {
            if (track.muted || (anySolo && !track.solo)) {
                continue;
            }
            for (const yaee::AudioClip& clip : track.clips) {
                yaee::PlaybackClip playbackClip;
                playbackClip.buffer = clip.buffer;
                playbackClip.startFrame = clip.startFrame;
                playbackClip.sourceOffsetFrames = clip.sourceOffsetFrames;
                playbackClip.lengthFrames = yaee::audioClipLength(clip);
                playbackClip.volumeEnvelope = clip.volumeEnvelope;
                playbackClip.gain = clip.gain * track.volume;
                playbackClip.pan = track.pan;
                clips.push_back(std::move(playbackClip));
            }
        }
    }

    if (clips.empty()) {
        statusBar()->showMessage(tr("Aucun audio à lire."));
        return;
    }

    std::string error;
    if (!singleTrackMode) {
        // En monopiste, bufferWithEnvelope() inclut déjà la chaîne d'effets
        // non destructive (compression, EQ, VST, limiter).
#ifdef YAEE_HAS_VST3
        if (vst3Host_ != nullptr && vst3Host_->isLoaded()) {
            for (yaee::PlaybackClip& clip : clips) {
                yaee::AudioBuffer processed;
                if (!vst3Host_->processAudio(clip.buffer, processed, &error)) {
                    QMessageBox::warning(this, tr("Erreur VST3"), QString::fromStdString(error));
                    return;
                }
                clip.buffer = std::move(processed);
            }
        }
#endif
        if (limiterEnabled_) {
            for (yaee::PlaybackClip& clip : clips) {
                yaee::Limiter limiter(limiterSettings_);
                clip.buffer = limiter.process(clip.buffer);
            }
        }
    }

    playbackEngine_ = new yaee::PlaybackEngine();
    const float playbackRate = singleTrackMode ? static_cast<float>(monopistePlaybackRate_) : 1.0F;
    if (!playbackEngine_->start(outputDeviceIndex_, playbackSampleRate, std::move(clips),
                                playheadFrame_, durationFrames(), loopCheckBox_->isChecked(),
                                playbackRate, &error)) {
        delete playbackEngine_;
        playbackEngine_ = nullptr;
        QMessageBox::warning(this, tr("Erreur"), QString::fromStdString(error));
        return;
    }
#endif
    playing_ = true;
    playTimer_->start();
    playButton_->setText(tr("Pause"));
    playButton_->setIcon(style()->standardIcon(QStyle::SP_MediaPause));
}

void DawWindow::stopPlayback()
{
    if (playbackEngine_ != nullptr) {
        playbackEngine_->stop();
        delete playbackEngine_;
        playbackEngine_ = nullptr;
    }
    playing_ = false;
    playTimer_->stop();
    playheadFrame_ = 0;
    playButton_->setText(tr("Lecture"));
    playButton_->setIcon(style()->standardIcon(QStyle::SP_MediaPlay));
    refreshPlayhead();
}

void DawWindow::advancePlayhead()
{
    if (playbackEngine_ != nullptr) {
        playheadFrame_ = playbackEngine_->currentFrame();
        if (!playbackEngine_->isPlaying()) {
            stopPlayback();
            return;
        }
    } else {
        const std::size_t step = std::max<std::size_t>(1, session_.sampleRate() / 30U);
        playheadFrame_ += step;
    }

    const std::size_t duration = durationFrames();
    if (playheadFrame_ >= duration) {
        if (loopCheckBox_->isChecked()) {
            playheadFrame_ %= duration;
        } else {
            stopPlayback();
            return;
        }
    }
    refreshPlayhead();
}

void DawWindow::refreshPlayhead()
{
    if (ruler_ != nullptr) {
        ruler_->setPlayheadFrame(playheadFrame_);
    }
    for (ClipLane* lane : lanes_) {
        lane->setPlayheadFrame(playheadFrame_);
    }
    if (viewStack_ != nullptr && viewStack_->currentWidget() == singleTrackView_ && singleTrackView_ != nullptr) {
        singleTrackView_->setPlayheadFrame(playheadFrame_);
    }
    updateTimeCounter();
}

void DawWindow::updateTimeCounter()
{
    if (timeCounter_ == nullptr) {
        return;
    }
    const std::size_t totalMilliseconds = static_cast<std::size_t>(
        (static_cast<double>(playheadFrame_) / session_.sampleRate()) * 1000.0);
    const std::size_t minutes = totalMilliseconds / 60000U;
    const std::size_t seconds = (totalMilliseconds / 1000U) % 60U;
    const std::size_t milliseconds = totalMilliseconds % 1000U;
    timeCounter_->setText(QStringLiteral("%1:%2.%3")
                              .arg(minutes, 2, 10, QLatin1Char('0'))
                              .arg(seconds, 2, 10, QLatin1Char('0'))
                              .arg(milliseconds, 3, 10, QLatin1Char('0')));
}

std::size_t DawWindow::currentViewDuration() const
{
    const std::size_t fullDuration = durationFrames();
    const std::size_t minimum = std::max<std::size_t>(1, session_.sampleRate() / 100U);
    if (recording_) {
        const std::size_t referenceDuration = std::max(static_cast<std::size_t>(session_.sampleRate()) * 60U,
                                                       session_.contentDurationFrames());
        if (timelineZoom_ <= 1.0) {
            return std::min(fullDuration, referenceDuration);
        }
        const std::size_t visible = referenceDuration / timelineZoom_;
        return std::min(fullDuration, std::max(minimum, visible));
    }
    if (timelineZoom_ <= 1.0) {
        return fullDuration;
    }
    const std::size_t visible = fullDuration / timelineZoom_;
    return std::min(fullDuration, std::max(minimum, visible));
}

void DawWindow::updateTimelineView()
{
    const std::size_t fullDuration = durationFrames();
    const std::size_t visibleDuration = currentViewDuration();
    const std::size_t maximumStart = fullDuration > visibleDuration ? fullDuration - visibleDuration : 0;
    viewStartFrame_ = std::min(viewStartFrame_, maximumStart);
    if (ruler_ != nullptr) {
        ruler_->setViewRange(viewStartFrame_, visibleDuration);
    }
    for (ClipLane* lane : lanes_) {
        lane->setViewRange(viewStartFrame_, visibleDuration);
    }
    if (viewStack_ != nullptr && viewStack_->currentWidget() == singleTrackView_ && singleTrackView_ != nullptr) {
        singleTrackView_->setViewRange(viewStartFrame_, visibleDuration);
    }
}

void DawWindow::zoomTimeline(int delta, std::uint64_t anchorFrame)
{
    if (delta == 0) {
        return;
    }
    const double newZoom = std::clamp(timelineZoom_ * (delta > 0 ? 1.25 : 0.8), 1.0, 10000.0);
    if (newZoom == timelineZoom_) {
        return;
    }

    const std::size_t oldDuration = currentViewDuration();
    const double anchor = static_cast<double>(anchorFrame);
    const double ratio = anchor <= viewStartFrame_
        ? 0.0
        : std::clamp((anchor - viewStartFrame_) / oldDuration, 0.0, 1.0);
    timelineZoom_ = newZoom;
    const std::size_t newDuration = currentViewDuration();
    const double desiredStart = anchor - ratio * newDuration;
    const std::size_t newStart = desiredStart <= 0.0 ? 0 : static_cast<std::size_t>(desiredStart);
    const std::size_t fullDuration = durationFrames();
    const std::size_t maximumStart = fullDuration > newDuration ? fullDuration - newDuration : 0;
    viewStartFrame_ = std::min(newStart, maximumStart);
    updateTimelineView();
}

void DawWindow::requestPlayhead(std::size_t frame)
{
    playheadFrame_ = std::min(frame, durationFrames());
    if (playbackEngine_ != nullptr) {
        playbackEngine_->seek(playheadFrame_);
    }
    refreshPlayhead();
}

std::size_t DawWindow::durationFrames() const
{
    if (viewStack_ != nullptr && viewStack_->currentWidget() == singleTrackView_) {
        if (currentFileIndex_ >= 0 && currentFileIndex_ < static_cast<int>(loadedFiles_.size())) {
            return loadedFiles_[currentFileIndex_].buffer.frameCount();
        }
        return 0;
    }
    const std::size_t minimum = static_cast<std::size_t>(session_.sampleRate()) * 60U;
    const std::size_t recordingDuration = recording_
        ? recordingStartFrame_ + recordingPreviewFrames_ : 0;
    return std::max(minimum, std::max(session_.contentDurationFrames(), recordingDuration));
}

double DawWindow::framesPerTick() const
{
    return static_cast<double>(session_.sampleRate()) * 60.0
        / (session_.tempoBpm() * static_cast<double>(session_.ticksPerQuarterNote()));
}

QWidget* DawWindow::createSidePanel()
{
    auto* panel = new QWidget(this);
    panel->setFixedWidth(220);
    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(4, 4, 4, 4);

    sideTabs_ = new QTabWidget(panel);
    
    auto* filesTab = new QWidget;
    auto* filesLayout = new QVBoxLayout(filesTab);
    fileList_ = new FileListWidget(filesTab);
    connect(fileList_, &QListWidget::currentRowChanged, this, [this](int) {
        onFileSelectionChanged();
    });
    connect(fileList_, &FileListWidget::filesDropped, this, [this](const QStringList& paths) {
        importFilesToLibrary(paths);
    });
    filesLayout->addWidget(fileList_);
    sideTabs_->addTab(filesTab, tr("Fichiers"));
    
    auto* pluginsTab = new QWidget;
    auto* pluginsLayout = new QVBoxLayout(pluginsTab);
    activePluginsList_ = new QListWidget(pluginsTab);
    pluginsLayout->addWidget(activePluginsList_);
    sideTabs_->addTab(pluginsTab, tr("Plugins actifs"));
    
    layout->addWidget(sideTabs_);
    return panel;
}

void DawWindow::refreshFileList()
{
    if (fileList_ == nullptr) {
        return;
    }
    fileList_->blockSignals(true);
    fileList_->clear();
    for (std::size_t i = 0; i < loadedFiles_.size(); ++i) {
        auto* item = new QListWidgetItem(loadedFiles_[i].name, fileList_);
        item->setData(Qt::UserRole, static_cast<qulonglong>(loadedFiles_[i].id));
    }
    if (currentFileIndex_ >= 0 && currentFileIndex_ < static_cast<int>(loadedFiles_.size())) {
        fileList_->setCurrentRow(currentFileIndex_);
    }
    fileList_->blockSignals(false);
}

void DawWindow::refreshActivePluginsList()
{
    if (activePluginsList_ == nullptr) {
        return;
    }
    activePluginsList_->clear();
#ifdef YAEE_HAS_VST3
    if (vst3Host_ != nullptr && vst3Host_->isLoaded()) {
        const auto info = vst3Host_->loadedPlugin();
        auto* item = new QListWidgetItem(QString::fromStdString(info.name), activePluginsList_);
        item->setToolTip(QString::fromStdString(info.vendor + " — " + info.modulePath));
    }
#endif
}

void DawWindow::onFileSelectionChanged()
{
    if (loadingFile_ || fileList_ == nullptr) {
        return;
    }
    const int row = fileList_->currentRow();
    if (row < 0 || row >= static_cast<int>(loadedFiles_.size())) {
        return;
    }
    if (row == currentFileIndex_ && singleTrackView_->hasBuffer()) {
        return;
    }
    currentFileIndex_ = row;
    const auto& file = loadedFiles_[row];
    loadingFile_ = true;
    singleTrackView_->setBuffer(file.buffer, file.name);
    singleTrackView_->setVolumeEnvelope(file.volumeEnvelope);
    loadingFile_ = false;
    monopisteLimiterEnabled_ = false;
    compressorEnabled_ = false;
    equalizerEnabled_ = false;
    if (ruler_ != nullptr && viewStack_->currentWidget() == singleTrackView_) {
        ruler_->setDurationFrames(file.buffer.frameCount());
        ruler_->setSampleRate(file.buffer.sampleRate());
        ruler_->setPlayheadFrame(playheadFrame_);
        viewStartFrame_ = 0;
        timelineZoom_ = 1.0;
        updateTimelineView();
    }
    statusBar()->showMessage(tr("Fichier chargé : %1").arg(file.name));
}

void DawWindow::onSingleTrackContentChanged()
{
    if (loadingFile_ || currentFileIndex_ < 0 || currentFileIndex_ >= static_cast<int>(loadedFiles_.size())) {
        return;
    }
    auto& file = loadedFiles_[currentFileIndex_];
    file.buffer = singleTrackView_->buffer();
    file.volumeEnvelope = singleTrackView_->volumeEnvelope();
    file.waveform.clear();
}

void DawWindow::onSingleTrackFileOpened(const QString& filePath)
{
    if (!singleTrackView_->hasBuffer()) {
        return;
    }
    LoadedAudioFile file;
    file.id = nextFileId_++;
    file.name = QFileInfo(filePath).fileName();
    if (file.name.isEmpty()) {
        file.name = singleTrackView_->fileName();
    }
    file.buffer = singleTrackView_->buffer();
    file.waveform.clear();
    file.volumeEnvelope = singleTrackView_->volumeEnvelope();
    loadedFiles_.push_back(std::move(file));
    currentFileIndex_ = static_cast<int>(loadedFiles_.size()) - 1;
    monopisteLimiterEnabled_ = false;
    compressorEnabled_ = false;
    equalizerEnabled_ = false;
    refreshFileList();
    statusBar()->showMessage(tr("Fichier ajouté à la bibliothèque : %1").arg(file.name));
}

bool DawWindow::addFileToMix(std::size_t fileIndex, std::uint64_t trackId, std::size_t frame)
{
    if (fileIndex >= loadedFiles_.size()) {
        return false;
    }
    const LoadedAudioFile& file = loadedFiles_[fileIndex];
    if (file.buffer.isEmpty()) {
        return false;
    }

    if (session_.contentDurationFrames() == 0) {
        session_.setSampleRate(file.buffer.sampleRate());
    }

    yaee::AudioBuffer buffer = file.mixBuffer ? *file.mixBuffer : file.buffer;
    std::vector<yaee::VolumePoint> envelope = file.volumeEnvelope;
    if (buffer.sampleRate() != session_.sampleRate()) {
        const std::uint32_t sourceRate = buffer.sampleRate();
        buffer = yaee::resample(buffer, session_.sampleRate());
        for (yaee::VolumePoint& point : envelope) {
            point.frame = static_cast<std::size_t>(
                static_cast<double>(point.frame) * session_.sampleRate() / sourceRate + 0.5);
        }
    }
    if (envelope.size() < 2) {
        envelope = yaee::makeVolumeEnvelope(buffer.frameCount(), 1.0F);
    }

    yaee::Track* target = session_.track(trackId);
    if (target == nullptr || target->type != yaee::TrackType::Audio) {
        trackId = 0;
        for (const yaee::Track& candidate : session_.tracks()) {
            if (candidate.type == yaee::TrackType::Audio) {
                trackId = candidate.id;
                break;
            }
        }
        if (trackId == 0) {
            trackId = session_.addAudioTrack("Piste audio");
        }
    }

    yaee::AudioClip clip;
    clip.name = file.name.toStdString();
    clip.startFrame = frame;
    clip.buffer = std::move(buffer);
    clip.volumeEnvelope = std::move(envelope);
    clip.waveform = file.waveform.empty()
        ? yaee::computeAudioPeaks(clip.buffer, std::min<std::size_t>(2048, clip.buffer.frameCount()))
        : file.waveform;
    if (session_.addClip(trackId, std::move(clip)) == 0) {
        return false;
    }
    selectedTrackId_ = trackId;
    statusBar()->showMessage(tr("Ajouté au mix : %1").arg(file.name));
    return true;
}

void DawWindow::loadOneFileAsync(const QString& path, std::uint32_t targetSampleRate,
                                 std::function<void(AudioImportResult)> callback)
{
    auto* watcher = new QFutureWatcher<AudioImportResult>(this);
    connect(watcher, &QFutureWatcher<AudioImportResult>::finished, this,
            [watcher, callback]() {
        AudioImportResult result = watcher->result();
        watcher->deleteLater();
        callback(std::move(result));
    });
    watcher->setFuture(QtConcurrent::run([path, targetSampleRate]() {
        AudioImportResult result;
        result.name = QFileInfo(path).fileName().toStdString();
        const bool mp3 = path.endsWith(QStringLiteral(".mp3"), Qt::CaseInsensitive);
        yaee::EditorEngine engine;
        result.loaded = mp3 ? engine.loadMp3(path.toStdString(), &result.error)
                            : engine.loadWav(path.toStdString(), &result.error);
        if (result.loaded) {
            yaee::AudioBuffer buffer = engine.takeBuffer();
            result.buffer = std::make_shared<yaee::AudioBuffer>(buffer);
            if (targetSampleRate != 0 && buffer.sampleRate() != targetSampleRate) {
                result.mixBuffer = std::make_shared<yaee::AudioBuffer>(
                    yaee::resample(buffer, targetSampleRate));
            }
            result.waveform = yaee::computeAudioPeaks(buffer);
        }
        return result;
    }));
}

void DawWindow::loadFilesAsync(const QStringList& paths, std::uint32_t targetSampleRate,
                               std::function<void(std::vector<AudioImportResult>)> callback)
{
    if (paths.isEmpty()) {
        callback({});
        return;
    }
    auto results = std::make_shared<std::vector<AudioImportResult>>();
    auto* progress = new QProgressDialog(tr("Chargement des fichiers..."), tr("Annuler"),
                                         0, static_cast<int>(paths.size()), this);
    progress->setWindowModality(Qt::WindowModal);
    progress->setMinimumDuration(0);
    progress->setAutoClose(false);
    progress->setValue(0);

    auto next = std::make_shared<std::function<void(int)>>();
    *next = [this, paths, targetSampleRate, results, progress, next, callback](int index) {
        if (index >= static_cast<int>(paths.size()) || progress->wasCanceled()) {
            progress->deleteLater();
            callback(*results);
            return;
        }
        progress->setLabelText(tr("Chargement : %1").arg(QFileInfo(paths[index]).fileName()));
        loadOneFileAsync(paths[index], targetSampleRate,
                         [next, index, results, progress](AudioImportResult result) {
            results->push_back(std::move(result));
            progress->setValue(index + 1);
            (*next)(index + 1);
        });
    };
    (*next)(0);
}

void DawWindow::resampleBufferAsync(const yaee::AudioBuffer& buffer, std::uint32_t targetSampleRate,
                                    std::function<void(yaee::AudioBuffer)> callback)
{
    auto* progress = new QProgressDialog(tr("Conversion du taux d’échantillonnage..."),
                                         QString(), 0, 0, this);
    progress->setWindowModality(Qt::WindowModal);
    progress->setMinimumDuration(0);
    progress->setCancelButton(nullptr);
    auto* watcher = new QFutureWatcher<yaee::AudioBuffer>(this);
    connect(watcher, &QFutureWatcher<yaee::AudioBuffer>::finished, this,
            [watcher, progress, callback]() {
        yaee::AudioBuffer result = watcher->result();
        watcher->deleteLater();
        progress->deleteLater();
        callback(std::move(result));
    });
    watcher->setFuture(QtConcurrent::run([buffer, targetSampleRate]() {
        return yaee::resample(buffer, targetSampleRate);
    }));
}

void DawWindow::importFilesToLibrary(const QStringList& paths)
{
    loadFilesAsync(paths, 0, [this](std::vector<AudioImportResult> results) {
        std::size_t added = 0;
        for (auto& result : results) {
            if (!result.loaded || !result.buffer) {
                continue;
            }
            LoadedAudioFile file;
            file.id = nextFileId_++;
            file.name = QString::fromStdString(result.name);
            file.buffer = std::move(*result.buffer);
            file.waveform = std::move(result.waveform);
            file.volumeEnvelope = yaee::makeVolumeEnvelope(file.buffer.frameCount(), 1.0F);
            loadedFiles_.push_back(std::move(file));
            ++added;
        }
        if (added > 0) {
            currentFileIndex_ = static_cast<int>(loadedFiles_.size()) - 1;
            refreshFileList();
            statusBar()->showMessage(tr("%1 fichier(s) ajouté(s) à la bibliothèque.").arg(added));
        } else {
            QMessageBox::warning(this, tr("Erreur"), tr("Impossible de charger les fichiers déposés."));
        }
    });
}

void DawWindow::importFileToSingleTrack(const QString& path)
{
    loadFilesAsync({path}, 0, [this](std::vector<AudioImportResult> results) {
        if (results.empty() || !results[0].loaded || !results[0].buffer) {
            QMessageBox::warning(this, tr("Erreur"), tr("Impossible de charger le fichier déposé."));
            return;
        }
        const QString name = QString::fromStdString(results[0].name);
        yaee::AudioBuffer buffer = *results[0].buffer;
        singleTrackView_->setBuffer(buffer, name);

        LoadedAudioFile file;
        file.id = nextFileId_++;
        file.name = name;
        file.buffer = std::move(buffer);
        file.waveform = std::move(results[0].waveform);
        file.volumeEnvelope = singleTrackView_->volumeEnvelope();
        loadedFiles_.push_back(std::move(file));
        currentFileIndex_ = static_cast<int>(loadedFiles_.size()) - 1;
        refreshFileList();
        if (ruler_ != nullptr && viewStack_->currentWidget() == singleTrackView_) {
            ruler_->setDurationFrames(singleTrackView_->buffer().frameCount());
            ruler_->setSampleRate(singleTrackView_->buffer().sampleRate());
            viewStartFrame_ = 0;
            timelineZoom_ = 1.0;
            updateTimelineView();
        }
        statusBar()->showMessage(tr("Fichier chargé : %1").arg(name));
    });
}

std::size_t DawWindow::addImportedFileToLibrary(AudioImportResult& result)
{
    LoadedAudioFile file;
    file.id = nextFileId_++;
    file.name = QString::fromStdString(result.name);
    file.buffer = *result.buffer;
    if (result.mixBuffer) {
        file.mixBuffer = std::make_shared<yaee::AudioBuffer>(*result.mixBuffer);
    }
    file.waveform = std::move(result.waveform);
    file.volumeEnvelope = yaee::makeVolumeEnvelope(file.buffer.frameCount(), 1.0F);
    loadedFiles_.push_back(std::move(file));
    return loadedFiles_.size() - 1;
}

void DawWindow::importFilesToTrack(const QStringList& paths, std::uint64_t trackId, std::size_t frame)
{
    if (paths.isEmpty()) {
        return;
    }
    if (session_.contentDurationFrames() == 0) {
        loadFilesAsync({paths[0]}, 0, [this, paths, trackId, frame](std::vector<AudioImportResult> first) {
            if (first.empty() || !first[0].loaded || !first[0].buffer) {
                QMessageBox::warning(this, tr("Erreur"), tr("Impossible de charger le fichier déposé."));
                return;
            }
            session_.setSampleRate(first[0].buffer->sampleRate());
            const std::size_t fileIndex = addImportedFileToLibrary(first[0]);
            std::size_t currentFrame = frame;
            if (addFileToMix(fileIndex, trackId, currentFrame)) {
                const yaee::Track* track = session_.track(trackId);
                if (track != nullptr && !track->clips.empty()) {
                    currentFrame += yaee::audioClipLength(track->clips.back());
                }
            }
            refreshFileList();
            if (paths.size() > 1) {
                importFilesToTrackInternal(QStringList(paths.begin() + 1, paths.end()), trackId, currentFrame);
            } else if (viewStack_->currentWidget() == multiTrackView_) {
                rebuildTracks();
            }
        });
        return;
    }
    importFilesToTrackInternal(paths, trackId, frame);
}

void DawWindow::importFilesToTrackInternal(const QStringList& paths, std::uint64_t trackId,
                                           std::size_t frame)
{
    if (paths.isEmpty()) {
        return;
    }
    loadFilesAsync(paths, session_.sampleRate(), [this, trackId, frame](std::vector<AudioImportResult> results) {
        std::size_t currentFrame = frame;
        std::size_t added = 0;
        for (auto& result : results) {
            if (!result.loaded || !result.buffer) {
                continue;
            }
            const std::size_t fileIndex = addImportedFileToLibrary(result);
            if (addFileToMix(fileIndex, trackId, currentFrame)) {
                ++added;
                const yaee::Track* track = session_.track(trackId);
                if (track != nullptr && !track->clips.empty()) {
                    currentFrame += yaee::audioClipLength(track->clips.back());
                }
            }
        }
        refreshFileList();
        if (viewStack_->currentWidget() == multiTrackView_) {
            rebuildTracks();
        }
        if (added > 0) {
            statusBar()->showMessage(tr("%1 fichier(s) ajouté(s) au mix.").arg(added));
        } else {
            QMessageBox::warning(this, tr("Erreur"), tr("Impossible de charger les fichiers déposés."));
        }
    });
}

void DawWindow::onFileIdDropped(quint64 fileId, std::uint64_t trackId, std::size_t frame)
{
    for (std::size_t index = 0; index < loadedFiles_.size(); ++index) {
        if (loadedFiles_[index].id != fileId) {
            continue;
        }
        LoadedAudioFile& file = loadedFiles_[index];
        const bool needsResample = !file.mixBuffer && !file.buffer.isEmpty()
            && session_.contentDurationFrames() > 0
            && file.buffer.sampleRate() != session_.sampleRate();
        if (needsResample) {
            resampleBufferAsync(file.buffer, session_.sampleRate(),
                                [this, index, trackId, frame](yaee::AudioBuffer resampled) {
                loadedFiles_[index].mixBuffer = std::make_shared<yaee::AudioBuffer>(std::move(resampled));
                if (addFileToMix(index, trackId, frame) && viewStack_->currentWidget() == multiTrackView_) {
                    rebuildTracks();
                }
            });
            return;
        }
        if (addFileToMix(index, trackId, frame) && viewStack_->currentWidget() == multiTrackView_) {
            rebuildTracks();
        }
        return;
    }
    statusBar()->showMessage(tr("Fichier introuvable dans la bibliothèque."));
}

void DawWindow::openCompressorDialog()
{
    if (!singleTrackView_->hasBuffer()) {
        QMessageBox::warning(this, tr("Compression"), tr("Chargez d’abord un fichier audio."));
        return;
    }
    CompressionDialog dialog(compressorSettings_, compressorEnabled_, this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    compressorSettings_ = dialog.settings();
    compressorEnabled_ = dialog.enabled();
    singleTrackView_->pushEffectsHistory();
    singleTrackView_->setCompressor(compressorSettings_, compressorEnabled_);
    statusBar()->showMessage(compressorEnabled_ ? tr("Compression activée (non destructive).")
                                                : tr("Compression désactivée."));
}

void DawWindow::openEqualizerDialog()
{
    if (!singleTrackView_->hasBuffer()) {
        QMessageBox::warning(this, tr("Égaliseur"), tr("Chargez d’abord un fichier audio."));
        return;
    }
    EqualizerDialog dialog(graphicEq_, equalizerEnabled_, this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    graphicEq_ = dialog.equalizer();
    equalizerEnabled_ = dialog.enabled();
    singleTrackView_->pushEffectsHistory();
    singleTrackView_->setGraphicEq(graphicEq_, equalizerEnabled_);
    statusBar()->showMessage(equalizerEnabled_ ? tr("Égaliseur activé (non destructif).")
                                               : tr("Égaliseur désactivé."));
}

void DawWindow::openVstDialog()
{
#ifdef YAEE_HAS_VST3
    auto* dialog = new Vst3PluginDialog(vst3Host_, this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(dialog, &QDialog::finished, this, [this] {
        refreshActivePluginsList();
        const bool newActive =
#ifdef YAEE_HAS_VST3
            vst3Host_ != nullptr && vst3Host_->isLoaded();
#else
            false;
#endif
        if (newActive != monopisteVstActive_ && singleTrackView_ != nullptr) {
            singleTrackView_->pushEffectsHistory();
        }
        updateMonopisteVst();
    });
    dialog->show();
#else
    QMessageBox::information(this, tr("VST3"), 
        tr("Le support VST3 n’est pas compilé. Configurez YAEE_ENABLE_VST3 et VST3_SDK_PATH."));
#endif
}
