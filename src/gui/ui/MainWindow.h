// 主窗口：无边框 + 自绘标题栏 + 玻璃背景 + 三版布局切换 + 状态栏（TS-SW 5.1）。
// This software was written by Grayson Zheng.

#pragma once

#include <QMainWindow>
#include <QString>

#include "ui/ThemeManager.h"

class QHideEvent;
class QMoveEvent;
class QResizeEvent;
class QShowEvent;
class QStackedWidget;
class QTimer;

namespace gui {

class AppSettings;
class GlassBackground;
class PortSelection;
class SettingsDialog;
class StatusBarWidget;
class TitleBar;
class ViewClassic;
class ViewWaveFirst;
class ViewWorkbench;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(ThemeManager *theme, AppSettings *settings, QWidget *parent = nullptr);
    ~MainWindow() override;

    void applyTheme();
    void applyLayout(const QString &layoutId, bool persist);

protected:
    void resizeEvent(QResizeEvent *event) override;
    void moveEvent(QMoveEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void buildUi();
    void openSettings();
    void toggleTheme();
    void scheduleGlassRefresh();
    void refreshStatus();
    void applyConnectionVisual();
    void updatePortSummary();
    QString portSummaryText() const;

    ThemeManager *m_theme = nullptr;
    AppSettings *m_settings = nullptr;
    PortSelection *m_ports = nullptr;
    QWidget *m_root = nullptr;
    QWidget *m_body = nullptr;
    GlassBackground *m_glass = nullptr;
    TitleBar *m_titleBar = nullptr;
    QStackedWidget *m_stack = nullptr;
    StatusBarWidget *m_status = nullptr;
    SettingsDialog *m_dialog = nullptr;
    ViewClassic *m_viewA = nullptr;
    ViewWorkbench *m_viewB = nullptr;
    ViewWaveFirst *m_viewC = nullptr;
    QTimer *m_glassTimer = nullptr;
    QString m_layoutId = QStringLiteral("a");
    bool m_skeletonConnected = false; // 骨架期"点过连接"的纯 UI 布尔，不代表任何真实连接
};

} // namespace gui
