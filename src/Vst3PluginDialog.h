#pragma once

#include "vst/Vst3Host.h"

#include <QDialog>

#include <vector>

class QLabel;
class QListWidget;
class QTableWidget;

class Vst3PluginDialog : public QDialog
{
    Q_OBJECT

public:
    explicit Vst3PluginDialog(yaee::Vst3Host* host, QWidget* parent = nullptr);

private:
    void scanDefault();
    void scanDirectory();
    void loadSelected();
    void unloadPlugin();
    void refreshPluginList();
    void refreshParameters();

    yaee::Vst3Host* host_ = nullptr;
    std::vector<yaee::Vst3PluginInfo> plugins_;
    QListWidget* pluginList_ = nullptr;
    QTableWidget* parameterTable_ = nullptr;
    QLabel* statusLabel_ = nullptr;
};
