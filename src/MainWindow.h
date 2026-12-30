#pragma once

#include "audio/EditorEngine.h"

#include <QWidget>
#include <QString>

#include <vector>

class QAction;
class QDoubleSpinBox;
class QLabel;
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
    yaee::AudioBuffer bufferWithEnvelope() const;
    bool hasBuffer() const;
    bool isDirty() const;
    void undo();
    void redo();
    bool canUndo() const;
    bool canRedo() const;
    void openFile();
    void saveFile();
    void setVolumeEnvelope(const std::vector<yaee::VolumePoint>& envelope);
    const std::vector<yaee::VolumePoint>& volumeEnvelope() const;
    void setPlayheadFrame(std::size_t frame);
    void setViewRange(std::size_t startFrame, std::size_t frameCount);
    QString fileName() const;

signals:
    void historyChanged();
    void contentChanged();
    void fileOpened(const QString& name);
    void limiterRequested();
    void compressorRequested();
    void equalizerRequested();
    void vstRequested();
    void zoomRequested(int delta, quint64 anchorFrame);
    void playheadRequested(quint64 frame);
    void viewRangeChanged(std::size_t startFrame, std::size_t frameCount);

private:
    void refresh();
    void updateActions();
    void fitVolumeEnvelope();

    yaee::EditorEngine engine_;
    WaveformWidget* waveform_ = nullptr;
    QLabel* infoLabel_ = nullptr;
    QToolBar* toolBar_ = nullptr;
    QAction* openAction_ = nullptr;
    QAction* saveAction_ = nullptr;
    QAction* cutAction_ = nullptr;
    QAction* copyAction_ = nullptr;
    QAction* pasteAction_ = nullptr;
    QAction* undoAction_ = nullptr;
    QAction* redoAction_ = nullptr;
    QAction* selectAllAction_ = nullptr;
    QAction* normalizeAction_ = nullptr;
    QDoubleSpinBox* normalizationSpinBox_ = nullptr;
    std::vector<yaee::VolumePoint> volumeEnvelope_;
    QString fileName_ = QStringLiteral("Fichier monopiste");
    bool dirty_ = false;
};
