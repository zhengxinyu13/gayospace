// 三版布局视图：A 经典三栏 / B 左右工作台（日志 35% · 波形 65%）/ C 波形优先。
// This software was written by Grayson Zheng.

#pragma once

#include <QWidget>

#include "ui/ThemeManager.h"

class QComboBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;

namespace gui {

class WaveCanvas;

class ViewClassic : public QWidget
{
    Q_OBJECT

public:
    explicit ViewClassic(const ThemeTokens *tokens, QWidget *parent = nullptr);

    void setTokens(const ThemeTokens *tokens);

signals:
    void connectToggleRequested();

private:
    WaveCanvas *m_wave = nullptr;
    QPlainTextEdit *m_log = nullptr;
    QLineEdit *m_send = nullptr;
    QComboBox *m_port = nullptr;
    QPushButton *m_connect = nullptr;
};

class ViewWorkbench : public QWidget
{
    Q_OBJECT

public:
    explicit ViewWorkbench(const ThemeTokens *tokens, QWidget *parent = nullptr);

    void setTokens(const ThemeTokens *tokens);

signals:
    void connectToggleRequested();

private:
    WaveCanvas *m_wave = nullptr;
    QPlainTextEdit *m_log = nullptr;
    QPushButton *m_connect = nullptr;
};

class ViewWaveFirst : public QWidget
{
    Q_OBJECT

public:
    explicit ViewWaveFirst(const ThemeTokens *tokens, QWidget *parent = nullptr);

    void setTokens(const ThemeTokens *tokens);

signals:
    void settingsRequested();
    void connectToggleRequested();

private:
    WaveCanvas *m_wave = nullptr;
    QPlainTextEdit *m_log = nullptr;
    QPushButton *m_connect = nullptr;
};

} // namespace gui
