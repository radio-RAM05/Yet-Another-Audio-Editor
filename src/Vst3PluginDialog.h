#pragma once

#include "vst/Vst3Host.h"

#include <QDialog>

#include <memory>
#include <string>
#include <vector>

class QLabel;
class QListWidget;
class QPushButton;
class QTableWidget;

template <typename T>
class QFutureWatcher;

struct Vst3ScanResult
{
    std::vector<yaee::Vst3PluginInfo> plugins;
    std::string error;
};

class Vst3PluginDialog : public QDialog
{
    Q_OBJECT

public:
    explicit Vst3PluginDialog(std::shared_ptr<yaee::Vst3Host> host, QWidget* parent = nullptr);

private:
    void scanDefault();
    void scanDirectory();
    void startScan(bool defaultDirectory, const std::string& directory);
    void setScanInProgress(bool inProgress);
    void loadSelected();
    void unloadPlugin();
    void refreshPluginList();
    void refreshParameters();

    std::shared_ptr<yaee::Vst3Host> host_;
    std::vector<yaee::Vst3PluginInfo> plugins_;
    QListWidget* pluginList_ = nullptr;
    QTableWidget* parameterTable_ = nullptr;
    QLabel* statusLabel_ = nullptr;
    QPushButton* scanDefaultButton_ = nullptr;
    QPushButton* scanDirectoryButton_ = nullptr;
    QPushButton* loadButton_ = nullptr;
    QPushButton* unloadButton_ = nullptr;
    QFutureWatcher<Vst3ScanResult>* scanWatcher_ = nullptr;
    bool scanInProgress_ = false;
};
