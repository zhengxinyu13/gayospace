// 设置弹层：主题三档、界面布局、玻璃浓度、性能模式、通道与会话占位入口。
// This software was written by Grayson Zheng.

#pragma once

#include <QDialog>

#include "ui/ThemeManager.h"

class QButtonGroup;
class QCheckBox;
class QSlider;

namespace gui {

class SettingsDialog : public QDialog
{
    Q_OBJECT

public:
    explicit SettingsDialog(QWidget *parent = nullptr);

    void syncFromSettings(ThemeMode theme, const QString &layoutId, int glassStrength, bool performanceMode);

signals:
    void themeModeSelected(gui::ThemeMode mode);
    void layoutSelected(const QString &layoutId);
    void glassStrengthChanged(int value);
    void performanceModeChanged(bool on);
    void resetLayoutRequested();

protected:
    void showEvent(QShowEvent *event) override;

private:
    void centerOnParent();

    QButtonGroup *m_themeGroup = nullptr;
    QButtonGroup *m_layoutGroup = nullptr;
    QSlider *m_glass = nullptr;
    QCheckBox *m_performance = nullptr;
};

} // namespace gui
