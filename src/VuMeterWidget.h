#pragma once

#include <QWidget>

class VuMeterWidget : public QWidget
{
public:
    explicit VuMeterWidget(QWidget* parent = nullptr);

    void setLevel(float level);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    float level_ = 0.0F;
};
