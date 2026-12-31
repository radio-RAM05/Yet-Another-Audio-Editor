#pragma once

#include "audio/Compressor.h"
#include "audio/EditorEngine.h"
#include "audio/GraphicEq.h"
#include "audio/HardLimiter.h"

#include <QWidget>
#include <QString>
#include <QStringList>

#include <functional>
#include <vector>

class QAction;
class QLabel;
class HoverPopupButton;
class QDoubleSpinBox;
class QToolBar;
class WaveformWidget;

class MainWindow : public QWidget
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);

    void setBuffer(const yaee::AudioBuffer& buffer, const QString& name = QString());
    void applyBuffer(const yaee::AudioBuffer& buffer);
    const yaee::AudioBuffer& buffer() const;
    yaee::AudioBuffer processedBuffer() const;
    yaee::AudioBuffer bufferWithEnvelope() const;
    bool hasBuffer() const;
    bool isDirty() const;
    void undo();
    void redo();
    bool canUndo() const;
    bool canRedo() const;
    void openFile();
    bool saveFile();
    void setVolumeEnvelope(const std::vector<yaee::VolumePoint>& envelope);
    const std::vector<yaee::VolumePoint>& volumeEnvelope() const;
    void setPlayheadFrame(std::size_t frame);
    void setViewRange(std::size_t startFrame, std::size_t frameCount);
    QString fileName() const;

    void setCompressor(const yaee::CompressorSettings& settings, bool enabled);
    void setGraphicEq(const yaee::GraphicEq& equalizer, bool enabled);
    void setLimiter(const yaee::HardLimiterSettings& settings, bool enabled);
    void setVstProcessor(std::function<yaee::AudioBuffer(const yaee::AudioBuffer&)> processor);
    void pushEffectsHistory();

signals:
    void historyChanged();
    void contentChanged();
    void fileOpened(const QString& name);
    void limiterPresetSelected(float thresholdDb, float makeupGainDb);
    void limiterDisabled();
    void compressorRequested();
    void equalizerRequested();
    void vstRequested();
    void zoomRequested(int delta, quint64 anchorFrame);
    void playheadRequested(quint64 frame);
    void filesDropped(const QStringList& paths);
    void playbackRateChanged(double rate);

private:
    struct EffectsState
    {
        yaee::CompressorSettings compressorSettings;
        bool compressorEnabled = false;
        yaee::GraphicEq graphicEq;
        bool equalizerEnabled = false;
        yaee::HardLimiterSettings limiterSettings;
        bool limiterEnabled = false;
        std::function<yaee::AudioBuffer(const yaee::AudioBuffer&)> vstProcessor;
    };
    struct HistoryOp
    {
        bool effects = false;
        EffectsState state;
    };

    void refresh();
    void updateActions();
    void fitVolumeEnvelope();
    EffectsState captureEffects() const;
    void applyEffects(const EffectsState& state);

    yaee::EditorEngine engine_;
    WaveformWidget* waveform_ = nullptr;
    QLabel* infoLabel_ = nullptr;
    QToolBar* toolBar_ = nullptr;
    QAction* saveAction_ = nullptr;
    QAction* cutAction_ = nullptr;
    QAction* copyAction_ = nullptr;
    QAction* pasteAction_ = nullptr;
    QAction* selectAllAction_ = nullptr;
    HoverPopupButton* normalizationButton_ = nullptr;
    HoverPopupButton* limiterHoverButton_ = nullptr;
    QDoubleSpinBox* playbackRateSpinBox_ = nullptr;
    std::vector<yaee::VolumePoint> volumeEnvelope_;
    QString fileName_ = QStringLiteral("Fichier monopiste");
    bool dirty_ = false;
    yaee::CompressorSettings compressorSettings_;
    bool compressorEnabled_ = false;
    yaee::GraphicEq graphicEq_;
    bool equalizerEnabled_ = false;
    yaee::HardLimiterSettings hardLimiterSettings_;
    bool limiterEnabled_ = false;
    std::function<yaee::AudioBuffer(const yaee::AudioBuffer&)> vstProcessor_;
    yaee::AudioBuffer displayBuffer_;
    bool bufferReloaded_ = false;
    std::vector<HistoryOp> undoOps_;
    std::vector<HistoryOp> redoOps_;
};
