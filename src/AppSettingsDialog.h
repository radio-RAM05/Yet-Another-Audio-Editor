#pragma once

#include <QDialog>
#include <QString>

#include <vector>

class QAction;
class QComboBox;
class QKeySequenceEdit;

struct ShortcutBinding
{
    QString name;
    QAction* action = nullptr;
};

class AppSettingsDialog : public QDialog
{
    Q_OBJECT

public:
    AppSettingsDialog(int inputDeviceIndex, int outputDeviceIndex,
                      const std::vector<ShortcutBinding>& shortcuts, QWidget* parent = nullptr);

    int inputDeviceIndex() const;
    int outputDeviceIndex() const;

public slots:
    void accept() override;

private:
    void populateDevices(int inputDeviceIndex, int outputDeviceIndex);

    std::vector<ShortcutBinding> shortcuts_;
    QComboBox* inputDeviceCombo_ = nullptr;
    QComboBox* outputDeviceCombo_ = nullptr;
    std::vector<QKeySequenceEdit*> shortcutEdits_;
};
