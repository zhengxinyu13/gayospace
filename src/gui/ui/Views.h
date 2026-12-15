// 三版布局视图：A 经典三栏 / B 左右工作台（日志 35% · 波形 65%）/ C 波形优先。
// This software was written by Grayson Zheng.

#pragma once

#include <QString>
#include <QWidget>

#include "ui/ThemeManager.h"

class QComboBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;

namespace gui {

class PortSelection;
class WaveCanvas;

// 设计债（R-361③，接 core 前必须还）：A/B/C 三版各建一份接收面板与 WaveCanvas，
// 现在靠"三份常驻不重建"保住切换不丢内容，但它们互不同步。
// 接 core 时数据只准进单一模型（ChannelStore + 一个日志模型），三份视图只做渲染。
//
// 端口不在这个债里（R-365 已还）：三份下拉只是 PortSelection 的渲染，值只有一个。

class ViewClassic : public QWidget
{
    Q_OBJECT

public:
    ViewClassic(const ThemeTokens *tokens, PortSelection *ports, QWidget *parent = nullptr);

    void setTokens(const ThemeTokens *tokens);
    void setConnectionState(const QString &text, bool connected);

signals:
    void connectToggleRequested();

private:
    void bindPortCombo(QComboBox *combo);

    WaveCanvas *m_wave = nullptr;
    QPlainTextEdit *m_log = nullptr;
    QLineEdit *m_send = nullptr;
    QComboBox *m_port = nullptr;
    QPushButton *m_connect = nullptr;
    PortSelection *m_ports = nullptr;
};

class ViewWorkbench : public QWidget
{
    Q_OBJECT

public:
    ViewWorkbench(const ThemeTokens *tokens, PortSelection *ports, QWidget *parent = nullptr);

    void setTokens(const ThemeTokens *tokens);
    void setConnectionState(const QString &text, bool connected);

signals:
    void connectToggleRequested();

private:
    void bindPortCombo(QComboBox *combo);

    WaveCanvas *m_wave = nullptr;
    QPlainTextEdit *m_log = nullptr;
    QComboBox *m_port = nullptr;
    QPushButton *m_connect = nullptr;
    PortSelection *m_ports = nullptr;
};

class ViewWaveFirst : public QWidget
{
    Q_OBJECT

public:
    ViewWaveFirst(const ThemeTokens *tokens, PortSelection *ports, QWidget *parent = nullptr);

    void setTokens(const ThemeTokens *tokens);
    void setConnectionState(const QString &text, bool connected);

signals:
    void settingsRequested();
    void connectToggleRequested();

private:
    void bindPortCombo(QComboBox *combo);

    WaveCanvas *m_wave = nullptr;
    QPlainTextEdit *m_log = nullptr;
    QComboBox *m_port = nullptr;
    QPushButton *m_connect = nullptr;
    PortSelection *m_ports = nullptr;
};

} // namespace gui
