#pragma once

#include "audio/EditorEngine.h"

#include <QMainWindow>

class QAction;
class QDoubleSpinBox;
class QLabel;
class WaveformWidget;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);

    void setEmbedded(bool embedded);
    void setBuffer(const yaee::AudioBuffer& buffer);
    const yaee::AudioBuffer& buffer() const;
    bool hasBuffer() const;
    bool isDirty() const;
    void undo();
    void redo();
    bool canUndo() const;
    bool canRedo() const;
    void openFile();
    void saveFile();

signals:
    void historyChanged();

private:
    void refresh();
    void updateActions();

    yaee::EditorEngine engine_;
    WaveformWidget* waveform_ = nullptr;
    QLabel* infoLabel_ = nullptr;
    QAction* openAction_ = nullptr;
    QAction* saveAction_ = nullptr;
    QAction* cutAction_ = nullptr;
    QAction* copyAction_ = nullptr;
    QAction* pasteAction_ = nullptr;
    QAction* undoAction_ = nullptr;
    QAction* redoAction_ = nullptr;
    QAction* selectAllAction_ = nullptr;
    QAction* fadeInAction_ = nullptr;
    QAction* fadeOutAction_ = nullptr;
    QAction* normalizeAction_ = nullptr;
    QDoubleSpinBox* normalizationSpinBox_ = nullptr;
    bool dirty_ = false;
};
